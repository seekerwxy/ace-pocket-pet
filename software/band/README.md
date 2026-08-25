# 手环端快应用（band）

> 版本 **v1.0**（手环快应用 v1.0 + 手机桥接 App v1.0）

小米手环9 上的 Vela JS 快应用 + 安卓桥接 App：远程查看/控制 Pocket Pet（ESP32 + OLED）。

> ⚠️ **已知限制（v1.0）**：手环端点击「**切换模式**」按钮并**不会有反应**（该功能尚未完善）；
> 其余「喂食 / 玩耍 / 摸摸 / 睡觉」均正常。手机 App 内的「切换模式」按钮可正常使用。

## 角色

```
小米手环9 (Vela 快应用, @system.interconnect)
   │  interconnect 通道（包名+签名一致，经 xms-wearable-lib）
   ▼
安卓配套 App (companion-android)
   │  HTTP GET /api/state、/api/action（局域网直连）
   ▼
ESP32-S2（STA 连家庭路由器, 固件内 WebServer:80）
   │
   ▼
宠物大脑（现有固件：属性/表情/行为状态机）
```

- 手机与 ESP32 必须在**同一家庭 WiFi** 下手环才能控制宠物
- 手机需安装小米运动健康并配对好手环（xms-wearable-lib 依赖）
- PC 仅是开发机（编译固件 / 开发快应用 / 侧载），运行时无依赖

## 工程（Vela 快应用，标准结构）

```
software/band/
├── package.json          # aiot-toolkit 构建（npm run build）
├── .gitignore
├── src/
│   ├── app.ux            # 应用入口
│   ├── manifest.json     # 包名 com.pocketpet.band, watch, features: fetch/vibrator/storage
│   ├── config-watch.json
│   ├── common/logo.png   # 应用图标
│   └── pages/
│       └── index/
│           └── index.ux  # M0 连接测试页（fetch + 振动）
└── dist/
    └── com.pocketpet.band.debug.1.0.0.rpk   # 构建产物（npm run build 生成）
```

> 项目约束：手环代码全部放本目录；仓库内其他文件一律不动，
> 唯一例外是 `firmware/ace-firmware-main/ace-firmware-main.ino`（M1 阶段加 API 端点）。

## 构建

```bash
cd software/band
npm install        # 首次
npm run build      # 产物在 dist/*.rpk
```

## 里程碑

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| M0 | 可行性调研：手环9 无 fetch，确定 interconnect + 安卓配套 App 路线 | ✅ 完成 |
| M1 | 固件加 `/api/state` + `/api/action`（JSON v1） | ✅ 已改 .ino，待刷机验证 |
| M2 | 安卓配套 App（xms-wearable-lib 桥接 + HTTP 访问 ESP32 + 签名一致） | ✅ 代码完成，APK 构建成功 |
| M3 | 手环快应用 interconnect 版（状态 / 操作 / 轮询 / 信封协议） | ✅ rpk 1.0.0 构建成功 |
| M4 | 真机联调与打磨（安装渠道：表盘自定义工具） | ⏳ 见 `M4真机联调指南.md` |

## 固件 API 契约 v1（ESP32 侧，已写入 .ino）

- `GET /api/state` → 宠物全状态 JSON：

```json
{"v":1,"hunger":40,"happiness":80,"energy":90,"asleep":false,"fainted":false,
 "visible":true,"face":"idle","day":1,"balance":"---","mode":"summon"}
```

| 字段 | 说明 |
| --- | --- |
| `hunger` | 饱腹度 0~100，**越高越饿** |
| `happiness` / `energy` | 心情 / 精力 0~100 |
| `asleep` / `fainted` | 睡觉中 / 饿晕倒地 |
| `visible` | true=召唤pet，false=隐藏pet(时钟) |
| `face` | 当前表情名（happy/sad/sleepy/...，见固件 FACE_LIST） |
| `day` | 存活天数（开机起算） |
| `balance` | DeepSeek 余额文本 |
| `mode` | "summon" / "hidden"（与 visible 一致） |

