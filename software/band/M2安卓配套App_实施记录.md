# M2 安卓配套 App 实施记录（研究结论已落地）

> 状态：**M2 代码完成**（桥接层 + 签名一致），待真机联调（M4）。
> 所属目标：小米手环9 快应用（interconnect）→ 安卓配套 App（HTTP）→ ESP32 宠物。

## 1. 架构（已确认并实现）

```
小米手环9 快应用 (Vela JS, @system.interconnect)
   │  interconnect 通道（xms-wearable-lib 提供；包名 com.pocketpet.band + 签名一致）
   ▼
安卓配套 App（companion-android，Java）
   │  HTTP GET http://<ESP32局域网IP>/api/state、/api/action?do=...
   ▼
ESP32 宠物大脑（固件，API v1 已写入 .ino）
```

## 2. 关键研究结论（已实现验证）

| 问题 | 结论 |
| --- | --- |
| interconnect 通道怎么实现 | **xms-wearable-lib AAR**（小米官方可穿戴 SDK：`Wearable.getNodeApi/getAuthApi/getMessageApi`）。参考实现 HyperbiliInterconnect 源码确认流程：`getConnectedNodes()` → `checkPermission(DEVICE_MANAGER)` → `requestPermission(DEVICE_MANAGER, NOTIFY)` → `messageApi.addListener` 收 / `sendMessage` 发 |
| 消息格式 | 信封 `{id, message}`，message 是字符串化的 `{msgtype, message}`。本应用 msgtype=`PET`，载荷 `{cmd:"get_state"|"action", do:...}`；响应 `{id, response}`，response 为字符串化的 `{cmd:"state", ...固件字段}` 或 `{cmd:"error", msg}` |
| 包名/签名 | applicationId=`com.pocketpet.band`（与快应用 manifest package 一致）；APK 用 `tools/pocketpet.jks` 签名（由 rpk 签名 pem 经 BouncyCastle 转换），证书 SHA-256 与 rpk 一致 ✅ |
| BLE 拓扑 | 第三方桥接与小米运动健康互斥（社区证据），大概率需接管连接；真机联调时验证（M4） |
| AuthKey | 社区方法（sh 脚本/BandBurg/AstroBox/表盘自定义工具读取），手环9 适配待实测（M4） |

## 3. 工程结构（companion-android/）

```
companion-android/
├── settings.gradle.kts / build.gradle.kts / gradle.properties
├── gradle/wrapper/            # Gradle 9.5.0
├── tools/
│   ├── pocketpet.jks          # 签名密钥库（与 rpk 同证书）
│   ├── PemToJks.java          # pem→jks 转换器（BouncyCastle）
│   ├── bcprov/bcpkix jar      # 转换器依赖
│   └── (PemToJks.class)
└── app/
    ├── build.gradle.kts       # applicationId=com.pocketpet.band, signing=pocketpet
    └── src/main/
        ├── AndroidManifest.xml    # BLE/网络权限
        ├── res/layout/activity_main.xml  # 调试台 UI
        └── java/com/pocketpet/band/
            ├── MainActivity.java       # 桥接初始化 + ESP32 调试台
            ├── bridge/WearableBridge.java      # SDK 连接/权限/收发
            ├── bridge/PetMessageHandler.java   # PET 消息→ESP32→回传
            ├── bridge/InterconnectStructures.java  # 信封结构
            └── esp32/Esp32Client.java, PetState.java  # HTTP 层
```

## 4. 构建产物

- `app/build/outputs/apk/debug/app-debug.apk`（com.pocketpet.band，pocketpet 签名）
- 手环端 `software/band/dist/com.pocketpet.band.debug.1.0.0.rpk`（同证书签名）

## 5. 遗留事项（M4 真机联调）

1. 手机安装 APK + 表盘自定义工具安装 rpk（需 AuthKey 建立连接）
2. 验证 BLE 拓扑：桥接期间小米运动健康是否可用（社区证据指向互斥）
3. 验证 getConnectedNodes/权限弹窗流程（手环端需确认授权）
4. 端到端：手环 status 页 → PET 消息 → App → ESP32 → 回传状态
5. 可选：前台服务保活、轮询间隔调优、离线提示

## 6. 补充发现与打磨记录（2026-08-25）

- **AAR 依赖确认**：xms-wearable-lib 的 manifest 声明 `<queries>` 依赖手机上的
  `com.mi.health`（小米运动健康）与 `com.xiaomi.wearable` —— 桥接通道经由小米运动健康的
  服务基础设施，手机必须已装并配对好手环（用户满足）。manifest 合并自动处理，无需手动声明。
- ESP32 地址持久化：SharedPreferences 记住上次填写的 IP（MainActivity）。
- 防重复监听：WearableBridge 增加 listening 守卫；onResume 只 refreshNodes 不重复 init。
- 内联样式绑定 `style="width: {{x}}%"` 确认受支持（vela-examples 官方示例 31 处）。
- 手环端 emoji 表情渲染为待实测项（不支持时状态页有文字兜底）。
