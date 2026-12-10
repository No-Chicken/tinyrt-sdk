# TinyRT SDK 开发约定

在设备应用大厅打开“添加”页后，运行 `python tools/tinyrt.py install <pkg>`。默认优先 USB，多台 USB 设备用 `--port COM11` 指定，也可用 `--transport ble --address <地址>` 选择蓝牙。

应用工程使用 `app.json` 声明版本、权限和资源。构建及发布命令见 [README](README.md)。设备以 Magie S31 为目标，交付包含 Wasm 与匹配 AOT 的包。

- 公开接口和签名以 `contracts/abi-v1.json` 与 `include/tinyrt.h` 为准，逐个接口的说明见 [API 参考](docs/api.md)。
- 按主题的用法和约束：[开发环境与命令](docs/getting-started.md)、[app.json、资源与字体](docs/app-json.md)、[输入](docs/guides/input.md)、[联网与附近直连](docs/guides/network.md)、[马达与语音](docs/guides/media.md)、[发布](docs/release.md)、[安装与诊断](docs/install.md)。README 只放面向人的介绍，技术说明写进这些文档。
- 应用版本由作者递增。最低固件由应用使用的 API Level 决定，见[兼容矩阵](specs/compat-matrix.md)。
- 打包和预览后在设备验证输入、退出和存档。板上运行核对 APP_INFO 的 selected_backend=2、fallback_reason=0。
- 发布前在 `app.json` 同目录准备 `poster.png`：16:10 单帧 PNG，至少 640×400，建议 1600×1000，最多 512,000 字节。SDK 将其放在 ZIP 根目录的最后一项。[发布规范](specs/release-bundle-v2.md)

清理约定：AI 方案在对话中确认，不在工作区留存计划、设计讨论或验收报告。临时验证程序用完删除；维护现有 tests 中仍有效的回归。正式说明同步更新原文档。