- `GET /api/action?do=feed|pet|play|sleep|wake|mode|hide|summon|stats` → 执行动作并回传同一份状态 JSON。
  动作语义与固件串口命令一致（喂食/摸摸/玩耍/睡觉切换/叫醒/模式切换/隐藏/召唤/OLED 状态页）。

## 术语

- **轮询间隔**：手环每隔 N 秒主动向 ESP32 请求一次宠物状态。
  默认 10s（可在设置页调 5~30s）；越短越及时但越耗电。

## M0 测试页用法

打开应用自动向 `src/pages/index/index.ux` 顶部的 `BASE_URL`（默认
`http://192.168.1.100/`）发一次请求，显示 HTTP 状态码和返回内容前 80 字符。
- **成功（HTTP 2xx）** → 手环→手机→ESP32 链路打通，M0 通过
- **失败** → 记录 errCode/msg，按排查表检查

按钮：`重新测试` 手动重试；`震动测试` 验证振动 API。

## ⚠️ 关键限制：手环9（标准版）不支持 fetch

官方 [fetch 支持明细](https://iot.mi.com/vela/quickapp/zh/features/network/fetch.html) 明确：**小米手环 9 / 9 Pro 不支持 fetch**，
社区也无手环9 直连 HTTP 的成功案例（手环9 无独立网络能力，联网须经手机中转）。
本目录的 M0 测试页用的是 fetch —— **在 AIoT-IDE 模拟器里可跑，但手环9 真机预期失败**。

真机上给手环9 联网的三条路线（详见 `Vela手环9快应用_工程搭建技术规格.md` 第 3 节）：

| 路线 | 说明 | 代价 |
| --- | --- | --- |
| A. 换手环 9 Pro | fetch 可用（仅 http，恰好匹配 ESP32 的 http://局域网IP） | 硬件成本 |
| B. AstroBox 网桥 FetchBridge | 手机装 AstroBox，快应用的 fetch 被桥接到手机执行 | 依赖第三方工具，需验证 |
| C. interconnect + 安卓配套 App | 手环快应用 ↔ 手机 App 通信，手机 App 完成真正的 HTTP | 需开发安卓 App（BLE+AuthKey+签名一致），工作量最大 |

**当前决策点**：M0 是否先在真机实测一次 fetch（若官方文档滞后、真机可用则一切照旧），
还是直接选定上述路线之一。见 README 顶部里程碑与项目讨论。

## 手环快应用 ↔ 安卓配套 App 消息协议 v1（interconnect 载荷）

**信封格式**（对齐社区验证过的实现 HyperbiliInterconnect）：

```json
// 手环 → App（interconnect.send 的 data 字段）：
{"id":"1730000000000",
 "message":"{\"msgtype\":\"PET\",\"message\":\"{\\\"cmd\\\":\\\"get_state\\\"}\"}"}

// App → 手环（messageApi.sendMessage 的字节，JSON）：
{"id":"1730000000000",
 "response":"{\"cmd\":\"state\",\"v\":1,\"hunger\":40,\"happiness\":80,\"energy\":90,
             \"asleep\":false,\"fainted\":false,\"visible\":true,\"face\":\"idle\",
             \"day\":1,\"balance\":\"---\"}"}
```

**msgtype=PET 载荷**：

| 手环 → App | 说明 |
| --- | --- |
| `{"cmd":"get_state"}` | 轮询宠物状态 |
| `{"cmd":"action","do":"feed"}` | 执行动作（feed/pet/play/sleep/wake/mode/hide/summon，同固件 API） |

| App → 手环（response 内） | 说明 |
| --- | --- |
| `{"cmd":"state", ...固件 /api/state 字段}` | 宠物状态（镜像固件） |
| `{"cmd":"error","msg":"..."}` | 错误（App 连不上 ESP32 等） |

> 传输层（xms-wearable-lib：NodeApi/AuthApi/MessageApi）由安卓配套 App 实现；
> 手环快应用需与安卓 App **包名一致（com.pocketpet.band）+ 签名一致**（JKS 由 rpk 签名 pem 转换，见 companion-android/tools/PemToJks.java）。
