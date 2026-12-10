<a id="top"></a>

<p align="right"><b>中文</b> | <a href="README_EN.md">English</a></p>

<h1 align="center">TinyRT SDK</h1>

<p align="center">用 C 写圆屏小游戏和轻应用，一条命令装进 Magie。</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-0.4.11-blue" alt="SDK 0.4.11">
  <img src="https://img.shields.io/badge/License-GPL3.0%20%2B%20App%20Exception-green" alt="GPL-3.0 + 应用例外">
  <img src="https://img.shields.io/badge/ABI-1-orange" alt="ABI 1">
  <img src="https://img.shields.io/badge/API%20Level-13-purple" alt="API Level 13">
  <a href="https://github.com/No-Chicken/tinyrt-sdk/stargazers"><img src="https://img.shields.io/github/stars/No-Chicken/tinyrt-sdk.svg" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="#showcase">作品</a> ·
  <a href="#quickstart">三步上手</a> ·
  <a href="#features">能做什么</a> ·
  <a href="#docs">文档</a> ·
  <a href="#contributing">参与贡献</a> ·
  <a href="#license">开源协议</a>
</p>

TinyRT SDK 是 [TinyRT](https://github.com/No-Chicken/tinyrt) 的应用开发工具包。你用普通 C 写一个应用，SDK 把它编译成 WebAssembly 和设备 AOT，打包成 `.trpkg`，在电脑上预览圆屏画面，再通过 USB 或蓝牙装到 [Magie 魔法挂坠](https://github.com/No-Chicken/Magie)。应用跑在沙箱里，只能使用自己声明的权限，安装应用不需要重新烧录固件。

不需要 ESP-IDF，也不需要烧录固件。

<a id="showcase"></a>

## 作品

<table>
  <tr>
    <td width="50%"><a href="examples/puff/README.md"><img src="examples/puff/poster.png" alt="气球冒险"></a><br><b>气球冒险</b>：对着徽章吹气飞上天，4 个世界 16 关</td>
    <td width="50%"><a href="examples/pixel_quest/README.md"><img src="examples/pixel_quest/poster.png" alt="Pixel Quest"></a><br><b>Pixel Quest</b>：原创横版跳跃，倾斜或按住两侧移动</td>
  </tr>
  <tr>
    <td><a href="examples/flappy/README.md"><img src="examples/flappy/poster.png" alt="Flappy"></a><br><b>Flappy</b>：满屏像素场景，点击起跳</td>
    <td><a href="examples/wave_sim/README.md"><img src="examples/wave_sim/poster.png" alt="Wave"></a><br><b>Wave</b>：400 粒子水面，跟着重力晃动</td>
  </tr>
  <tr>
    <td><a href="examples/voice_assistant/README.md"><img src="examples/voice_assistant/poster.png" alt="语音助手"></a><br><b>语音助手</b>：按住说话，连接小智语音服务</td>
    <td>更多作品见 <a href="https://magie-play.com/">Magie Play 社区</a>，欢迎投稿。</td>
  </tr>
</table>

<a id="quickstart"></a>

## 三步上手

需要 Python 3.10+ 和 [Zig 0.13.0](https://ziglang.org/download/)（或支持 wasm32 的 Clang）。Windows 还需要 [VC++ 运行库](https://learn.microsoft.com/zh-CN/cpp/windows/latest-supported-vc-redist)。

**1. 创建项目**

```powershell
python -m pip install -r requirements.txt
python tools/tinyrt.py new my-game --title "My game" --template game
```

**2. 编译并在电脑上预览**

```powershell
python tools/tinyrt.py build my-game --cc path/to/zig.exe
python tools/tinyrt.py run my-game --frames 0,330
```

`build/preview/` 下会生成 466×466 的圆屏截图。

**3. 装到 Magie**

在挂坠上打开「应用大厅 → + 添加」，用 USB 连接电脑：

```powershell
python tools/tinyrt.py pack my-game
python tools/tinyrt.py install my-game/build/my-game.trpkg
```

在设备上确认后回大厅启动。开发固件还可以用 `python tools/tinyrt.py dev my-game --watch`：打包、安装、启动并持续输出应用日志，改了代码自动重装。

> [!TIP]
> 可以把 [AGENTS.md](AGENTS.md) 和 [API 参考](docs/api.md) 交给 AI，让它帮你写应用。

<a id="features"></a>

## 能做什么

| 能力 | 用途 | 文档 |
|---|---|---|
| 绘图、触摸、按键 | 圆屏 UI、像素游戏、表盘 | [API 参考](docs/api.md) · [图形](specs/graphics-v1.md) |
| 精灵、贴图、帧缓冲 | 30 FPS 满屏动画 | [图形](specs/graphics-v1.md) |
| 声音、马达、麦克风 | 音效、震动反馈、吹气控制 | [马达与语音](docs/guides/media.md) · [麦克风](specs/audio-detectors.md) |
| 陀螺仪 | 倾斜控制、重力效果 | [API 参考](docs/api.md) |
| 存档 | 关卡、最高分、设置 | [API 参考](docs/api.md) |
| 外设手柄、边缘手势、文字输入 | 磁吸手柄游戏、自定义菜单、手机打字 | [输入](docs/guides/input.md) |
| Wi-Fi、HTTP、WebSocket、套接字 | 天气、AI 对话、MQTT | [联网](docs/guides/network.md) |
| 附近徽章直连 | 不用路由器的双人对战、社交 | [附近直连](docs/guides/network.md#附近徽章直连level-13) |
| 自带字体、多语言 | 任意字号中文、中日韩英界面 | [app.json 与字体](docs/app-json.md) |

能力按 API Level 逐步开放，应用用到哪个就需要对应的最低固件，见[兼容矩阵](specs/compat-matrix.md)。

## 发布到社区

真机验证后，准备海报、截图和说明，一条命令生成社区上传用的 ZIP：

```powershell
python tools/tinyrt.py release my-game --cc path/to/zig.exe
```

要求和字段见[发布到社区](docs/release.md)。

<a id="docs"></a>

## 文档

| 想做什么 | 看哪里 |
|---|---|
| 安装工具、预览、打包、Linux/macOS | [开发环境与命令](docs/getting-started.md) |
| 写 `app.json`、加图片音频、自带字体 | [app.json、资源与字体](docs/app-json.md) |
| 查每个接口的参数和返回值 | [API 参考](docs/api.md) |
| 手柄、边缘手势、文本输入 | [输入](docs/guides/input.md) |
| 联网、附近直连 | [联网与附近直连](docs/guides/network.md) |
| 马达、Opus 语音 | [马达与语音](docs/guides/media.md) |
| 发布 ZIP、海报、listing | [发布到社区](docs/release.md) |
| 蓝牙安装、查询空间和应用信息 | [安装、查询与诊断](docs/install.md) |
| 帧率与性能 | [性能](docs/performance.md) |
| 版本与兼容 | [兼容矩阵](specs/compat-matrix.md) · [版本管理](specs/version-management.md) |
| 维护 SDK：测试、契约同步 | [维护者](docs/maintainers.md) |

<a id="contributing"></a>

## 参与贡献

为了保持开源社区统一和良好的生态，请遵守开源协议。同时请尽量不要自行随意魔改 ABI、包格式和通信协议，否则别人就无法使用统一的 `.trpkg` 应用包。需要新能力请提出来，我们一起加进正式版本。

有需求或 Bug 反馈，请写清楚详细说明（现象、复现步骤、SDK 与固件版本、日志）再提 Issue 或 PR。

<a id="license"></a>

## 开源协议

TinyRT SDK 以 [GPL-3.0](LICENSE) 授权，并附带 [附加条款与 TinyRT 应用例外](ADDITIONAL-TERMS.md)。

- **用 SDK 开发的应用（`.trpkg`）不受 GPL 约束**，作者可以自选许可，闭源、商用都可以。从模板复制的代码也一样。
- 修改并分发 SDK 工具或 TinyRT 本身，必须以 GPL-3.0 开源，保留原作者署名，并标明改动。
- 修改版不得声称是官方版本或自研，不得用 TinyRT、Magie 的名称暗示官方。
- 提交 PR 即表示同意你的贡献以相同协议发布。

<p align="right"><a href="#top">回到顶部 ↑</a></p>
