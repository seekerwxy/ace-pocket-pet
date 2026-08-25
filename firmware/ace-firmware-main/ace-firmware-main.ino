#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "face-bitmaps.h"

// ------------------------------ 配置区域 ------------------------------
#define SDA_PIN 8
#define SCL_PIN 9
#define OLED_ADDR 0x3C

#define BTN_PIN 0            // Lolin S2 mini 板载 BOOT 按键 (GPIO0, 按下为低)

// WiFi 热点 (网页控制, 来自 pocket-pet)
#define AP_SSID  "PocketPet" // 手机连接的 WiFi 热点
#define AP_PASS  "12345678"  // 至少 8 位

// 家里路由器 (NTP 时间 / DeepSeek 余额, 来自 a-4)
const char* ssid = "YOUR";        // 替换为你的 WiFi 账号
const char* password = "YOUR";        // 替换为你的 WiFi 密码
const char* deepseek_api_key = "YOUR"; // 替换为你的 DeepSeek API Key

// ------------------------------ 定时参数 ------------------------------
#define STAT_TICK_MS        30000UL   // 宠物属性每 30 秒结算一次
#define BUTTON_LONG_MS      1200UL    // 长按阈值 (喂食 / 模式切换手势)
#define STUCK_BUTTON_MS     15000UL   // 卡键判定: 连续按住超过15秒视为按键故障(虚焊/短路)
#define DOUBLE_CLICK_MS     350UL     // 双击窗口 (玩耍)
#define MOOD_TALK_MS        400UL     // 反应表情"说话"交替间隔
#define MODE_SWITCH_WINDOW_MS  1000UL // 长按松手后 1 秒内双击 = 切换模式
#define MODE_NOTICE_MS      1500UL    // 模式切换提示显示时长
#define BALANCE_INTERVAL    60000UL   // 每 60 秒刷新一次余额
#define CLOCK_REFRESH_MS    1000UL    // 隐藏模式时钟刷新间隔

// ------------------------------ 时间与数据变量 (来自 a-4) ------------------------------
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 8 * 3600; // 北京时间 UTC+8
const int   daylightOffset_sec = 0;
struct tm timeinfo;

char deepseek_balance[24] = "---";   // 余额文本 (余额任务写, 主循环只读)
void balanceTask(void* pvParameters); // 余额查询任务 (后台, 不阻塞主循环)

// 星期映射数组
const char* weekdays[] = {"Sun.", "Mon.", "Tue.", "Wed.", "Thu.", "Fri.", "Sat."};

// ------------------------------ 屏幕 ------------------------------
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

WebServer server(80);

// ============================================================================
//  模式管理 (召唤pet / 隐藏pet)
// ============================================================================
bool petVisible = true;          // true=召唤pet(显示宠物)  false=隐藏pet(显示时钟)
String modeNotice = "";          // 切换提示文字
unsigned long modeNoticeUntilMs = 0;
unsigned long lastClockMs = 0;

void renderModeNotice();
void toggleMode();

// ============================================================================
//  脸部动画系统 (移植自 sesame-firmware)
// ============================================================================
enum FaceAnimMode { FACE_ANIM_LOOP, FACE_ANIM_ONCE, FACE_ANIM_BOOMERANG };

struct FaceEntry {
  const char* name;
  const unsigned char* const* frames;
  uint8_t maxFrames;
};

static const uint8_t MAX_FACE_FRAMES = 6;

// 用 FACE_LIST 为每个表情生成帧指针数组 (未定义的帧为弱符号, 自动置空)
#define MAKE_FACE_FRAMES(name) \
  const unsigned char* const face_##name##_frames[] = { \
    epd_bitmap_##name, epd_bitmap_##name##_1, epd_bitmap_##name##_2, \
    epd_bitmap_##name##_3, epd_bitmap_##name##_4, epd_bitmap_##name##_5 \
  };
#define X(name) MAKE_FACE_FRAMES(name)
FACE_LIST
#undef X
#undef MAKE_FACE_FRAMES

// 表情注册表 (default 兜底到 idle)
const FaceEntry faceEntries[] = {
#define X(name) { #name, face_##name##_frames, MAX_FACE_FRAMES },
  FACE_LIST
#undef X
  { "default", face_idle_frames, MAX_FACE_FRAMES }
};
const size_t FACE_ENTRY_COUNT = sizeof(faceEntries) / sizeof(faceEntries[0]);

// 各表情播放速度 (fps), 未列出的默认 2fps
struct FaceFpsEntry { const char* name; uint8_t fps; };
const FaceFpsEntry faceFpsEntries[] = {
  { "idle", 1 }, { "idle_blink", 7 }, { "rest", 1 }, { "dance", 4 },
  { "dead", 2 }, { "thinking", 3 }, { "wave", 3 }, { "cute", 2 },
  { "default", 1 }, { "defualt", 1 },
};

int getFaceFps(const String& name) {
  for (size_t i = 0; i < sizeof(faceFpsEntries) / sizeof(faceFpsEntries[0]); i++) {
    if (name.equalsIgnoreCase(faceFpsEntries[i].name)) return faceFpsEntries[i].fps;
  }
  return 2;
}

