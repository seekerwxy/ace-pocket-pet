# 小米手环9（192×490）Vela JS 快应用 —— 最小可编译工程搭建技术规格

> 面向读者：要在 AIoT-IDE（VSCode 扩展 `vela.aiot-project`）里创建/打开一个能编译的最小快应用工程，第一阶段做"fetch 测试页"。
> 所有代码块均为从官方文档/官方 demo 包/社区仓库**原样提取**或按其语法整理，可直接抄。
> ⚠️ 最重要的结论先放前面：**小米手环 9（非 Pro）不支持直接网络请求（fetch）**，官方支持明细明确列为"不支持"，社区至今也没有手环9直连 HTTP 的可行案例。详见第 3 节，那里给了备选方案。

---

## 0. 一分钟结论（TL;DR）

| 问题 | 结论 |
|---|---|
| 配置文件是 app.json 还是 manifest.json？ | **manifest.json**，放在 **`src/` 目录下**（`src/manifest.json`）。Vela 快应用没有 app.json。 |
| 页面文件 | 每个页面一个 **`.ux` 文件**（内含 `<template>`/`<style>`/`<script>` 三段），也可拆成 `.ux` + `.css` + `.js` |
| 发 HTTP 请求 | `import fetch from '@system.fetch'`，然后 `fetch.fetch({...})`（回调或 Promise）。**但手环9上不可用** |
| 手环9 能否请求 http:// 局域网 IP？ | **不能直接请求**（设备无直连网络能力）。仅 9 Pro 及部分手表系列可以，且 9 Pro 只支持 http、不支持 https |
| 产物扩展名 | 官方是 **`.rpk`**（不是 .vpk）：调试包 `dist/*.debug.rpk`，发布包 `dist/*.rpk` |
| 振动 | `vibrator.vibrate({mode:'long'|'short'})`，手环9 支持；`start/stop` 仅 Watch S5 支持 |
| 屏幕/设计稿 | 手环9 屏幕 192×490（跑道屏/胶囊形），manifest 里 `config.designWidth` 建议设 192 |

---

## 1. 工程根目录有哪些文件？

### 1.1 结论

标准 Vela 快应用工程（官方 demo `@aiot-project/vela-official-demo`、openvela `packages_fe_examples`、AIoT-IDE 新建模板均如此）：

```
项目根目录/
├── package.json          # npm 配置 + 构建脚本（aiot build/release/watch）
├── .npmrc                # 可选：npm 镜像，如 registry="https://registry.npmmirror.com/"
├── .eslintrc.json        # 可选
├── sign/                 # 发布签名（发布时自动生成或手动放）
│   ├── certificate.pem
│   └── private.pem
├── build/                # 构建中间产物（自动生成，无需手动维护）
├── dist/                 # 最终产物 .rpk（自动生成）
└── src/                  # ★ 源码目录，固定名称，不可更改
    ├── manifest.json     # ★ 项目配置（包名、权限、路由）
    ├── app.ux            # ★ 应用入口（全局生命周期/全局方法）
    ├── pages/            # ★ 页面目录
    │   └── index/
    │       └── index.ux
    ├── common/           # 公共资源（图片/样式/脚本）
    │   └── logo.png
    └── i18n/             # 可选：多语言
        ├── defaults.json
        ├── zh-CN.json
        └── en-US.json
```

