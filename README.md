# Ace Pocket Pet（口袋宠物）

> 项目版本 **v1.0** ｜ 固件版本 **Pocket Pet 1.0** ｜ 平台：Lolin S2 mini (ESP32-S2) + 0.96" SSD1306 OLED

一个跑在 **一块 Lolin S2 mini + 一块 0.96 寸 OLED** 上的桌面电子宠物：

开机就是一只**会眨眼、会说话、有情绪**的小宠物；一个手势就能把它藏起来，OLED 立刻变成**大字体时钟 + DeepSeek 余额监视器**。宠物藏在屏幕后面时，属性照样在后台结算，随时可以再召唤出来。

---

## 功能一览

**宠物系统**
- 表情系统内置 **30+ 种表情/动作**（含多帧动画）：发呆眨眼、思考、跳舞、睡觉打呼、饿晕倒地…… 见 `firmware/ace-firmware-main/face-bitmaps.h`
- 互动反应会在「表情 / talk_表情」两帧间交替，看起来像在"说话"
- 属性系统：**饱腹 / 心情 / 精力** 三项 0~100，每 30 秒结算一次
- 自动行为：饿了会难过、更饿会生气；精力低会打瞌睡 8 秒后自动入睡，睡饱自醒；饿晕会倒地，喂食才能救活
- 存活天数统计（从开机起算）

**两种模式**

| 模式 | 屏幕显示 | 默认 |
| --- | --- | --- |
| 召唤 pet | 电子宠物（可互动） | 开机默认 |
| 隐藏 pet | 日期 + 大字体时钟 + DeepSeek 余额 | 按键手势切换 |

**三种控制方式**
1. 板载 BOOT 按键手势（单击 / 双击 / 长按 / 组合手势）
2. 串口命令（USB 连接电脑）
3. WiFi 热点 + 网页（手机连上即可操作）

**联网功能（可选）**
- 连接家里路由器 → NTP 自动校时（北京时间 UTC+8）
- DeepSeek 余额查询 —— 放在独立 FreeRTOS 后台任务里跑，HTTPS 再慢也不会卡动画和按键

---

## 硬件

| 部件 | 型号 | 数量 | 说明 |
| --- | --- | --- | --- |
| 主控 | Lolin S2 mini（ESP32-S2，4MB Flash） | 1 | 板载 BOOT 按键（GPIO0），USB-C 原生 USB，免驱动 |
| 屏幕 | 0.96" OLED，SSD1306，128×64，I2C | 1 | I2C 地址 0x3C |
| 连接线 | 30 AWG 硅胶线（彩色飞线） | 4 条（约 5cm/条） | 手工焊接，比杜邦线整洁可靠 |
| 固定 | 502 胶水 | 1 管 | 把屏幕粘在板子上，无需其他固定件 |

接线速查（详细步骤见组装指南）：

```
 OLED               Lolin S2 mini
 VCC   ───────────►  3V3
 GND   ───────────►  GND
 SCL   ───────────►  GPIO9（丝印 9）
 SDA   ───────────►  GPIO8（丝印 8）
```

---

## 快速开始

1. **买硬件** → [`hardware/bom/README.md`](hardware/bom/README.md)
2. **组装 + 刷固件** → [`hardware/build-guide/README.md`](hardware/build-guide/README.md)
3. 玩法速查见下

---

## 玩法速查

### 按键（板载 BOOT / GPIO0）

| 操作 | 召唤模式 | 隐藏模式 |
| --- | --- | --- |
| 单击 | 摸摸 | 召唤宠物 |
| 双击 | 玩耍 | — |
| 长按 1.2 秒 | 喂食 | —（仅作为切换手势） |
| 长按后 1 秒内双击 | 切换到隐藏模式 | 切换到召唤模式 |

> 小技巧：隐藏模式下按键不会"失灵"——单击就能把宠物叫回来。

### 串口命令（波特率 115200）

| 命令 | 作用 |
| --- | --- |
| `feed` | 喂食 |
| `pet` | 摸摸 |
| `play` | 玩耍 |
| `sleep` / `wake` | 睡觉 / 叫醒 |
| `stats` | 查看属性（OLED 同步显示状态页） |
| `mood <表情>` | 指定表情 |
| `mode` / `hide` / `summon` | 切换模式 |
| `help` | 查看帮助 |

常用表情：`happy sad angry love excited sleepy thinking confused surprised dead dance cute wave rest idle idle_blink`
（还有 `walk swim point pushup freaky bow worm shake shrug crab` 等隐藏款，`mood` 后面输入试试）

### 网页控制

手机连接 WiFi 热点 **PocketPet**（密码 `12345678`），浏览器打开 **http://192.168.4.1**，可以看到心情 / 饱腹 / 精力进度条和 DeepSeek 余额，点按钮即可喂食、玩耍、睡觉、切换模式。

---

## 目录结构

```
ace-pocket-pet/
├── README.md                       # 项目介绍（本文件）
├── hardware/
│   ├── bom/README.md               # 购买指南
│   └── build-guide/README.md       # 组装 + 刷固件指南
└── firmware/
    └── ace-firmware-main/
        ├── ace-firmware-main.ino   # 主程序（用 Arduino IDE 打开这个文件）
        └── face-bitmaps.h          # 表情位图（30+ 表情，含多帧动画）
```

---

## 常见问题（速查）

| 现象 | 排查方向 |
| --- | --- |
| 屏幕不亮 / 显示乱码 | 接线 / 焊接（虚焊、短路）与 I2C 地址（0x3C） |
| 串口监视器没输出 | Tools → USB CDC On Boot: Enabled |
| 上传失败 / 卡在 Connecting | 按住 BOOT 再按 RESET 进入下载模式 |
| 余额一直显示 `---` | 没连上家里 WiFi，或 API Key 填错 |
| 网页打不开 | 确认连的是 PocketPet 热点，访问 http://192.168.4.1 |

完整排查表见 [组装指南 → 故障排查](hardware/build-guide/README.md#8-故障排查)。

---

## 安全提示

固件顶部"配置区域"需要填你的 WiFi 账号密码和 DeepSeek API Key（`ace-firmware-main.ino` 第 26~28 行，目前是 `YOUR_` 占位符）。**请替换成你自己的**，不要把包含真实 API Key 的固件提交到公开仓库或分享给别人。