// 当前表情状态
String currentFaceName = "";
const unsigned char* const* currentFaceFrames = nullptr;
uint8_t currentFaceFrameCount = 0;
uint8_t currentFaceFrameIndex = 0;
unsigned long lastFaceFrameMs = 0;
FaceAnimMode currentFaceMode = FACE_ANIM_LOOP;
int8_t faceFrameDirection = 1;
bool faceAnimFinished = false;
int currentFaceFps = 2;

// 随机眨眼状态
bool idleActive = false;
bool idleBlinkActive = false;
unsigned long nextIdleBlinkMs = 0;
uint8_t idleBlinkRepeatsLeft = 0;

uint8_t countFrames(const unsigned char* const* frames, uint8_t maxFrames) {
  if (frames == nullptr || frames[0] == nullptr) return 0;
  uint8_t count = 0;
  for (uint8_t i = 0; i < maxFrames; i++) {
    if (frames[i] == nullptr) break;
    count++;
  }
  return count;
}

bool faceExists(const String& name) {
  for (size_t i = 0; i < FACE_ENTRY_COUNT; i++) {
    if (name.equalsIgnoreCase(faceEntries[i].name)) return true;
  }
  return false;
}

void updateFaceBitmap(const unsigned char* bitmap) {
  if (!petVisible) return;                    // 隐藏模式不画脸
  if (millis() < modeNoticeUntilMs) return;   // 切换提示期间不画脸
  display.clearDisplay();
  display.drawBitmap(0, 0, bitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  display.display();
}

void setFace(const String& faceName) {
  if (faceName == currentFaceName && currentFaceFrames != nullptr) return;

  currentFaceName = faceName;
  currentFaceFrameIndex = 0;
  lastFaceFrameMs = 0;
  faceFrameDirection = 1;
  faceAnimFinished = false;
  currentFaceFps = getFaceFps(faceName);

  currentFaceFrames = face_idle_frames;
  currentFaceFrameCount = countFrames(face_idle_frames, MAX_FACE_FRAMES);

  for (size_t i = 0; i < FACE_ENTRY_COUNT; i++) {
    if (faceName.equalsIgnoreCase(faceEntries[i].name)) {
      currentFaceFrames = faceEntries[i].frames;
      currentFaceFrameCount = countFrames(faceEntries[i].frames, faceEntries[i].maxFrames);
      break;
    }
  }

  if (currentFaceFrameCount == 0) {  // 该表情没有可用帧, 兜底到 idle
    currentFaceFrames = face_idle_frames;
    currentFaceFrameCount = countFrames(face_idle_frames, MAX_FACE_FRAMES);
    currentFaceName = "idle";
    currentFaceFps = getFaceFps(currentFaceName);
  }

  if (currentFaceFrameCount > 0 && currentFaceFrames[0] != nullptr) {
    updateFaceBitmap(currentFaceFrames[0]);
  }
}

void setFaceMode(FaceAnimMode mode) {
  currentFaceMode = mode;
  faceFrameDirection = 1;
  faceAnimFinished = false;
}

void setFaceWithMode(const String& faceName, FaceAnimMode mode) {
  setFaceMode(mode);
  setFace(faceName);
}

void updateAnimatedFace() {
  if (currentFaceFrames == nullptr || currentFaceFrameCount <= 1) return;
  if (currentFaceMode == FACE_ANIM_ONCE && faceAnimFinished) return;

  unsigned long now = millis();
  int fps = max(1, currentFaceFps);
  unsigned long interval = 1000UL / fps;
  if (now - lastFaceFrameMs < interval) return;

  lastFaceFrameMs = now;
  if (currentFaceMode == FACE_ANIM_LOOP) {
    currentFaceFrameIndex = (currentFaceFrameIndex + 1) % currentFaceFrameCount;
  } else if (currentFaceMode == FACE_ANIM_ONCE) {
    if (currentFaceFrameIndex + 1 >= currentFaceFrameCount) {
      currentFaceFrameIndex = currentFaceFrameCount - 1;
      faceAnimFinished = true;
    } else {
      currentFaceFrameIndex++;
    }
  } else { // FACE_ANIM_BOOMERANG
    if (faceFrameDirection > 0) {
      if (currentFaceFrameIndex + 1 >= currentFaceFrameCount) {
        faceFrameDirection = -1;
        if (currentFaceFrameIndex > 0) currentFaceFrameIndex--;
      } else {
        currentFaceFrameIndex++;
      }
    } else {
      if (currentFaceFrameIndex == 0) {
        faceFrameDirection = 1;
        if (currentFaceFrameCount > 1) currentFaceFrameIndex++;
      } else {
        currentFaceFrameIndex--;
      }
    }
  }
  updateFaceBitmap(currentFaceFrames[currentFaceFrameIndex]);
}

void scheduleNextIdleBlink(unsigned long minMs, unsigned long maxMs) {
  nextIdleBlinkMs = millis() + (unsigned long)random(minMs, maxMs);
}

void enterIdle() {
  idleActive = true;
  idleBlinkActive = false;
  idleBlinkRepeatsLeft = 0;
  setFaceWithMode("idle", FACE_ANIM_BOOMERANG);
  scheduleNextIdleBlink(3000, 7000);
}

void updateIdleBlink() {
  if (!idleActive) return;

  if (!idleBlinkActive) {
    if (millis() >= nextIdleBlinkMs) {
      idleBlinkActive = true;
      if (idleBlinkRepeatsLeft == 0 && random(0, 100) < 30) idleBlinkRepeatsLeft = 1; // 偶尔连眨
      setFaceWithMode("idle_blink", FACE_ANIM_ONCE);
    }
    return;
  }

  if (currentFaceMode == FACE_ANIM_ONCE && faceAnimFinished) {
    idleBlinkActive = false;
    setFaceWithMode("idle", FACE_ANIM_BOOMERANG);
    if (idleBlinkRepeatsLeft > 0) {
      idleBlinkRepeatsLeft--;
      scheduleNextIdleBlink(120, 220);
    } else {
      scheduleNextIdleBlink(3000, 7000);
    }
  }
}

// ============================================================================
//  宠物属性与行为
// ============================================================================
int hunger = 40;       // 饱腹度 0~100, 越高越饿
int happiness = 80;    // 心情 0~100
int energy = 90;       // 精力 0~100
bool asleep = false;
bool fainted = false;  // 饿晕倒地
unsigned long lastStatTickMs = 0;
unsigned long bootMs = 0;

// 互动后的反应表情 (可交替 base/talk_ 帧模拟"说话")
String reactionMood = "";
unsigned long reactionUntilMs = 0;
unsigned long reactionToggleMs = 0;
bool reactionTalkPhase = false;

// 随机"思考"
unsigned long thinkUntilMs = 0;
unsigned long lastThinkCheckMs = 0;

// 自动入睡
unsigned long sleepySinceMs = 0;
unsigned long asleepSinceMs = 0;

unsigned long lastInteractionMs = 0;

// 显示模式 (表情页 / 状态页)
enum DisplayMode { MODE_FACE, MODE_STATS };
DisplayMode displayMode = MODE_FACE;
unsigned long statsUntilMs = 0;
unsigned long lastStatsRenderMs = 0;

// --------------------------- 属性结算 ---------------------------
void updateStats() {
  unsigned long now = millis();
  if (now - lastStatTickMs < STAT_TICK_MS) return;
  lastStatTickMs = now;

  if (asleep) {
    energy = min(100, energy + 4);   // 睡觉回精力
    hunger = min(100, hunger + 1);   // 睡觉也慢点饿
    if (energy >= 100) wakeUp();     // 睡饱了自己醒
  } else {
    hunger = min(100, hunger + 2);
    happiness = max(0, happiness - 1);
    energy = max(0, energy - 2);
  }
  if (hunger >= 100) fainted = true; // 饿晕
}

// --------------------------- 互动动作 ---------------------------
void showMood(const char* mood, unsigned long holdMs) {
  reactionMood = mood;
  reactionUntilMs = millis() + holdMs;
  reactionToggleMs = millis();
  reactionTalkPhase = false;
  idleActive = false;
  setFace(mood);
}

void wakeUp() {
  asleep = false;
  asleepSinceMs = 0;
  sleepySinceMs = 0;
  energy = min(100, energy + 15);
  showMood("happy", 3000);
}

void doPet() {   // 摸摸
  if (fainted) { doFeed(); return; }   // 晕倒时按任何键都先喂食
  if (asleep)  { wakeUp(); return; }
  happiness = min(100, happiness + 12);
  showMood("love", 4000);
  lastInteractionMs = millis();
}

void doFeed() {  // 喂食
  if (asleep) wakeUp();
  hunger = max(0, hunger - 35);
  happiness = min(100, happiness + 8);
  energy = min(100, energy + 5);
  if (fainted) {
    fainted = false;
    showMood("surprised", 2500);   // 救活后先吓一跳
  } else {
    showMood("excited", 4000);
  }
  lastInteractionMs = millis();
}

void doPlay() {  // 玩耍
  if (fainted) { doFeed(); return; }
  if (asleep)  { wakeUp(); return; }
  happiness = min(100, happiness + 18);
  energy = max(0, energy - 20);
  showMood("dance", 5000);
  lastInteractionMs = millis();
}

void doSleepToggle() {  // 睡觉 / 叫醒
  if (fainted) return;
  if (asleep) {
    wakeUp();
  } else {
    asleep = true;
    asleepSinceMs = millis();
    reactionMood = "";
    idleActive = false;
    setFaceWithMode("sleepy", FACE_ANIM_LOOP);
    lastInteractionMs = millis();
  }
}

// --------------------------- 行为决策 ---------------------------
void updatePetBehavior() {
  unsigned long now = millis();

  // 1. 反应表情进行中: 每 400ms 在 表情/talk_表情 之间交替, 像在"说话"
  if (reactionMood.length() > 0 && now < reactionUntilMs) {
    if (now - reactionToggleMs >= MOOD_TALK_MS) {
      reactionToggleMs = now;
      reactionTalkPhase = !reactionTalkPhase;
      String n = reactionTalkPhase ? "talk_" + reactionMood : reactionMood;
      if (faceExists(n)) setFace(n);
      else setFace(reactionMood);
    }
    return;
  }
  reactionMood = "";

  // 2. 状态页显示中, 不动脸部
  if (displayMode == MODE_STATS) {
    if (now >= statsUntilMs) displayMode = MODE_FACE;
    else return;
  }

  // 3. 按状态选表情
  if (fainted) { idleActive = false; setFaceWithMode("dead", FACE_ANIM_LOOP); return; }

  if (asleep) {
    idleActive = false;
    // 刚睡着先打呼一阵, 再切换到 rest 呼吸动画
    if (now - asleepSinceMs < 3000) setFaceWithMode("sleepy", FACE_ANIM_LOOP);
    else setFaceWithMode("rest", FACE_ANIM_LOOP);
    return;
  }

  // 偶尔"思考" (只在状态良好时展示)
  if (now - lastThinkCheckMs >= 25000) {
    lastThinkCheckMs = now;
    if (now - lastInteractionMs > 20000 && random(0, 100) < 45) {
      thinkUntilMs = now + 3500;
    }
  }

  if (hunger >= 95) { idleActive = false; setFaceWithMode("angry", FACE_ANIM_LOOP); return; }
  if (hunger >= 60) { idleActive = false; setFaceWithMode("sad", FACE_ANIM_LOOP); return; }

  // 没精力 -> 打瞌睡 8 秒 -> 自动入睡
  if (energy <= 10) {
    idleActive = false;
    setFaceWithMode("sleepy", FACE_ANIM_LOOP);
    if (sleepySinceMs == 0) sleepySinceMs = now;
    else if (now - sleepySinceMs >= 8000) { asleep = true; asleepSinceMs = now; }
    return;
  }
  sleepySinceMs = 0;

  if (happiness <= 15) { idleActive = false; setFaceWithMode("sad", FACE_ANIM_LOOP); return; }

  if (now < thinkUntilMs) { idleActive = false; setFaceWithMode("thinking", FACE_ANIM_LOOP); return; }

  // 默认: 发呆 + 随机眨眼 (只在刚离开发呆状态时重置眨眼计时, 避免眨眼永远不触发)
  if (!idleActive) enterIdle();
}

// ============================================================================
//  模式切换
// ============================================================================
void renderModeNotice() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(modeNotice);
  display.setCursor(0, 16);
  display.println(petVisible ? F("宠物已召唤出来啦!") : F("宠物先藏起来~"));
  display.setCursor(0, 40);
  display.println(F("长按+双击 切换模式"));
  display.display();
}

