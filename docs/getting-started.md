# 开发环境与命令

从安装工具到在电脑上预览、打包、真机调试。各接口说明见 [API 参考](api.md)。

## 安装到设备

在设备应用大厅打开“添加”页后，运行 `python tools/tinyrt.py install <pkg>`。默认优先 USB，多台 USB 设备用 `--port COM11` 指定，也可用 `--transport ble --address <地址>` 选择蓝牙。

开发固件支持 `python tools/tinyrt.py dev examples/pixel_quest --watch`。命令构建并打包应用，自动寻找 USB 开发板，安装后等待设备显示应用页面，再持续输出 `app:` 日志。修改源码、清单或素材会触发重新构建和安装，按 Ctrl+C 退出。使用 BLE 时，先在设备上打开“添加”页，再指定 `--transport ble --address <地址>`，以便在同一连接内安装和启动。

客户版固件在大厅打开“添加”页，运行 `python tools/tinyrt.py install <pkg> --transport ble`，在设备上确认后从大厅启动。

远程安装由设备确认；应用权限只用于协议与运行时校验。

在“添加”页运行 `python tools/tinyrt.py info` 可读取本次开机最近一次应用崩溃的包身份、回调阶段和原因。连接参数与 `install` 相同。设备保留一条记录，后续崩溃会覆盖它。运行时能定位出错指令时显示函数索引和 PC，缺失的字段显示“未知”。

Magie（S31）设备只运行 AOT 应用。`pack` 默认编译并附带 S31 AOT。桌面预览使用解释器，帧耗时不能用来估计设备性能。

## SDK 概况

独立开发、编译、预览和打包 TinyRT ABI 1 的 C/Wasm 应用。当前是开发预览：包格式、store 与 BLE schema 都为 1。普通 C/Wasm 构建不依赖 ESP-IDF；桌面预览使用真实 WAMR runner，AOT 使用固定目标与来源的编译器。权威契约与运行验证属于 TinyRT core。

游戏模板默认使用 `clock_interval(33)`，约 30 Hz。每次 `TINYRT_CLOCK_EVENT` 更新游戏逻辑，随后在 `tinyrt_render()` 提交一张完整帧；静止画面可以 `draw_skip()`。不要靠累计多次 CLOCK 才提交来控制帧率。物理固定步长应保留实际经过时间的余数补偿；需要更高帧率的应用可显式请求其他周期，实际显示频率受宿主和送屏能力限制。

SDK 对外版本以根目录 VERSION 为准，用 `python tools/tinyrt.py --version` 查询。
应用发布版本见各自 `app.json.version`；反复编译不自动升版本。

Wave 为 40×40 网格、400 粒子的二维水面效果，见 [Wave 示例](../examples/wave_sim/README.md)。

图形批次、GRID、驻留精灵与兼容要求见 [graphics-v1.md](../specs/graphics-v1.md)。

麦克风需要 MIC 权限（64）和 API Level 3。设备特征采集、玩家标定和桌面 WAV 回放命令见[麦克风标定与声音检测](../specs/audio-detectors.md)。

## 开发者：创建、预览、打包