- 官方文档原话："`src/` 是固定的目录名称，不可更改"（[项目概览](https://iot.mi.com/vela/quickapp/zh/guide/start/project-overview.html)）。
- 注意：网上部分老教程/老仓库（如 [B2048](https://github.com/leset0ng/B2048)、genkaim 博客）把 `manifest.json`/`app.ux`/`pages/` 直接放根目录，那是旧版布局；**新工程一律用 `src/` 布局**。
- 官方文档说 `dist/` 里生成的是 "rpk 包"（[项目概览](https://iot.mi.com/vela/quickapp/zh/guide/start/project-overview.html)）。

### 1.2 最小可编译工程（完整文件内容，直接抄）

**`package.json`**（取自官方 demo [@aiot-project/vela-official-demo](https://www.jsdelivr.com/package/npm/@aiot-project/vela-official-demo)，精简）：

```json
{
  "name": "esp32-status-demo",
  "version": "1.0.0",
  "description": "",
  "engines": {
    "node": ">=8.10"
  },
  "scripts": {
    "start": "aiot server --watch --open-nuttx",
    "build": "aiot build",
    "release": "aiot release",
    "server": "aiot server",
    "watch": "aiot watch"
  },
  "devDependencies": {
    "aiot-toolkit": "^1.0.12",
    "babel-eslint": "^10.0.1",
    "eslint": "^6.8.0",
    "eslint-plugin-ux": "^0.0.4"
  }
}
```

> openvela 官方示例 `weather` 用的是 `"aiot-toolkit": "2.0.3"`（[packages_fe_examples/weather/package.json](https://github.com/open-vela/packages_fe_examples/blob/dev/weather/package.json)），两个版本都能被 AIoT-IDE 向导识别。核心是 `aiot` 这个 CLI。

**`.npmrc`**（npm i 失败时用，官方文档建议）：

```
registry="https://registry.npmmirror.com/"
```

**`src/manifest.json`** —— 最小 fetch 测试页版本（字段见 1.3）：

```json
{
  "package": "com.example.esp32status",
  "name": "ESP32",
  "versionName": "1.0.0",
  "versionCode": 1,
  "minPlatformVersion": 1000,
  "icon": "/common/logo.png",
  "deviceTypeList": [
    "watch"
  ],
  "features": [
    { "name": "system.router" },
    { "name": "system.fetch" },
    { "name": "system.vibrator" },
    { "name": "system.prompt" },
    { "name": "system.network" }
  ],
  "config": {
    "logLevel": "log",
    "designWidth": 192
  },
  "router": {
    "entry": "pages/index",
    "pages": {
      "pages/index": {
        "component": "index"
      }
    }
  }
}
```

**`src/app.ux`**（应用入口，最小版）：

```html
<script>
export default {
  onCreate() { console.log('[app] onCreate') },
  onShow()   { console.log('[app] onShow') },
  onHide()   { console.log('[app] onHide') },
  onDestroy(){ console.log('[app] onDestroy') }
}
</script>
```

> app.ux 可定义全局数据/方法，页面里用 `this.$app.$def.xxx` 访问（[UX 文件文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/ux.html)）。

**`src/common/logo.png`**：192×192 的 png（官方要求图标 192×192）。随便放一张占位图即可。

**`src/pages/index/index.ux`**（fetch 测试页，详见第 3 节完整代码）。

**`sign/`**：发布（release）打包前需要，可用 IDE「发布」按钮自动生成，或手动执行（见第 5 节）。调试（debug）包不需要签名。

### 1.3 manifest.json 完整字段说明（[项目配置文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/manifest.html)）

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `package` | String | 是 | 应用包名，**确认与原生应用的包名不一致**，推荐 `com.company.module` 格式，如 `com.example.demo` |
| `name` | String | 是 | 应用名称，**6 个汉字以内**，显示在桌面图标/弹窗 |
| `icon` | String | 是 | 应用图标，192×192 即可，路径如 `/common/logo.png` |
| `versionName` | String | 否 | 版本名称，如 "1.0" |
| `versionCode` | Integer | 是 | 版本号，从 1 自增，**每次重新上传 +1** |
| `minAPILevel` | Integer | 否 | 最小 API 标准版本号，默认 1（官方 demo/模板实际用 `minPlatformVersion: 1000`，两者都在用） |
| `features` | Array | 否 | 接口权限声明，**绝大部分接口不声明就不能调用**，如 `{ "name": "system.fetch" }` |
| `config` | Object | 是 | 系统配置：`logLevel`（off/error/warn/info/log/debug）、`designWidth`（设计基准宽度） |
| `router` | Object | 是 | 路由：`entry`（首页名称）+ `pages`（页面名 → `{component, path?, launchMode?}`，component 与 ux 文件名一致） |
| `deviceTypeList` | Array | 否 | 现在只支持 `["watch"]` |
| `display` | Object | 否 | UI 显示配置，如 `backgroundColor` |
| `permissions` | Array | 否 | 权限申请，如 `[{ "name": "hapjs.permission.LOCATION" }]` |

官方示例代码（[manifest 文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/manifest.html)）：

```json
{
  "package": "com.company.unit",
  "name": "appName",
  "icon": "/Common/icon.png",
  "versionName": "1.0",
  "versionCode": 1,
  "minPlatformVersion": 1000,
  "features": [ { "name": "system.network" } ],
  "router": {
    "entry": "Hello",
    "pages": {
      "Hello": {
        "component": "hello",
        "path": "/"
      }
    }
  }
}
```

真实官方 demo 的 manifest（[vela-official-demo/src/manifest.json](https://cdn.jsdelivr.net/npm/@aiot-project/vela-official-demo@1.0.8/src/manifest.json)）里 features 一共声明了：`system.router / system.fetch / system.audio / system.request / system.app / system.device / system.configuration / system.storage / system.file / system.interconnect / system.vibrator / system.brightness / system.alarm / system.network`。最小工程只需要声明实际用到的。

---

## 2. 页面文件格式

### 2.1 结论

- 页面 = **`.ux` 文件**（不是 .js/.html/.css 组合，也不是 .ux 以外的扩展名）。一个 `.ux` 文件内含三段：`<template>`（HTML 风格结构）、`<style>`（CSS）、`<script>`（JS）。
- 也可拆分：`pages/detail/` 下放 `detail.ux`（**不能再含 `<template>` 标签**）+ `detail.css` + `detail.js`（[项目结构文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/project-structure.html)）。
- 模板语法类似 Vue：`{{ 变量 }}` 插值、`if/elif/else`、`for="{{list}}"`（循环里 `$item`/`$idx`）、`@click` / `onclick` 事件。
- 文本必须放在 `<text>` 组件里，否则不显示；`<template>` 下只能有一个根节点。
- CSS 支持：flex 布局、类选择器/ID 选择器/标签选择器/分组选择器；**不支持后代选择器、属性选择器、`*`、`+`、`>`、伪类**（[编写页面UI](https://iot.mi.com/vela/quickapp/zh/guide/start/user-interface.html)）。

官方 demo 的最小页面（[vela-official-demo/src/home/index.ux](https://cdn.jsdelivr.net/npm/@aiot-project/vela-official-demo@1.0.8/src/home/index.ux) 截取）：模板用 `<div>`/`<text>`，`@click` 绑事件，`{{}}` 绑数据，`<block if="{{xx}}">` 条件渲染。

### 2.2 页面生命周期（[生命周期文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/script/lifecycle.html)）

页面生命周期（写在页面 ux 的 `export default {}` 里）：
`onInit`（数据准备好）→ `onReady`（模板编译完成，可用 `this.$element(id)` 拿 DOM）→ `onShow` → `onHide` → `onDestroy`；另有 `onBackPress()`（右滑返回/实体返回键，返回 true 表示自己处理）、`onRefresh(query)`（singleTask 模式重新打开）、`onConfigurationChanged(event)`。

```js
export default {
  private: { lcList: [] },
  onInit()  { console.log('onInit') },   // 可读页面数据
  onReady() { console.log('onReady') },  // 适合发网络请求
  onShow()  { console.log('onShow') },
  onHide()  { console.log('onHide') },
  onDestroy(){ console.log('onDestroy'); /* 清理定时器/订阅 */ }
}
```

APP 生命周期（app.ux 里）：`onCreate / onShow / onHide / onDestroy / onError(e)`。

### 2.3 官方模板页面完整示例（AIoT-IDE 新建项目生成的默认模板，[luming 博客](https://www.luming.cool/posts/2025/08/build-a-quick-app-for-vela-devices/) 披露）

```html
<template>
  <div class="demo-page">
    <text class="title">{{ $t("a.b") }},欢迎打开{{ title }}</text>
    <!-- 点击跳转详情页 -->
    <input class="btn" type="button" value="跳转到详情页" onclick="routeDetail" />
  </div>
</template>

<script>
import router from "@system.router"

export default {
  // 页面级组件的数据模型，private 内定义的属性不允许被覆盖
  private: {
    title: "示例页面"
  },

  routeDetail() {
    // 跳转到应用内的某个页面
    router.push({
      uri: "/pages/detail"
    })
  }
}
</script>

<style>
.demo-page {
  flex-direction: column;
  justify-content: center;
  align-items: center;
}

.title {
  font-size: 20px;
  text-align: center;
}

.btn {
  width: 200px;
  height: 40px;
  margin-top: 20px;
  border-radius: 5px;
  background-color: #09ba07;
  font-size: 20px;
  color: #ffffff;
}
</style>
```

注意该模板里 `{{ $t("a.b") }}` 是多语言占位（i18n），不需要可以去掉。

### 2.4 数据对象：private / protected / public（[genkaim 博客](https://www.genkaim.top/posts/3f1ce327)）

- `public`：允许被外部传入数据覆盖
- `protected`：允许被应用内部页面请求的数据覆盖
- `private`：不允许被覆盖（最常用）

```js
export default {
  public: { localCnt: 0, plus: false },
  private: { title: '示例页面' }
}
```

---

## 3. 网络请求（重点：手环9 的现实）

### 3.1 官方 fetch API（[数据请求 fetch 文档](https://iot.mi.com/vela/quickapp/zh/features/network/fetch.html)）

接口声明（manifest features）：`{ "name": "system.fetch" }`

导入：

```js
import fetch from '@system.fetch'
// 或
const fetch = require('@system.fetch')
```

`fetch.fetch(OBJECT)` 参数：`url`(必填)、`data`(String/Object/ArrayBuffer)、`header`(Object)、`method`(GET/POST/PUT/DELETE/...，默认 GET)、`responseType`(text/json/file/arraybuffer)、`success`/`fail`/`complete` 回调。
success 返回：`code`(服务器状态码)、`data`(按 responseType 解析)、`headers`。

官方示例（回调式）：

```js
fetch.fetch({
  url: 'http://www.example.com',
  responseType: 'text',
  success: function (response) {
    console.log(`the status code of the response: ${response.code}`)
    console.log(`the data of the response: ${response.data}`)
    console.log(`the headers of the response: ${JSON.stringify(response.headers)}`)
  },
  fail: function (data, code) {
    console.log(`handling fail, errMsg = ${data}`)
    console.log(`handling fail, errCode = ${code}`)
  }
})
```

官方示例（Promise 式）：

```js
fetch.fetch({
  url: 'http://www.example.com',
  responseType: 'text'
}).then(res => {
  const result = res.data
  console.log(`the status code of the response: ${result.code}`)
  console.log(`the data of the response: ${result.data}`)
}).catch(error => {
  console.log(`handling fail, errMsg = ${error.data}`)
  console.log(`handling fail, errCode = ${error.code}`)
})
```

官方 demo 的真实 fetch 页面（[vela-official-demo/src/interface/network/fetch/index.ux](https://cdn.jsdelivr.net/npm/@aiot-project/vela-official-demo@1.0.8/src/interface/network/fetch/index.ux)）——注意它请求的是 **http://** 开头的地址：

```html
<template>
  <div class="column page">
    <text class="back" @click="back">返回</text>
    <text class="title">1. 数据请求 fetch</text>
    <div class="column group">
      <text>返回结果：{{result}}</text>
    </div>
  </div>
</template>

<script>
  import router from '@system.router'
  import fetch from '@system.fetch'

  export default {
    private: {
      result: ''
    },
    onReady() {
      const self = this;
      fetch.fetch({
        url: 'http://httpbin.org/get',
        // responseType: 'json',
        success: function (response) {
          self.result = JSON.stringify(response.data, null, 2);
          console.log(`the status code of the response: ${response.code}`)
          console.log(`the data of the response: ${response.data}`)
          console.log(`the titles of the response: ${JSON.stringify(response.titles)}`)
        },
        fail: function (data, code) {
          console.log(`handling fail, errMsg = ${data}`)
          console.log(`handling fail, errCode = ${code}`)
        }
      })
    },
    back() { router.back(); }
  }
</script>

<style>
  @import '../../../common/comm.css';
</style>
```

官方指南「数据获取」章节的实战写法（[数据获取](https://iot.mi.com/vela/quickapp/zh/guide/start/data-fetch.html)）——请求 HTTPS 天气接口并渲染：

```js
import router from '@system.router';
import fetch from '@system.fetch';

export default {
  private: { city: '武汉市', weather: { /* ... */ } },
  onReady() {
    let key = '<你的key>';
    fetch.fetch({
      url: `https://devapi.qweather.com/v7/weather/now?location=101200101&key=${key}`
    }).then(res => {
      const result = res.data;
      this.weather = result.data.now;   // 更新响应式数据
    }).catch(error => {
      console.log(`数据请求失败:`, error);
    })
  }
}
```

### 3.2 ⚠️ 关键：手环9 上 fetch 能不能用？

**官方支持明细（[fetch 文档·支持明细](https://iot.mi.com/vela/quickapp/zh/features/network/fetch.html)，中英文版一致）明确写着：**

| 设备 | 说明 |
|---|---|
| 小米 S1 Pro 运动健康手表 | 支持 |
| **小米手环 8 Pro** | **不支持** |
| **小米手环 9 / 9 Pro** | **不支持** |
| Xiaomi Watch S3 | 支持 |
| **Redmi Watch 4** | **不支持** |
| **小米手环 10** | **不支持** |
| Xiaomi Watch S4 | 支持 |
| REDMI Watch 5 | 支持 |
| REDMI Watch 6 | 支持 |
| Xiaomi Watch S5 | 支持 |

`system.network`（网络状态）的支持明细与上面完全一致（[网络信息 network](https://iot.mi.com/vela/quickapp/zh/features/system/network.html)）。

**社区实测证据（2024-2026）：**

1. [米环8P教程](https://www.bandbbs.cn/threads/9473/) 楼主明确写："部分设备的部分API用不了，比如8Pro无法使用网络请求。"
2. 澎湃哔哩（B站客户端）专为手环9 移植的 band9 分支说明："**band9分支默认启用interconnect联网，MB9P使用fetch**"（[HyperBilibili](https://github.com/Searchstars/HyperBilibili)、[HyperBilibili_Band band9](https://github.com/OnDriveLine/HyperBilibili_Band)）——即手环9 靠**应用间通信（interconnect，经手机 App 转发）**联网，9 Pro 才用 fetch。
3. 腕上漫画（[bandcomic](https://github.com/sf-yuzifu/bandcomic)）README：小米手环 9 / 10 / 8 Pro / Redmi Watch 4 列为**不支持**，"其他未列出的设备可能因缺失 fetch 功能而无法使用"；小米手环 10 Pro 需要用 AstroBox 的「网桥 FetchBridge」插件联网；9 Pro 完全适配（fetch 可用）。
4. 关于 9 Pro：[米坛教程「对于小米9Pro手环通过蓝牙进行网络连接的操作方法」](https://www.bandbbs.cn/threads/24134/) 说——官网虽标注 9Pro 不支持 fetch，但实测**9Pro 是支持 fetch 的，只是只支持 http 协议，https 压根不支持**（作者做的 AI 应用印证了这点，且"SSL 报错"）。另一个佐证（[bandcomic README](https://github.com/sf-yuzifu/bandcomic)）：部分设备直连能通国内 CDN，但**固件裁剪了 ECDHE 加密套件，无法与仅提供 ECDHE 套件的现代站点完成 TLS 握手（curl 35）**——这就是 https 报 SSL 错的原因。

**结论（手环9，192×490）：**
- ❌ 手环9 **没有**直连网络能力，`fetch.fetch({url: 'http://192.168.x.x/api/state'})` 在手环9 真机上**预期会失败**（官方列为不支持；社区无成功案例）。**这不只是"局域网限制"，是整个 fetch 能力在 9 系手环固件上被裁掉了。**
- ⚠️ 因此你的"手环9 通过 HTTP 轮询局域网 ESP32"方案，**第一阶段在模拟器里可以开发调试（模拟器支持 fetch），但真机（手环9）不可行**，除非走下面的替代路线。

**替代路线（真机上给手环9 联网的三种方式）：**

A. **换支持 fetch 的设备**：小米手环 9 Pro（fetch 可用，但**只支持 http，不支持 https**——恰好你的 ESP32 是 `http://192.168.x.x/api/state`，符合要求！）、Watch S3/S4/S5、REDMI Watch 5/6、S1 Pro。

B. **interconnect 应用间通信**（手环9 的常规联网方式，[设备通信 interconnect 文档](https://iot.mi.com/vela/quickapp/zh/features/network/interconnect.html)）：手环快应用 ↔ 手机上的配套安卓 App 通信，由手机 App 完成真正的 HTTP。示例：

```js
import interconnect from '@system.interconnect'

const connect = interconnect.instance()

// 查询连接状态（1=连接成功，2=断开）
connect.getReadyState({
  success: (data) => {
    if (data.status === 1) console.log('连接成功')
  }
})

// 发数据给手机 App
connect.send({
  data: { cmd: 'get_state', url: 'http://192.168.1.100/api/state' },
  success: () => {},
  fail: (data, code) => { console.log('send fail', code) }
})

// 收手机 App 返回的数据
connect.onmessage = (data) => {
  console.log('received:', data.data)
  // 更新页面
}
```

interconnect 前提：`manifest.json` 的 `package` 与安卓端包名一致、**签名一致**（需从安卓 .jks 提取证书/私钥；官方文档给了 keytool/openssl 转换步骤，或使用官方在线签名工具）。参考实现：[HyperbiliInterconnect](https://github.com/Searchstars/HyperbiliInterconnect)（安卓端）。

C. **AstroBox 网桥（FetchBridge）**（[bandcomic README](https://github.com/sf-yuzifu/bandcomic)、[AstroBox 教程](https://www.bandbbs.cn/threads/24538/)）：手机装 AstroBox（官网 astrobox.online），手环配对后，在 AstroBox 里装「网桥 FetchBridge」插件并监听你的应用包名，快应用里的 fetch 请求会被桥接到手机上执行。适用于"设备缺 fetch 能力"的场景（如手环10 Pro 强制使用）。

---

## 4. UI 能力（手环9 192×490）

### 4.1 可用组件（[组件文档](https://iot.mi.com/vela/quickapp/zh/components/)，与官方 demo 包内组件目录一致）

- 容器组件：`div`、`list`、`list-item`、`scroll`、`stack`、`swiper`
- 基础组件：`text`、`span`、`a`、`image`、`image-animator`、`progress`（type: horizontal|arc）、`marquee`、`chart`、`qrcode`、`barcode`
- 表单组件：`input`（type: button/checkbox/radio）、`picker`、`switch`、`slider`
- 没有 `<button>` 组件，按钮用 `<input type="button" value="文字">` 实现

### 4.2 触摸/点击事件（[通用事件文档](https://iot.mi.com/vela/quickapp/zh/components/general/events.html)）

写法：`on{eventName}` 或 `@{eventName}`，例如 `onclick="fn"` 或 `@click="fn"`。

| 事件 | 参数 | 说明 |
|---|---|---|
| touchstart | TouchEvent | 手指刚触摸 |
| touchmove | TouchEvent | 触摸后移动 |
| touchend | TouchEvent | 触摸结束 |
| click | MouseEvent | 点击 |
| longpress | MouseEvent | 长按 |
| swipe | `{ direction: "left"\|"right"\|"up"\|"down" }` | 快速滑动（有滚动条时不触发） |

```html
<template>
  <div>
    <text onclick="clickFunction1">line 1</text>
    <text @click="clickFunction2">line 2</text>
    <div class="root" @swipe="handleSwipe"></div>
  </div>
</template>
```

```js
export default {
  handleSwipe(eve) {
    if (eve.direction === 'right') {
      router.back()  // 右滑返回
    }
  }
}
```

### 4.3 多屏适配 / 设计稿尺寸（[适配规范](https://iot.mi.com/vela/quickapp/zh/guide/multi-screens/specs.html)、[FAQ](https://iot.mi.com/vela/quickapp/zh/guide/other/faq.html)）

- **px 不是物理像素**：Vela 的 px 是相对 `manifest.json` 里 `config.designWidth`（设计基准宽度）的单位，类似 rem，系统按屏幕宽度等比缩放。默认基准 480。**手环9 屏幕物理分辨率 192×490**（跑道屏/胶囊形），所以设计稿按 192 宽来做、`designWidth` 设 192 时，px 值 1:1 对应物理像素。
- 官方例子："336*480 屏幕 / 192*490 屏幕"、"466*466 屏幕 / 192*490 屏幕"（[适配规范](https://iot.mi.com/vela/quickapp/zh/guide/multi-screens/specs.html)）。各设备分辨率（[luming 博客](https://www.luming.cool/posts/2025/08/build-a-quick-app-for-vela-devices/)）：手环8 Pro 480×336、**手环9 192×490（圆角约 999px）**、手环9 Pro 480×336、手环10 212×520、红米手表4 390×450、红米手表5 432×514。
- 其他单位：`%` 百分比；`dp`（APILevel 3+，密度无关像素，需要 `device.getInfo()` 拿 DPR）；媒体查询 `@media screen and (shape: circle)` / `(shape: pill-shaped)` 可区分圆屏/胶囊屏。
- 布局：flex 为主（`flex-direction` + `justify-content` + `align-items`），`flex: 1` 均分。
- ⚠️ 模拟器坑（[米环9教程帖子](https://www.bandbbs.cn/threads/12207/)）：AIoT-IDE 模拟器选 192×490 预览第二次运行会显示异常，社区解法是"开发时用 466×466 模拟器、发布时把 designWidth 改成 192"，或删除模拟器目录下的 `vela_data.bin` 再运行。

### 4.4 手环9 的最小状态页（fetch 测试页完整代码，模拟器/9Pro 可用）

```html
<template>
  <div class="page">
    <text class="title">ESP32 状态</text>
    <input class="btn" type="button" value="请求 /api/state" onclick="fetchState" />
    <text class="status">{{statusText}}</text>
  </div>
</template>

<script>
  import fetch from '@system.fetch'

  export default {
    private: {
      statusText: '未请求'
    },
    onReady() {
      // 页面渲染完成，适合发请求（官方推荐在 onReady 里发）
      this.fetchState()
    },
    fetchState() {
      const self = this
      fetch.fetch({
        url: 'http://192.168.1.100/api/state',   // 换成你的 ESP32 局域网 IP
        responseType: 'json',
        header: { 'Content-Type': 'application/json' },
        method: 'GET',
        success: function (res) {
          self.statusText = JSON.stringify(res.data)
          console.log('code=' + res.code + ' data=' + JSON.stringify(res.data))
        },
        fail: function (data, code) {
          self.statusText = '请求失败 code=' + code
          console.log('fetch fail:', data, code)
        }
      })
    }
  }
</script>

<style>
  .page {
    flex-direction: column;
    justify-content: center;
    align-items: center;
    padding: 20px;
  }
  .title { font-size: 24px; margin-bottom: 20px; }
  .btn {
    width: 160px; height: 40px; margin-top: 20px;
    border-radius: 5px; background-color: #09ba07;
    font-size: 20px; color: #ffffff;
  }
  .status { margin-top: 20px; font-size: 16px; text-align: center; }
</style>
```

> 若要在真机（手环9）上看到效果，把 `fetchState` 换成 interconnect 发送（见 3.2-B），或换用支持 fetch 的设备（9 Pro：把 url 保持 http:// 即可）。

---

## 5. 构建与安装

### 5.1 前置依赖（[使用 AIoT-IDE 文档](https://iot.mi.com/vela/quickapp/zh/guide/start/use-ide.html)、[luming 博客](https://www.luming.cool/posts/2025/08/build-a-quick-app-for-vela-devices/)、[jishuzhan 实战](https://jishuzhan.net/article/2052632188781395969)）

- **Node.js**：必须（npm 装依赖）。openvela 教程建议 Node 18+；官方 demo engines 写的 `>=8.10`。
- **AIoT-IDE**（推荐）：官方独立安装包（基于 VSCode），Windows 直接下载：`https://vela-ide.cnbj3-fusion.mi-fds.com/vela-ide/ide/v1.7.0/AIoT_IDE_windows.exe`（luming 博客提供的直链）；官方页面：[安装环境](https://iot.mi.com/vela/quickapp/zh/guide/start/use-ide.html)（历史版本密码 99E6）。要求 Windows 10+ / macOS 14+ / Ubuntu 20.04+。
- **或者纯 VSCode + 扩展**：Marketplace 上的 **`vela.aiot-project`**（发布者 xiaomi-vela，约 1.1 万安装量，[Marketplace 页面](https://marketplace.visualstudio.com/items?itemName=vela.aiot-project)）——"aiot-ide 的 project 插件，为 aiot-ide 提供 Vela 项目初始化功能"。用法：`F1` / `Ctrl+Shift+P` 输入 `New Project` 打开创建项目的 webview；或在资源管理器右键 `New Project`。它负责**项目创建/打开**；编译由项目里的 `aiot-toolkit`（npm 包，`aiot build/release`）完成。
- **Platform Tools（adb）**：模拟器通信用（luming 教程：解压后设 `ANDROID_HOME` 环境变量 + Path 加 `%ANDROID_HOME%`）。
- **OpenSSL**：仅 release 打包签名需要；Windows 需装并加入 Path（`openssl req -newkey rsa:2048 -nodes -keyout private.pem -x509 -days 3650 -out certificate.pem`）。
- **JDK**：luming 教程要求装（JDK 24）。
- **不需要 Python**：Python 是 openvela 原生开发（`vela.vs-aiot-ide-vela` 插件）才用的，快应用 JS 开发用不到。**没有单独的"Vela SDK"**——SDK 就是 npm 的 `aiot-toolkit` + 模拟器镜像（IDE 里"初始化模拟器环境"自动下载）。

### 5.2 新建项目 / 导入项目

- 独立 AIoT-IDE：菜单 **文件 → 新建项目** → 左侧选 **watch**（或 quickApp）→ 选模板（基础模板/开发示例模板等）→ 填项目名和路径 → 创建。（[新建项目文档](https://iot.mi.com/vela/quickapp/zh/tools/project/creat-project.html)）
- 导入已有工程：文件 → 打开文件夹，选中含 `package.json` 的项目根目录。
- 打开项目后右侧开发向导会提示：**安装项目依赖**（npm i）→ **初始化模拟器环境**（点"检查模拟器环境，创建模拟器实例"→ 自动安装，约 5 分钟下载镜像）→ 创建模拟器实例（新建，选设备）。
- npm i 失败排查：PowerShell 执行策略报错 → 管理员 PowerShell 执行 `Set-ExecutionPolicy RemoteSigned`（[luming 博客](https://www.luming.cool/posts/2025/08/build-a-quick-app-for-vela-devices/)）；网络问题 → 项目根建 `.npmrc` 写 `registry="https://registry.npmmirror.com/"`（[使用 AIoT-IDE 文档](https://iot.mi.com/vela/quickapp/zh/guide/start/use-ide.html)）。

### 5.3 编译 / 打包（产物是 .rpk，不是 .vpk）

- 开发模式：点 banner 栏「**打包**」按钮（等价 `npm run build`）→ 生成 `dist/*.debug.rpk`（调试包）和 `build/`（编译后的 js）。调试包可直接装真机。
- 生产模式：点「**发布**」按钮（等价 `npm run release`）→ 首次会弹窗创建签名（自动在 `sign/` 生成 `private.pem` + `certificate.pem`，需要 openssl）→ 生成 `dist/*.rpk`（release 包）。
- 命令行：`npm run build` / `npm run release` / `npm run watch`（AIoT-IDE 内部就是跑这些脚本，[demo package.json](https://www.jsdelivr.com/package/npm/@aiot-project/vela-official-demo)）。
- 编译参数可通过项目根 `quickapp.config.js` 配置：`module.exports = { cli: { devtool: "source-map" } }`；`aiot build -h` 看全部参数（--enable-jsc、--enable-protobuf、--enable-custom-component 等，[编译参数文档](https://iot.mi.com/vela/quickapp/zh/guide/start/toolkit-params.html)）。

### 5.4 真机安装（三种途径）

**A. 官方通道：小米运动健康（Debug 版）**（[FAQ](https://iot.mi.com/vela/quickapp/zh/guide/other/faq.html)，官方原话）：
1. 手机装小米运动健康（官方说明：目前通过商务拉群对接方式提供 Debug 版；开发 vela 三方应用需求可邮件联系 changjian@xiaomi.com）；
2. 小米运动健康 → 【我的】→【关于】→【Debug】；
3. 点击【第三方应用】→【Click to input package name】（随便输个字符，卸载时才需要详细包名）→ 选【Install third app】→ 选择本地 rpk 文件安装；
4. 安装成功有 Toast 提示。
5. 看真机日志：Debug →【拉取固件日志】，日志在手机 `/sdcard/Android/data/com.mi.health/files/log`。

**B. AstroBox（社区最常用，免费/捐赠，支持手环9）**（[AstroBox V2 教程](https://www.bandbbs.cn/threads/24538/)）：
1. 官网（astrobox.online，iOS 可 App Store）下载安装 AstroBox；注册账号，登录小米账号，导入小米运动健康绑定的设备；
2. 手环进入配对模式：手环 设置 → 系统操作 → 连接新手机（Redmi Watch 6 之后为 设置 → 我的设备 → 连接新手机）；
3. AstroBox 里搜索并配对设备（需要 AuthKey：小米运动健康【我的】→【关于】→ 连点 logo 10 次开 Debug，用表盘自定义工具的 AuthKey 读取工具，或 https://ikun-cxkpro.top/miwear-auth/ 从日志 zip 提取）；
4. 装本地 rpk：点"队列"（设置上方的列表图标）→ 右上角选资源类型 → 选本地 rpk 文件安装。
5. 手环9/9 Pro/10、Watch S3/S4/S5、红米 Watch5/6 均支持。

**C. 表盘自定义工具**（[米环8P教程](https://www.bandbbs.cn/threads/9473/) 提到的"实机安装调试：使用表盘自定义工具安装或者 debug 模块安装"）。

---

## 6. 振动 API（[振动 vibrator 文档](https://iot.mi.com/vela/quickapp/zh/features/system/vibrator.html)）

接口声明：`{ "name": "system.vibrator" }`

```js
import vibrator from '@system.vibrator'

// 简单振动：mode 为 "long"（长振）或 "short"（短振），默认 long
vibrator.vibrate({ mode: 'long' })
vibrator.vibrate({ mode: 'short' })
```

官方 demo 页面（[vela-official-demo vibrator/index.ux](https://cdn.jsdelivr.net/npm/@aiot-project/vela-official-demo@1.0.8/src/interface/system/vibrator/index.ux)）：

```html
<template>
  <div class="column page">
    <input type="button" class="btn" onclick="vibrator" value="触发震动" />
  </div>
</template>
<script>
  import vibrator from '@system.vibrator'
  export default {
    vibrator() {
      vibrator.vibrate({ mode: 'long' })
    }
  }
</script>
```

⚠️ 支持明细：`vibrate` —— **小米手环 9 / 9 Pro 支持**（8 Pro、S3、红米4、手环10、S4、红米5/6、S5 也支持）；但 `vibrator.start(duration, interval, count)`、`vibrator.stop(id)`、`vibrator.getSystemDefaultMode()` **只有 Xiaomi Watch S5 支持**，手环9 上不要用。

---

## 7. 关键坑清单（血泪经验汇总）

1. **手环9 没有 fetch/网络**（官方支持明细 + 社区实测），真机直连 HTTP 不可行；开发请在模拟器进行，真机走 interconnect（手机 App 中转）或 AstroBox 网桥，或换 9 Pro（http 可用、https 不可用）。米坛帖子提到的"SSL 报错"= https 在部分设备握手失败（固件裁剪 ECDHE 加密套件，等价 curl 35）。
2. **包名**：`com.xxx.yyy` 格式，**不得与原生应用包名一致**；应用名 ≤ 6 个汉字；`versionCode` 每次 +1。（[manifest 文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/manifest.html)）
3. **接口必须声明**：所有 `@system.*` 接口都要在 manifest `features` 里声明，否则调用失败（[FAQ/文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/manifest.html)）。
4. **src/ 目录固定**，manifest.json 必须在 src/ 下。
5. **template 只能有一个根节点**；文本必须包在 `<text>` 里。
6. **CSS 选择器受限**：不支持后代/属性/`*`/`+`/`>`/伪类；`background` 用 `background-color`；资源路径：被别的文件导入的代码文件里引用资源必须写绝对路径 `/common/xxx.png`（编译时目录会变）（[项目结构文档](https://iot.mi.com/vela/quickapp/zh/guide/framework/project-structure.html)）。
7. **模拟器 ≠ 真机**：模拟器能跑的真机不一定能跑（[cnblogs 血泪经验](https://www.cnblogs.com/HPC2H2/p/19504076)）。
8. **模拟器 192×490 二次运行显示异常 bug**：用 466×466 模拟器 + 发布时 designWidth 192；或删模拟器目录 `vela_data.bin`（[米环9教程](https://www.bandbbs.cn/threads/12207/)）。
9. **PowerShell 执行策略**导致 `npm i` 失败 → `Set-ExecutionPolicy RemoteSigned`；npm 慢 → `.npmrc` 用 npmmirror 镜像。
10. **release 签名需要 openssl**（Windows 常缺）；签名文件放 `sign/`；涉及 interconnect 通信时签名必须与安卓端一致（[FAQ](https://iot.mi.com/vela/quickapp/zh/guide/other/faq.html)、[interconnect 文档](https://iot.mi.com/vela/quickapp/zh/features/network/interconnect.html)）。
11. **内存/性能**：UI 无关数据别放响应式数据对象里；页面销毁要清定时器；频繁更新 UI 的代码要简单（styles 一维，复杂则不响应）（[cnblogs](https://www.cnblogs.com/HPC2H2/p/19504076)、[jishuzhan](https://jishuzhan.net/article/2052632188781395969)）。
12. **列表闪烁**：for 循环数据更新闪烁时加 `tid`（[FAQ](https://iot.mi.com/vela/quickapp/zh/guide/other/faq.html)）。
13. 产物是 **.rpk** 不是 .vpk；debug 包在 `dist/`，改包名重装时建议先卸载旧包（interconnect 文档的"真机测试建议先输入包名 uninstall 老包"）。
14. 自定义组件无法与父页面直接通信（父页面里定义函数）；组件用 `<import name="xx" src="./xx.ux">`（[cnblogs](https://www.cnblogs.com/HPC2H2/p/19504076)）。
15. 真机日志：小米运动健康 Debug → 拉取固件日志；或用模拟器 console。

---

## 8. 未查到的项（不编造）

- **手环9（非 Pro）上 fetch 成功的社区案例：未查到**。所有证据（官方支持明细、HyperBilibili band9 用 interconnect、bandcomic 不支持手环9）都指向"手环9 无 fetch"。如果你手头的真机实测发现可用，请以实测为准并回传结果。
- **AstroBox 官方 App 下载直链：未查到**（官网 astrobox.online；安装包按设备分发）。
- **表盘自定义工具官方下载链接：未查到**（社区第三方 App）。
- **AIoT-IDE 各版本下载直链**：只有 luming 博客的 v1.7.0 Windows 直链；官方正式下载入口在[安装环境](https://iot.mi.com/vela/quickapp/zh/guide/start/use-ide.html)页面（历史版本密码 99E6）。
- **手环9 是否支持 `system.request`（上传下载）**：官方 request 文档未列出 9 系支持明细，未查到；按不支持处理。
- **`config-watch.json`（官方 demo 里的 2 字节 `{}` 文件）的确切用途：未查到**。官方 demo 和 B2048 里都有，疑似 watch 项目模板产物，非必需，可不建。

---

## 9. 来源汇总（本规格所有结论的出处）

**官方文档（iot.mi.com/vela/quickapp）**
- 项目概览（目录结构）：https://iot.mi.com/vela/quickapp/zh/guide/start/project-overview.html
- 项目结构：https://iot.mi.com/vela/quickapp/zh/guide/framework/project-structure.html
- 项目配置（manifest 字段）：https://iot.mi.com/vela/quickapp/zh/guide/framework/manifest.html
- UX 文件：https://iot.mi.com/vela/quickapp/zh/guide/framework/ux.html
- 生命周期：https://iot.mi.com/vela/quickapp/zh/guide/framework/script/lifecycle.html
- 编写页面UI：https://iot.mi.com/vela/quickapp/zh/guide/start/user-interface.html
- 数据获取（fetch 实战）：https://iot.mi.com/vela/quickapp/zh/guide/start/data-fetch.html
- 数据请求 fetch（**支持明细：手环9 不支持**）：https://iot.mi.com/vela/quickapp/zh/features/network/fetch.html （EN: https://iot.mi.com/vela/quickapp/en/features/network/fetch.html）
- 设备通信 interconnect：https://iot.mi.com/vela/quickapp/zh/features/network/interconnect.html
- 网络信息 network：https://iot.mi.com/vela/quickapp/zh/features/system/network.html
- 振动 vibrator：https://iot.mi.com/vela/quickapp/zh/features/system/vibrator.html
- 适配规范（designWidth/px/dp/媒体查询）：https://iot.mi.com/vela/quickapp/zh/guide/multi-screens/specs.html
- 使用 AIoT-IDE（安装/打包/签名）：https://iot.mi.com/vela/quickapp/zh/guide/start/use-ide.html
- 新建项目/项目类型：https://iot.mi.com/vela/quickapp/zh/tools/project/creat-project.html 、https://iot.mi.com/vela/quickapp/zh/tools/project/template.html
- 编译参数：https://iot.mi.com/vela/quickapp/zh/guide/start/toolkit-params.html
- 常见问题（真机安装/designWidth/签名）：https://iot.mi.com/vela/quickapp/zh/guide/other/faq.html
- 组件：https://iot.mi.com/vela/quickapp/zh/components/ ；通用事件：https://iot.mi.com/vela/quickapp/zh/components/general/events.html ；input：https://iot.mi.com/vela/quickapp/zh/components/form/input.html ；progress：https://iot.mi.com/vela/quickapp/zh/components/basic/progress.html

**官方 demo / 示例仓库**
- @aiot-project/vela-official-demo（npm，含 manifest/app.ux/fetch/vibrator 页面原文件）：https://www.jsdelivr.com/package/npm/@aiot-project/vela-official-demo ；README：https://cdn.jsdelivr.net/npm/@aiot-project/vela-official-demo@1.0.8/README.md
- openvela/packages_fe_examples（home-control、weather 等示例）：https://github.com/open-vela/packages_fe_examples （gitee: https://gitee.com/open-vela/packages_fe_examples）

**社区仓库**
- HyperBilibili（9 Pro 用 fetch / band9 用 interconnect）：https://github.com/Searchstars/HyperBilibili 、https://github.com/OnDriveLine/HyperBilibili_Band
- bandcomic 腕上漫画（手环9 不支持 fetch；ECDHE/curl35；AstroBox 网桥）：https://github.com/sf-yuzifu/bandcomic
- B2048：https://github.com/leset0ng/B2048 ；JSLab：https://github.com/cciccicu/JSLab ；Halo-Signal：https://github.com/mu-zi-lee/Halo-Signal ；BcReader：https://github.com/BeiChen-CN/BcReader

**米坛社区**
- 米环8P教程（8Pro 无网络请求）：https://www.bandbbs.cn/threads/9473/
- 米环9教程（模拟器 192×490 bug、vela_data.bin）：https://www.bandbbs.cn/threads/12207/
- 9Pro 蓝牙联网教程（**9Pro fetch 可用但仅 http、https 不支持**）：https://www.bandbbs.cn/threads/24134/
- AstroBox V2 快速上手（配对/AuthKey/装 rpk）：https://www.bandbbs.cn/threads/24538/
- 澎湃哔哩 环9版发布帖（interconnect 联网）：https://www.bandbbs.cn/threads/13155/

**博客/教程**
- luming：从零开始为小米穿戴设备编写快应用（环境/模板/分辨率/发布）：https://www.luming.cool/posts/2025/08/build-a-quick-app-for-vela-devices/
- genkaim：velaOS快应用快速入门（结构/生命周期/完整示例）：https://www.genkaim.top/posts/3f1ce327
- cnblogs HPC2H2：AIoT-IDE 血泪经验（事件/坑）：https://www.cnblogs.com/HPC2H2/p/19504076
- jishuzhan：openvela快应用开发实战（环境/UX/模板语法/优化）：https://jishuzhan.net/article/2052632188781395969
- VSCode Marketplace 扩展 vela.aiot-project：https://marketplace.visualstudio.com/items?itemName=vela.aiot-project