void toggleMode() {
  petVisible = !petVisible;
  modeNotice = petVisible ? "召唤pet" : "隐藏pet";
  modeNoticeUntilMs = millis() + MODE_NOTICE_MS;
  if (!petVisible) lastClockMs = millis();  // 隐藏后马上开始显示时钟
  Serial.print(F("模式 -> "));
  Serial.println(petVisible ? F("召唤pet (显示宠物)") : F("隐藏pet (显示时钟)"));
}

// ============================================================================
//  显示
// ============================================================================
void renderStatsScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("== Pocket Pet ==");
  display.print("Mood: ");  display.println(currentFaceName);
  display.print("Hunger: "); display.println(hunger);
  display.print("Happy: ");  display.println(happiness);
  display.print("Energy: "); display.println(energy);
  display.print("Day: ");    display.println((millis() - bootMs) / 86400000UL + 1);
  display.print("State: ");  display.println(fainted ? "fainted" : (asleep ? "sleeping" : (petVisible ? "awake" : "hidden")));
  display.print("Bal: ");    display.println(deepseek_balance);
  display.display();
}

void showStatsScreen() {
  displayMode = MODE_STATS;
  statsUntilMs = millis() + 5000;
  renderStatsScreen();
}

void updateDisplay() {
  if (displayMode != MODE_STATS) return;
  unsigned long now = millis();
  if (now - lastStatsRenderMs >= 500) {   // 状态页定时重绘, 避免闪烁
    lastStatsRenderMs = now;
    renderStatsScreen();
  }
}