Windows x64 的已打包 `wamrc.exe` 还需要 Microsoft Visual C++ v14 x64 运行库（14.51或以上）；可安装[微软最新运行库](https://learn.microsoft.com/zh-CN/cpp/windows/latest-supported-vc-redist)。已打包桌面 runner 使用静态CRT。

需要 Python 3.10+，以及可生成 wasm32 的 Clang 或 Zig 0.13.0。安装 `requirements.txt`（打包用 cryptography，PNG 和字库用 Pillow，字库还需要 fonttools）；用 `--cc` 或 `TINYRT_CC` 指定编译器。AI 与人都可以从 [AGENTS.md](../AGENTS.md) 开始，各导入函数的签名、权限、调用阶段、限额和错误处理见 [API 参考](api.md)。

```powershell
python -m pip install -r requirements.txt
python tools/tinyrt.py new my-game --title "My game" --template game
python tools/tinyrt.py build my-game --cc path/to/zig.exe
python tools/tinyrt.py run my-game --frames 0,330
python tools/tinyrt.py pack my-game
python tools/tinyrt.py validate my-game/build/my-game.trpkg
```

`templates/` 收录供开发者创建项目、复用或改造的功能起点。`examples/` 收录可直接运行、独立使用或游玩的完整应用。

`new` 创建尚不存在的目录；默认模板为 `minimal`，`game` 提供触摸、时钟、帧缓冲与缩放，`watchface` 演示本地时间和分钟事件（需要 ABI 1.3、固件 0.4.0 及以上），`wifi_input` 提供外部文本输入和 Wi-Fi 连接检查（需要 ABI 1.8）。`build` 编译清单中的 C 文件，产物为 `build/<app_id>.wasm`；`pack` 默认读取此文件并写入 `build/<app_id>.trpkg`。`--output` 自定义输出，`pack --wasm` 选择既有 Wasm。输出后缀、魔数和链接目标受检查，不能覆盖源文件、清单或资源；损坏产物需选择新路径。

`app.json` 可选 `"cover": "cover.png"`，输入为单帧 210×210 PNG，最多 64 KiB。`pack` 将其转换为 cover section，内含 210/150 两档 RGB565；整包增加 133232 字节，计入整包长度。透明区使用大厅底色 `#101418`。封面独立于 Guest resources，完整字节格式见 [包规格](https://github.com/No-Chicken/tinyrt/blob/main/specs/package.md)。 手机封面分块读取、设备确认 token 与空间预检字段见 [手机应用管理](https://github.com/No-Chicken/tinyrt/blob/main/specs/mobile-management.md)。

`run --events events.json` 按时间驱动真实 WAMR 解释器，输入示例见 [Wave 事件脚本](../examples/wave_sim/events.json)。`--frames` 是0..60000 ms的截图时间列表，最多120张；默认尊重Guest的`clock_interval`，按虚拟deadline执行CLOCK；截图与输入时点不会额外触发CLOCK或render。回调墙钟耗时不推进虚拟时钟。`--step-ms`仅在显式传入时强制按固定间隔注入CLOCK，覆盖Guest请求的周期，用于诊断。默认输出 `build/preview/` 下的466×466圆形PNG和`report.json`。报告含回调耗时与heap_bytes；桌面耗时不是设备FPS，字体与设备也不完全一致。runner 优先使用 `--runner` 或 `TINYRT_RUNNER` 指定的路径。默认使用 SDK 内置的本机 runner，按对应平台的 pin 校验 SHA-256 和大小。缺少本机 pin 或二进制时，按提示安装对应的 SDK 或指定自建 runner。输出只更新当前工具标记的PNG和report，未知已有文件、输入及链接目标会被拒绝；旧版未标记预览请用新的`--output`目录。RGB565缩放使用与Host一致的floor最近邻采样。源码用户可以按 [core构建说明](https://github.com/No-Chicken/tinyrt) 构建runner后显式传入。

`pack` 默认为 ESP32-S31 编译 AOT 并保留源 Wasm，使用仓库内编译器，不需要任何密钥或额外参数；`app_id` 只要合法就行，不要求命名空间。`--wasm-only` 跳过 AOT（S31 固件不运行这种包）。SDK 用 pin 校验编译器 SHA-256，目标 ABI 与 bounds/stack/loop-poll 检查均固定，不接受上传者提供的 AOT 或自报安全参数；`--wamrc` 也必须匹配固定摘要。文件说明见[编译器目录](../tools/toolchains/esp32s31/windows-x64/README.md)，目标细节见[设备目标](../specs/device-targets.md)。

设备不校验签名，只校验包结构、完整性、ABI、权限和 AOT 兼容性。SDK 仍在包头写入公开的兼容签名，开发者无感，只为让包能装到旧固件；不能证明作者身份。

**`validate`仅检查包信封。** 它验证规范字段、section布局、策略、长度和摘要；输出含`validation_level: envelope`、`wasm_validation: not_performed`、`aot_validation: not_performed`。设备必须再运行core结构/ABI/目标/兼容性与执行保护校验。AOT元数据是声明，不能单独证明机器码安全；`validate --rebuild-aot` 重新编译包内 Wasm 并要求 AOT 逐字节一致，发布平台必须用它。

## Linux 和 macOS 桌面工具链

在与 SDK 配套的 core 仓库中，检出 SDK `contracts/source.json` 指定的 core revision。从 core 根目录按锁文件获取 WAMR，再用 CMake、Ninja 和本机 C/C++ 编译器生成桌面 runner。`third_party/wamr` 已有对应版本的干净源码时，可跳过获取步骤。macOS 构建需要 Xcode Command Line Tools 的系统头文件。

```sh
python3 scripts/fetch_wamr.py
python3 tools/toolchain/build.py --runner-only --work build-tools --jobs 4
export TINYRT_RUNNER="$PWD/build-tools/runner-build/tinyrt-run"
```

回到 SDK 根目录。Wasm 构建需要支持 wasm32 的 Zig 或 Clang。打包 S31 AOT 时，SDK 校验随包的 Windows x64 wamrc 的 SHA-256，在 POSIX 上经 PATH 中的 `wine` 或 `wine64` 执行。Wine 环境需支持 x86-64 PE 和 Microsoft Visual C++ v14 x64 运行库。S31 的目标选项、编译器哈希和 `compat_id` 与 Windows 发布包相同。当前 SDK 提供的发行二进制校验值覆盖 Windows x64。

```sh
python3 tools/tinyrt.py new demo --template game
python3 tools/tinyrt.py build demo --cc "$(command -v zig)"
python3 tools/tinyrt.py run demo
python3 tools/tinyrt.py pack demo
python3 tools/tinyrt.py validate demo/build/demo.trpkg --rebuild-aot
python3 tools/tinyrt.py release demo --cc "$(command -v zig)"
```

`--wasm-only` 可在没有 Wine 时生成解释器诊断包。S31 设备发布需要包含 AOT 的包。
