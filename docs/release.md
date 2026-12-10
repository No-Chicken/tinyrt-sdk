# 发布到社区

## 一键生成网站交付 ZIP

安装 requirements.txt 并准备本地工具后，从 SDK 根目录打包已带海报的语音助手示例：

```powershell
python tools/tinyrt.py release examples/voice_assistant --cc path/to/zig.exe
```

设置 `TINYRT_CC` 后也可执行 `make release APP=examples/voice_assistant`。
Windows 没有 make 时直接使用 Python 命令。

命令离线完成资料检查、原生测试（如有）、编译、真实 WAMR 截图、打包、网站 v2 清单和 ZIP 自检。
本项目只交付 AOT。输出位于应用目录的 `release/<app_id>-v<version>-wasm-aot.zip` 及同名展开目录。
ZIP 包含应用包、设备封面、截图、README、CHANGELOG、LICENSES、清单、构建报告和作品海报。
release 默认为 wasm-aot，`--target` 选择 AOT 设备目标（默认 `esp32s31`，使用仓库内 `tools/toolchains/esp32s31/windows-x64/wamrc.exe`）。
`--output` 指定输出目录。`.wasm` 用于编译和桌面预览，AOT 包内保留源 Wasm 供复编译比对。S31 安装要求兼容的 AOT section。
失败保留此前完整交付件；诊断报告写入应用 `build/release-report.json`（安全可写时）。
每个 `new` 模板都带有发布文案和占位封面。为作品准备海报后即可运行发布流程。新建时排除 build、release、zig-cache 和 Python 缓存。

`pack` 输出供设备安装的 `.trpkg`；上传网站使用 `release` 输出的 ZIP，例如 `examples/puff/release/puff-v<version>-wasm-aot.zip`。ZIP 由工具统一生成清单、文件摘要和校验结果。

开发者维护 listing.json、三个 Markdown、设备封面和作品海报。在 `app.json` 旁放一张 `poster.png`，用于应用广场的作品卡片。SDK 要求单帧 PNG、16:10 横图、至少 640×400，建议 1600×1000，最大 512,000 字节。`release` 会校验图片，并把它放在 ZIP 根目录的最后一项。设备大厅使用原有的 `cover.png`。[Magie Play 发布指南](https://magie-play.com/#docs-release)

完整 listing 示例：

```json
{
  "summary": "圆屏像素游戏",
  "category": "game",
  "tags": ["像素"],
  "controls": ["点击起跳", "KEY1 长按退出"],
  "publisher_display": "开发者",
  "release_notes": "v2：新增通用图形绘制。",
  "full_bleed": true,
  "rights": {"status": "unverified", "note": "来源与许可见 LICENSES.md"},
  "device_verified": false,
  "screenshots": [{"at_ms": 32, "caption": "准备"}, {"at_ms": 3300, "caption": "运行"}]
}
```

截图也可用 `{"file":"screenshots/device.png","caption":"真机"}`，必须原本为 466×466 单帧 PNG。导入已保存的 WAMR 仿真截图时，在该条目写 `"capture":"wamr-preview"`；文件截图默认来源为真机。
at_ms 与 file 二选一，1–6 张。封面必须为 210×210 RGB/RGBA PNG、≤64 KiB。
三个 Markdown 必须 UTF-8 无 BOM、LF、各≤64 KiB。未知字段、重复键、超时和错误尺寸都报错。
应用版本唯一来源是 app.json.version；ZIP 名称、应用包和 release.json 使用同一个整数。listing 不允许 display_version。
上架更新要递增版本，设备本身不强制，反复本地构建不自动涨版本。

构建时间固定取 SDK 提交时间，可用 SOURCE_DATE_EPOCH 或 --built-at 覆盖；同样输入和工具环境产出相同字节。
无 Git 的源码分发须传 --sdk-revision 和固定时间。
规范见 [v2 发布规则](../specs/release-bundle-v2.md) 和 [listing Schema](../specs/listing.schema.json)。
本地自检不包含网站账号与发布审核，在线验收仍需上传联调。