// --------------------------- 时钟页 (来自 a-4) ---------------------------
void renderClock() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  if (getLocalTime(&timeinfo, 100)) {   // 时间已同步
    // 1. 显示日期: 8-23 Sat.
    display.setTextSize(1);
    char dateStr[16];
    snprintf(dateStr, sizeof(dateStr), "%d-%d %s", timeinfo.tm_mon + 1, timeinfo.tm_mday, weekdays[timeinfo.tm_wday]);
    display.setCursor(0, 0);
    display.println(dateStr);

    // 2. 显示时间: 20:37 (大字体)
    display.setTextSize(2);
    char timeStr[8];
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
    display.setCursor(0, 18);
    display.println(timeStr);

    // 3. 显示余额
    display.setTextSize(1);
    display.setCursor(0, 48);
    display.print("Balance: ");
    display.print(deepseek_balance);
  } else {
    // 时间还没同步 (等 NTP)
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Waiting time...");
    display.setCursor(0, 16);
    display.print("WiFi: ");
    display.println(WiFi.status() == WL_CONNECTED ? "OK" : "connecting");
    display.setCursor(0, 48);
    display.print("Balance: ");
    display.print(deepseek_balance);
  }
  display.display();
}

// ============================================================================
//  按键 (BOOT, GPIO0): 单击=摸摸 双击=玩耍 长按=喂食 长按后双击=切换模式
// ============================================================================
unsigned long btnPressStartMs = 0;
unsigned long lastClickMs = 0;      // 上一个单击时刻, 用于双击判定
unsigned long pendingSingleMs = 0;  // 等待确认的单击
unsigned long longPressReleaseMs = 0; // 长按松手时刻 (模式切换窗口起点)
bool btnDown = false;
bool btnLongFired = false;
bool btnFault = false;   // 按键故障标志: 检测到 GPIO0 持续低电平(虚焊/短路)后本会话忽略按键

