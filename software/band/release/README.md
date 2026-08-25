# Pocket Pet 手环控制 — 安装包（v1.0）

三端软件已完成并构建验证，本目录是**真机测试安装包**。详细步骤见上级目录 `M4真机联调指南.md`。

> ⚠️ **已知限制（v1.0）**：手环端点击「**切换模式**」按钮并**不会有反应**；
> 其余「喂食 / 玩耍 / 摸摸 / 睡觉」正常，手机 App 内的「切换模式」可正常用。

## 文件

| 文件 | 安装到 | 说明 |
| --- | --- | --- |
| `app-debug.apk` | 手机 | 桥接 App（com.pocketpet.band），需授予蓝牙/通知权限 |
| `com.pocketpet.band.debug.1.0.0.rpk` | 手环9 | 快应用（用**表盘自定义工具**安装） |

## 签名一致性（已就绪）

- APK 与 rpk 使用**同一证书**（SHA-256 `4E8E:1EE2:...`）——interconnect 通道的签名校验可通过
- 包名一致：`com.pocketpet.band`

## 安装顺序

1. **ESP32**：刷 `firmware/ace-firmware-main/ace-firmware-main.ino`（填 WiFi 凭据）→
   浏览器验证 `http://<IP>/api/state` 返回 JSON
2. **手机**：安装 `app-debug.apk`，首次打开授权蓝牙/附近设备权限
3. **手环**：表盘自定义工具 → 安装快应用 → 选 rpk
4. **联调**：手机保持 App 前台（或后台——BridgeService 保活）→ 手环打开 pocket-pet-band
   → 状态页应显示宠物属性；点按钮应控制 ESP32

## 预期界面

- 手环状态页：🐶 表情 + 饱腹/心情/精力三条 + 状态文字 + 第 N 天 + 6 个操作按钮
- 手机 App：连接日志实时滚动（收到手环消息 / ESP32 请求结果）