void handleButton() {
  unsigned long now = millis();
  bool pressed = (digitalRead(BTN_PIN) == LOW);

  // 卡键看门狗: 若 GPIO0 被持续按住/卡在低电平 (虚焊、短路、按键损坏), 报警并忽略按键
  if (btnDown && now - btnPressStartMs >= STUCK_BUTTON_MS) {
    btnFault = true;
    btnDown = false;
    btnPressStartMs = 0;
    btnLongFired = false;
    pendingSingleMs = 0;
    lastClickMs = 0;
    longPressReleaseMs = 0;
    Serial.println(F("[警告] BOOT键/GPIO0 持续低电平超过15秒, 疑似按键虚焊或短路!"));
    Serial.println(F("        本会话按键已禁用, 请断电检查 BOOT 键焊接 (GPIO0 空闲应为高电平)"));
  }
  if (btnFault) return;   // 按键故障期间忽略所有按键输入

  // 按住时长达到阈值: 触发长按 (喂食), 松手不再重复
  if (btnDown && !btnLongFired && now - btnPressStartMs >= BUTTON_LONG_MS) {
    btnLongFired = true;
    if (petVisible) doFeed();   // 隐藏模式下长按不喂食, 只作为切换手势
  }

  if (pressed && !btnDown) {
    btnDown = true;
    btnPressStartMs = now;
    btnLongFired = false;
  } else if (!pressed && btnDown) {
    btnDown = false;
    unsigned long dur = now - btnPressStartMs;
    if (btnLongFired) {
      longPressReleaseMs = now;          // 长按已松手, 开启切换窗口
    } else if (dur >= 30) {              // 去抖
      if (now - lastClickMs <= DOUBLE_CLICK_MS) {  // 双击
        lastClickMs = 0;
        pendingSingleMs = 0;
        if (longPressReleaseMs > 0 && now - longPressReleaseMs <= MODE_SWITCH_WINDOW_MS) {
          toggleMode();                  // 长按 1.2s 后马上双击 = 切换模式
        } else if (petVisible) {
          doPlay();                      // 普通双击 = 玩耍
        }
      } else {                           // 记录单击, 等双击窗口确认
        lastClickMs = now;
        pendingSingleMs = now;
      }
    }
  }

  // 单击确认 (双击窗口内没有第二下 -> 摸摸; 隐藏模式下单击 = 直接召唤宠物)
  if (pendingSingleMs > 0 && now - pendingSingleMs > DOUBLE_CLICK_MS) {
    pendingSingleMs = 0;
    lastClickMs = 0;
    if (petVisible) doPet();
    else toggleMode();          // 隐藏模式下单击召唤宠物, 按键不会"失灵"
  }
}

// ============================================================================
//  串口命令
// ============================================================================
void handleSerial() {
  if (!Serial.available()) return;
  static char buf[32];
  static byte pos = 0;
  char c = Serial.read();
  if (c == '\n' || c == '\r') {
    if (pos > 0) {
      buf[pos] = '\0';
      pos = 0;
      String cmd = String(buf);

      if (cmd == "help" || cmd == "?") {
        Serial.println(F("可用命令:"));
        Serial.println(F("  feed       喂食"));
        Serial.println(F("  pet        摸摸"));
        Serial.println(F("  play       玩耍"));
        Serial.println(F("  sleep      睡觉/叫醒"));
        Serial.println(F("  wake       叫醒"));
        Serial.println(F("  stats      查看属性"));
        Serial.println(F("  mood <名>  指定表情"));
        Serial.println(F("    表情: happy sad angry love excited sleepy thinking"));
        Serial.println(F("          confused surprised dead dance cute wave rest"));
        Serial.println(F("  mode       切换模式/查看当前模式"));
        Serial.println(F("  hide       切换到 隐藏pet (时钟页)"));
        Serial.println(F("  summon     切换到 召唤pet (宠物页)"));
        Serial.println(F("  ip         查看 WiFi 连接状态和局域网IP"));
      }
      else if (cmd == "ip") {
        Serial.print(F("WiFi 状态: "));
        Serial.println(WiFi.status() == WL_CONNECTED ? F("已连接") : F("未连接"));
        if (WiFi.status() == WL_CONNECTED) {
          Serial.print(F("局域网IP: http://"));
          Serial.println(WiFi.localIP());
          Serial.println(F("  API: GET /api/state 查状态 | /api/action?do=feed 喂食"));
        } else {
          Serial.print(F("正在尝试连接: "));
          Serial.println(ssid);
          Serial.println(F("排查: ① WiFi名/密码是否正确 ② 路由器是否开了2.4G频段 (ESP32-S2仅支持2.4G) ③ 信号是否太弱 ④ 确认已重新上传固件"));
        }
      }
      else if (cmd == "feed") { doFeed(); Serial.println(F("喂食完成")); }
      else if (cmd == "pet")  { doPet();  Serial.println(F("摸摸完成")); }
      else if (cmd == "play") { doPlay(); Serial.println(F("玩耍完成")); }
      else if (cmd == "sleep"){ doSleepToggle(); Serial.println(asleep ? F("已入睡") : F("已叫醒")); }
      else if (cmd == "wake") { if (asleep) wakeUp(); Serial.println(F("已叫醒")); }
      else if (cmd == "stats") {
        showStatsScreen();
        Serial.print(F("Hunger=")); Serial.print(hunger);
        Serial.print(F(" Happy=")); Serial.print(happiness);
        Serial.print(F(" Energy=")); Serial.println(energy);
        Serial.print(F("State: "));
        Serial.println(fainted ? F("fainted") : (asleep ? F("sleeping") : F("awake")));
        Serial.print(F("Mode: "));
        Serial.println(petVisible ? F("summon (宠物)") : F("hidden (时钟)"));
        Serial.print(F("BTN: "));
        Serial.println(digitalRead(BTN_PIN) == LOW ? F("pressed/stuck") : F("released"));
      }
      else if (cmd == "mode") {
        toggleMode();
        Serial.print(F("当前模式: "));
        Serial.println(petVisible ? F("召唤pet") : F("隐藏pet"));
      }
      else if (cmd == "hide") {
        if (petVisible) toggleMode();
        Serial.println(F("已切换到 隐藏pet"));
      }
      else if (cmd == "summon") {
        if (!petVisible) toggleMode();
        Serial.println(F("已切换到 召唤pet"));
      }
      else if (cmd.startsWith("mood ")) {
        String name = cmd.substring(5);
        if (faceExists(name)) { showMood(name.c_str(), 4000); Serial.print(F("表情 -> ")); Serial.println(name); }
        else Serial.println(F("未知表情, 输入 help 查看列表"));
      }
      else Serial.println(F("未知命令 (输入 help 查看帮助)"));
    }
  } else if (pos < sizeof(buf) - 1) {
    buf[pos++] = c;
  }
}

// ============================================================================
//  WiFi 热点 + 网页控制
// ============================================================================
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Pocket Pet</title>
<style>
body{font-family:sans-serif;background:#141a2e;color:#eef;text-align:center;margin:0;padding:16px}
h2{color:#ffd166;margin:8px 0}
.card{background:#1d2a4a;border-radius:14px;padding:16px;max-width:420px;margin:0 auto;box-shadow:0 4px 14px rgba(0,0,0,.5)}
.lab{font-size:13px;color:#9aa7c7;margin-top:10px;display:block}
.bar{background:#2a3558;border-radius:8px;height:12px;overflow:hidden;margin-top:4px}
.bar>div{height:100%;border-radius:8px;transition:width .4s}
.b-h{background:#e94560}.b-m{background:#ffd166}.b-e{background:#4ecca3}
.info{font-size:14px;color:#c5cdea;margin:12px 0;line-height:1.6}
button{width:100%;padding:13px;margin:7px 0;font-size:16px;border:none;border-radius:10px;background:#3b82f6;color:#fff;cursor:pointer}
button:active{transform:scale(.97)}
.row{display:flex;gap:8px}
.row button{flex:1;background:#33416b}
</style>
</head><body>
<h2>&#128062; Pocket Pet 1.1</h2>
<div class="card">
<span class="lab">心情 (Happiness)</span>
<div class="bar"><div class="b-h" style="width:__H__%"></div></div>
<span class="lab">饱腹 (Hunger, 越高越饿)</span>
<div class="bar"><div class="b-m" style="width:__HUNGER__%"></div></div>
<span class="lab">精力 (Energy)</span>
<div class="bar"><div class="b-e" style="width:__E__%"></div></div>
<p class="info">心情: __MOOD__ &#9474; 状态: __STATE__ &#9474; 第 __DAY__ 天 &#9474; 余额: __BALANCE__</p>
<div class="row">
<button onclick="location='/?do=pet'">&#128075; 摸摸</button>
<button onclick="location='/?do=feed'">&#127828; 喂食</button>
<button onclick="location='/?do=play'">&#127918; 玩耍</button>
</div>
<div class="row">
<button onclick="location='/?do=sleep'">__SLEEPBTN__</button>
<button onclick="location='/?do=stats'">&#128200; OLED 状态页</button>
</div>
<div class="row">
<button onclick="location='/?do=mode'">&#128065; __MODEBTN__</button>
</div>
</div>
</body></html>)rawliteral";

String moodCN() {
  if (fainted) return "饿晕了";
  if (asleep)  return "睡觉中";
  if (currentFaceName == "love")      return "超开心";
  if (currentFaceName == "excited")   return "好兴奋";
  if (currentFaceName == "dance")     return "玩耍中";
  if (currentFaceName == "happy")     return "开心";
  if (currentFaceName == "sad")       return "难过";
  if (currentFaceName == "angry")     return "生气";
  if (currentFaceName == "sleepy")    return "犯困";
  if (currentFaceName == "thinking")  return "思考中";
  if (currentFaceName == "surprised") return "惊讶";
  if (currentFaceName == "dead")      return "饿晕了";
  return "发呆";
}

void handleRoot() {
  if (server.hasArg("do")) {
    String act = server.arg("do");
    if      (act == "pet")   doPet();
    else if (act == "feed")  doFeed();
    else if (act == "play")  doPlay();
    else if (act == "sleep") doSleepToggle();
    else if (act == "stats") showStatsScreen();
    else if (act == "mode")  toggleMode();
  }

  String html = FPSTR(index_html);
  html.replace("__H__", String(happiness));
  html.replace("__HUNGER__", String(hunger));
  html.replace("__E__", String(energy));
  html.replace("__MOOD__", moodCN());
  html.replace("__STATE__", fainted ? "饿晕了!" : (asleep ? "睡觉中" : "醒着"));
  html.replace("__DAY__", String((millis() - bootMs) / 86400000UL + 1));
  html.replace("__BALANCE__", deepseek_balance);
  html.replace("__SLEEPBTN__", asleep ? "&#128164; 叫醒" : "&#128164; 睡觉");
  html.replace("__MODEBTN__", petVisible ? "隐藏pet" : "召唤pet");
  server.send(200, "text/html; charset=utf-8", html);
}

// ============================================================================
//  Pocket Pet JSON API v1 (手环快应用 / 安卓配套App 用)
//    GET /api/state                        → 宠物全状态 JSON
//    GET /api/action?do=feed|pet|play|sleep|wake|mode|hide|summon|stats
//                                          → 执行动作并回传状态 JSON
//  协议契约见 software/band/README.md
// ============================================================================
void sendStateJson() {
  JsonDocument doc;              // ArduinoJson 7.x 写法（6.x 的 StaticJsonDocument 已移除）
  doc["v"] = 1;                      // 协议版本
  doc["hunger"] = hunger;            // 0~100, 越高越饿
  doc["happiness"] = happiness;      // 0~100
  doc["energy"] = energy;            // 0~100
  doc["asleep"] = asleep;
  doc["fainted"] = fainted;
  doc["visible"] = petVisible;       // true=召唤pet false=隐藏pet(时钟)
  doc["face"] = currentFaceName;     // 当前表情名 (happy/sad/sleepy/...)
  doc["day"] = (millis() - bootMs) / 86400000UL + 1;  // 存活天数
  doc["balance"] = deepseek_balance; // DeepSeek 余额文本
  doc["mode"] = petVisible ? "summon" : "hidden";
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void handleApiState() {
  sendStateJson();
}

void handleApiAction() {
  if (server.hasArg("do")) {
    String act = server.arg("do");
    if      (act == "pet")    doPet();
    else if (act == "feed")   doFeed();
    else if (act == "play")   doPlay();
    else if (act == "sleep")  doSleepToggle();
    else if (act == "wake")   { if (asleep) wakeUp(); }
    else if (act == "mode")   toggleMode();
    else if (act == "hide")   { if (petVisible) toggleMode(); }
    else if (act == "summon") { if (!petVisible) toggleMode(); }
    else if (act == "stats")  showStatsScreen();
    // 未知动作: 只回状态, 不报错
  }
  sendStateJson();
}

// ============================================================================
//  查询 DeepSeek 余额 (来自 a-4) —— 由后台任务 balanceTask 调用
// ============================================================================
void fetchDeepSeekBalance() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure(); // 跳过SSL证书校验, 简单但仅供测试, 正式使用建议加载根证书
  client.setTimeout(5); // 单次网络读写最多等 5 秒
  HTTPClient https;
  https.setTimeout(3000); // 请求整体超时 3 秒

  if (https.begin(client, "https://api.deepseek.com/user/balance")) {
    https.addHeader("Accept", "application/json");
    https.addHeader("Authorization", String("Bearer ") + deepseek_api_key);

    int httpCode = https.GET();
    if (httpCode == HTTP_CODE_OK) {
      String payload = https.getString();

      // 解析JSON (ArduinoJson 7.x 写法)
      JsonDocument doc;
      deserializeJson(doc, payload);

      // 提取余额, 根据你的账户币种选择对应索引 (通常为第一个)
      if (doc["balance_infos"].size() > 0) {
        snprintf(deepseek_balance, sizeof(deepseek_balance), "%.2f",
                 doc["balance_infos"][0]["total_balance"].as<float>());
        Serial.print(F("Balance: "));
        Serial.println(deepseek_balance);
      }
    } else {
      Serial.printf("[HTTPS] GET failed, error: %s\n", https.errorToString(httpCode).c_str());
    }
    https.end();
  }
}

// 后台余额任务: 网络等待会自动让出 CPU, 主循环(按键/动画/网页)永不卡死
void balanceTask(void* pvParameters) {
  (void)pvParameters;
  vTaskDelay(pdMS_TO_TICKS(3000));      // 先给 WiFi 一点连接时间
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      fetchDeepSeekBalance();
      vTaskDelay(pdMS_TO_TICKS(BALANCE_INTERVAL));   // 每 60 秒一次
    } else {
      vTaskDelay(pdMS_TO_TICKS(10000));              // 没网就 10 秒后再看
    }
  }
  vTaskDelete(NULL);
}

// ============================================================================
//  setup / loop
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println(F("=== Pocket Pet 1.1 ==="));
  randomSeed(micros());

  pinMode(BTN_PIN, INPUT_PULLUP);
  delay(10);
  if (digitalRead(BTN_PIN) == LOW) {
    Serial.println(F("[警告] 开机时 BOOT键/GPIO0 即为低电平!"));
    Serial.println(F("        按键可能虚焊/短路, 或 GPIO0 被外部拉低。"));
    Serial.println(F("        若上电后设备无响应, 多半进了下载模式, 请检查按键焊接。"));
  }

  Wire.begin(SDA_PIN, SCL_PIN);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("SSD1306 init failed!"));
    while (1);
  }

  // 开机画面
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);  display.println(F("Pocket Pet 1.1"));
  display.setCursor(0, 16); display.println(F("S2 Mini + 0.96 OLED"));
  display.setCursor(0, 32); display.println(F("AP: PocketPet"));
  display.setCursor(0, 48); display.println(F("STA: WiFi connecting..."));
  display.display();

  // WiFi: 热点(网页控制) + 连接家里路由器(NTP时间/DeepSeek余额)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.begin(ssid, password);      // 不阻塞, 后台连接
  WiFi.setSleep(false);            // 关省电, 热点更稳定

  // 初始化 NTP 时间 (北京时间 UTC+8)
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);

  server.on("/", handleRoot);
  server.on("/api/state", handleApiState);
  server.on("/api/action", handleApiAction);
  server.begin();

  delay(2000);

  bootMs = millis();
  lastStatTickMs = millis();
  lastInteractionMs = millis();
  lastClockMs = millis();
  showMood("happy", 3000);         // 开机先开心 3 秒 (带"说话"交替效果)

  // DeepSeek 余额查询放到独立任务里, HTTPS 再慢也不卡主循环 (按键/网页一直灵敏)
  xTaskCreate(balanceTask, "balance", 16384, NULL, 1, NULL);

  Serial.println(F("你好! 我是ACE (Pocket Pet)"));
  Serial.println(F("按键: 单击=摸摸 双击=玩耍 长按=喂食 | 长按后马上双击=切换模式"));
  Serial.println(F("模式: 召唤pet (长按+双击可切到 隐藏pet 时钟页)"));
  Serial.println(F("串口 help 看命令 | 手机连 PocketPet 热点: 192.168.4.1"));
}

void loop() {
  server.handleClient();

  // 联网成功后打印一次局域网 IP (手环/配套App 配置用)
  static bool staIpPrinted = false;
  if (!staIpPrinted && WiFi.status() == WL_CONNECTED) {
    staIpPrinted = true;
    Serial.print(F("[API] STA 已连接, 局域网地址: http://"));
    Serial.println(WiFi.localIP());
    Serial.println(F("[API] GET /api/state 查状态 | /api/action?do=feed|pet|play|sleep|wake|mode|hide|summon|stats 控制"));
  }
  handleButton();
  handleSerial();

  updateStats();          // 宠物属性始终在后台结算 (隐藏时也活着)
  updatePetBehavior();    // 表情决策始终运行 (隐藏时不绘制)
  updateAnimatedFace();
  updateIdleBlink();

  unsigned long now = millis();

  // 模式切换提示 (两种模式都显示)
  if (now < modeNoticeUntilMs) {
    renderModeNotice();
  } else {
    bool noticeJustEnded = (modeNoticeUntilMs != 0);
    modeNoticeUntilMs = 0;
    if (petVisible) {
      if (noticeJustEnded && currentFaceFrames != nullptr && currentFaceFrameCount > 0) {
        updateFaceBitmap(currentFaceFrames[currentFaceFrameIndex]);  // 提示结束立即重画脸部
      }
      updateDisplay();          // 状态页 (如有)
    } else {
      // 隐藏pet: 每 1 秒刷新一次时钟页
      if (now - lastClockMs >= CLOCK_REFRESH_MS) {
        lastClockMs = now;
        renderClock();
      }
    }
  }

  // 余额查询由后台任务 balanceTask 负责, 这里不再占用主循环

  delay(20);
}
