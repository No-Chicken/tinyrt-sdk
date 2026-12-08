# TinyRT SDK

在设备应用大厅打开“添加”页后，运行 `python tools/tinyrt.py install <pkg>`。默认优先 USB，多台 USB 设备用 `--port COM11` 指定，也可用 `--transport ble --address <地址>` 选择蓝牙。

开发固件支持 `python tools/tinyrt.py dev examples/pixel_quest --watch`。命令构建并打包应用，自动寻找 USB 开发板，安装后等待设备显示应用页面，再持续输出 `app:` 日志。修改源码、清单或素材会触发重新构建和安装，按 Ctrl+C 退出。使用 BLE 时，先在设备上打开“添加”页，再指定 `--transport ble --address <地址>`，以便在同一连接内安装和启动。

客户版固件在大厅打开“添加”页，运行 `python tools/tinyrt.py install <pkg> --transport ble`，在设备上确认后从大厅启动。

远程安装由设备确认；应用权限只用于协议与运行时校验。

在“添加”页运行 `python tools/tinyrt.py info` 可读取本次开机最近一次应用崩溃的包身份、回调阶段和原因。连接参数与 `install` 相同。设备保留一条记录，后续崩溃会覆盖它。运行时能定位出错指令时显示函数索引和 PC，缺失的字段显示“未知”。

Magie（S31）设备只运行 AOT 应用。`pack` 默认编译并附带 S31 AOT。桌面预览使用解释器，帧耗时不能用来估计设备性能。

独立开发、编译、预览和打包 TinyRT ABI 1 的 C/Wasm 应用。当前是开发预览：包格式、store 与 BLE schema 都为 1。普通 C/Wasm 构建不依赖 ESP-IDF；桌面预览使用真实 WAMR runner，AOT 使用固定目标与来源的编译器。权威契约与运行验证属于 TinyRT core。

游戏模板默认使用 `clock_interval(33)`，约 30 Hz。每次 `TINYRT_CLOCK_EVENT` 更新游戏逻辑，随后在 `tinyrt_render()` 提交一张完整帧；静止画面可以 `draw_skip()`。不要靠累计多次 CLOCK 才提交来控制帧率。物理固定步长应保留实际经过时间的余数补偿；需要更高帧率的应用可显式请求其他周期，实际显示频率受宿主和送屏能力限制。

SDK 对外版本以根目录 VERSION 为准，用 `python tools/tinyrt.py --version` 查询。
应用发布版本见各自 `app.json.version`；反复编译不自动升版本。

Wave 为 40×40 网格、400 粒子的二维水面效果，见 [Wave 示例](examples/wave_sim/README.md)。

图形批次、GRID、驻留精灵与兼容要求见 [graphics-v1.md](specs/graphics-v1.md)。

麦克风需要 MIC 权限（64）和 API Level 3。设备特征采集、玩家标定和桌面 WAV 回放命令见[麦克风标定与声音检测](specs/audio-detectors.md)。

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
规范见 [v2 发布规则](specs/release-bundle-v2.md) 和 [listing Schema](specs/listing.schema.json)。
本地自检不包含网站账号与发布审核，在线验收仍需上传联调。

## 开发者：创建、预览、打包

Windows x64 的已打包 `wamrc.exe` 还需要 Microsoft Visual C++ v14 x64 运行库（14.51或以上）；可安装[微软最新运行库](https://learn.microsoft.com/zh-CN/cpp/windows/latest-supported-vc-redist)。已打包桌面 runner 使用静态CRT。

需要 Python 3.10+，以及可生成 wasm32 的 Clang 或 Zig 0.13.0。安装 `requirements.txt`（打包用 cryptography，PNG 和字库用 Pillow，字库还需要 fonttools）；用 `--cc` 或 `TINYRT_CC` 指定编译器。AI 与人都可以从 [AGENTS.md](AGENTS.md) 开始，各导入函数的签名、权限、调用阶段、限额和错误处理见 [API 参考](docs/api.md)。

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

`run --events events.json` 按时间驱动真实 WAMR 解释器，输入示例见 [Wave 事件脚本](examples/wave_sim/events.json)。`--frames` 是0..60000 ms的截图时间列表，最多120张；默认尊重Guest的`clock_interval`，按虚拟deadline执行CLOCK；截图与输入时点不会额外触发CLOCK或render。回调墙钟耗时不推进虚拟时钟。`--step-ms`仅在显式传入时强制按固定间隔注入CLOCK，覆盖Guest请求的周期，用于诊断。默认输出 `build/preview/` 下的466×466圆形PNG和`report.json`。报告含回调耗时与heap_bytes；桌面耗时不是设备FPS，字体与设备也不完全一致。runner 优先使用 `--runner` 或 `TINYRT_RUNNER` 指定的路径。默认使用 SDK 内置的本机 runner，按对应平台的 pin 校验 SHA-256 和大小。缺少本机 pin 或二进制时，按提示安装对应的 SDK 或指定自建 runner。输出只更新当前工具标记的PNG和report，未知已有文件、输入及链接目标会被拒绝；旧版未标记预览请用新的`--output`目录。RGB565缩放使用与Host一致的floor最近邻采样。源码用户可以按 [core构建说明](https://github.com/No-Chicken/tinyrt) 构建runner后显式传入。

`pack` 默认为 ESP32-S31 编译 AOT 并保留源 Wasm，使用仓库内编译器，不需要任何密钥或额外参数；`app_id` 只要合法就行，不要求命名空间。`--wasm-only` 跳过 AOT（S31 固件不运行这种包）。SDK 用 pin 校验编译器 SHA-256，目标 ABI 与 bounds/stack/loop-poll 检查均固定，不接受上传者提供的 AOT 或自报安全参数；`--wamrc` 也必须匹配固定摘要。文件说明见[编译器目录](tools/toolchains/esp32s31/windows-x64/README.md)，目标细节见[设备目标](specs/device-targets.md)。

设备不校验签名，只校验包结构、完整性、ABI、权限和 AOT 兼容性。SDK 仍在包头写入公开的兼容签名，开发者无感，只为让包能装到旧固件；不能证明作者身份。

**`validate`仅检查包信封。** 它验证规范字段、section布局、策略、长度和摘要；输出含`validation_level: envelope`、`wasm_validation: not_performed`、`aot_validation: not_performed`。设备必须再运行core结构/ABI/目标/兼容性与执行保护校验。AOT元数据是声明，不能单独证明机器码安全；`validate --rebuild-aot` 重新编译包内 Wasm 并要求 AOT 逐字节一致，发布平台必须用它。

## 用户：安装别人分享的包

打开设备应用大厅的限时BLE安装入口。固件准备方式由产品提供；本工具只安装应用包。电脑准备依赖后扫描、配对、安装：

```powershell
python -m pip install bleak
# Windows显式配对还需：
python -m pip install winrt-Windows.Devices.Bluetooth winrt-Windows.Devices.Enumeration
python tools/ble_install.py --scan
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF --pair install my-game/build/my-game.trpkg
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF info --app-id my-game
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF launch my-game/build/my-game.trpkg
```

按设备显示PIN配对；自动化终端用`--pin`提供六位PIN。完整包身份的最终QUERY确认安装结果。`ble_install.py info` 的 `selected_backend=2`、`fallback_reason=0` 表示应用使用已验证的 S31 AOT。手机安装入口尚未完成时使用电脑流程。分享包时说明固件目标。

## 马达反馈

应用清单在原权限基础上加 `32`（HAPTIC），例如 DRAW + INPUT + CLOCK + HAPTIC 为 `43`。
在 `tinyrt_init` 或 `tinyrt_event` 中调用 `haptic_pulse(50, 100)`，以 50% 强度震动 100 ms；
`haptic_stop()` 提前停止。调用非阻塞，新脉冲替换旧脉冲；强度范围 1..100%，时长 1..2000 ms。
返回 0 表示成功，1 表示设备无马达或不可用；非法参数、缺权限或在 render/stop 调用会失败。
宿主在应用退出、异常或切换时停止马达。S31 支持，桌面预览返回不支持。
需要支持这些 import 的宿主与桌面 runner；旧宿主拒绝新 import。

## 外设手柄

吧唧经 pogo 外设口接手柄时，输入以 `TINYRT_EV_GAMEPAD`（kind 8）送给前台应用，需要 INPUT 权限。
在 `tinyrt_init` 里把 `TINYRT_IN_GAMEPAD`（0x100）或进订阅掩码，可与触摸、KEY1、MOTION 同时订阅：

```c
input_events(TINYRT_INPUT_LIFECYCLE_MASK|TINYRT_IN_MOTION|TINYRT_IN_GAMEPAD);
```

每个事件都是完整状态：`x` 为按键位图（`TINYRT_PAD_A`…`TINYRT_PAD_RIGHT`、`TINYRT_PAD_FN(1..8)`，bit16..23 恒为 0），
`y` 为四个 int8 摇杆（`TINYRT_PAD_LX/LY/RX/RY(y)`，+X 右、+Y 下），`arg` 为扳机与标志
（`TINYRT_PAD_LT_VALUE/RT_VALUE(arg)`、`TINYRT_PAD_CONNECTED(arg)`）。按键变化保序送达，一次轻点的按下和松开
即使落在同一帧也都会收到；摇杆变化会合并。外设的 HOME 键由宿主保留，用于返回大厅；切换应用时仍按住的键要松开后才会出现。
订阅时外设已连接，宿主会立即补发一次当前状态；拔掉外设时收到 `CONNECTED=0` 且全部松开，应用自行决定是否暂停。

**兼容性**：不支持手柄事件的旧固件会拒绝 0x100 并终止应用，重新订阅也无法降级。订阅手柄的应用要求新固件，
请在 CHANGELOG 与 listing 中注明。桌面预览的事件脚本格式见 [specs/gamepad.md](specs/gamepad.md)。

### 接管边缘触摸（Level 12）

在 `app.json` 中声明 `"min_api_level": 12`。在 `tinyrt_init` 里用 `input_events` 订阅 `TINYRT_INPUT_LIFECYCLE_MASK | TINYRT_INPUT_EDGE_MASK`，需要用户键时一并加上 `TINYRT_INPUT_USER_KEY_MASK`。S31 会将从两侧边缘起手的按下、移动、松开或取消事件按原坐标交给应用。应用可据此打开自己的菜单。未订阅时，边缘内滑沿用系统返回手势。

在菜单的「返回大厅」按钮事件里调用 `app_exit()`。宿主会在回调结束后正常停止本次会话，执行应用提供的 `tinyrt_stop` 清理函数。长按实体用户键也能退出。使用这些接口的应用需要固件 0.4.25 或更新版本。

### 附近徽章直连（Level 13）

两台徽章不经路由器、也不经服务器直接收发数据，适合双人对战、同屏协作这类对延迟敏感的玩法。在 `app.json` 中声明 PEER（8192）权限和 `"min_api_level": 13`，需要固件 0.4.27 或更新版本；在该固件发布之前，网站会把 Level 13 应用标为“等待固件”。底层是 ESP-NOW。

```c
/* init 或 event：0 为默认 1 号信道，也可选 1、6、11 */
if (peer_open(0, 0) != 0) {
    single_player = 1;   /* −2：网站模拟器、旧固件或射频不可用，退回单机 */
}
peer_send(TINYRT_PEER_BROADCAST, buf, n); /* 广播给附近运行同一应用的徽章，≤ 1400 字节 */

uint32_t from; int32_t rssi; uint8_t pkt[TINYRT_PEER_MAX_BYTES];
int32_t len;
while ((len = peer_recv(&from, &rssi, pkt, sizeof pkt)) >= 0) {
    /* from 是本次会话的对端编号（1、2…），可用于单播：peer_send(from, ...) */
}
```

- **`peer_open` 返回 −2 时退回单机玩法。** 网站模拟器暂不模拟直连，对它不认识的新接口一律返回“不可用”；射频被占用或启动失败时也是 −2。按这个约定写，同一个包在网站模拟器、桌面预览和新旧固件上都能跑。后续 `peer_send`、`peer_recv` 返回 −2 表示射频启动失败，也应同样处理。
- 只有 `app_id` 相同的应用能互相收到。宿主在每个包前加入 `app_id` 哈希和协议版本，不同应用互不可见。
- 应用拿到的是会话内的对端编号，不是 MAC 地址。没有配置 Wi-Fi 时，宿主在本次会话使用随机的本地管理 MAC。同一台徽章重新打开应用会得到新编号，请在包里放自己的玩家标识或握手。
- `peer_open` 立即返回，射频在后台启动，通常不到半秒。启动期间 `peer_send` 返回 1；启动失败时 `peer_send`、`peer_recv` 返回 −2。
- `peer_send` 返回 0 表示已入队，1 表示忙（启动中、超过每秒 200 包或突发 20 包、发送队列满），可以下一帧再发。空中丢包不会报告，需要可靠送达时自己做确认和重传。`peer_recv` 一次读一包：−3 暂无数据，−4 缓冲区小（包保留）。
- 会话内最多记住 8 个对端；更多时，最久没出现且未配对的对端编号失效，向它单播返回 −2。
- `peer_pair(peer, code)` 用双方屏幕上显示的同一配对码（0–999999）派生链路密钥，此后发给该对端的单播会加密，最多 6 个对端。两边都要用同一配对码；码不一致时单播会被丢弃。广播始终不加密。配对码只防路人旁听，不能代替账号级别的安全。
- 本次运行已用 `wifi_configure` 配置网络时，直连跟随所连 AP 的信道，两台徽章必须连同一个 AP；直连打开期间 `wifi_configure` 返回 −2。没有配网的应用不需要 WIFI_CONFIG 或 NETWORK 权限。
- 和手机 Magie 输入（BLE 手柄）同时使用时射频分时共享，延迟和丢包会变大，请按实测留余量。
- 应用退出、崩溃或调用 `peer_close` 时宿主关闭直连并释放射频。

桌面预览用本机 UDP 组播（239.255.77.13:47813，仅回环网卡）模拟直连：在同一台电脑上开两个 `tinyrt-run.exe` 运行同一个 Wasm 即可互发包。`--peer-app` 指定模拟的应用 ID（默认取 Wasm 文件名），`--peer-port` 换端口隔离多组测试，`--peer-off 1` 模拟射频不可用。速率限制按虚拟时间计算，丢包和时序取决于本机。

## app.json

```json
{
  "app_id": "demo.example",
  "title": "Example",
  "version": 1,
  "abi_version": 1,
  "permissions": 15,
  "memory_pages": 2,
  "budget": 100000,
  "sources": ["main.c"]
}
```

| 字段 | 约束 |
|---|---|
| `app_id` | 1..31 字节 ASCII `[a-z0-9._-]` |
| `title` | 1..63 字节严格 UTF-8，不含 NUL，英文与默认应用显示名 |
| `titles` | 可选。应用大厅的 `zh`、`ja`、`ko` 显示名，使用后最低 Level 为 5。 |
| `version` | 1..4294967295 的整数；同 ID 的不同包会直接替换旧包并保留存档，设备不要求递增，上架要递增 |
| `abi_version` | 当前只能为 1 |
| `permissions` | 位掩码。DRAW=1、INPUT=2、STORAGE=4、CLOCK=8、AUDIO=16、HAPTIC=32、MIC=64、SENSOR=128、SYSTEM=256、ACCESSORY=512、NETWORK=1024、WIFI_CONFIG=2048、REMOTE_INPUT=4096、PEER=8192（Level 13）。 |
| `min_api_level` | 可选。SDK 取此值和导入、权限、字库及翻译要求的最高 Level，基线为 1。 |
| `graphics` | 可选。immediate、raster 或 framebuffer，默认 immediate。 |
| `memory_pages` | Level 1–3 为 1..16，Level 4–5 为 1..20。每页为 64 KiB。 |
| `budget` | 解释器每回调的指令预算。Level 1–3 为 1..100000，Level 4–5 为 1..125000。S31 AOT 使用时间守卫。 |
| `sources` | 1..64 个不重复的本地 `.c` 相对路径 |
| `assets` | 可选：资源文件的相对路径、按顺序转换的 PNG/WAV 列表，或 null |
| `font` | 可选。用应用目录内的 TTF/OTF 生成自带字库，可声明任意字号和多套字体，使用后最低 Level 为 11。 |
| `defines` | 可选：最多 32 个 C 标识符到整数的映射，值为 -2147483648..4294967295 |

当前只支持section包格式1；应用`version`整数与平台版本独立。

拒绝未知字段、重复 JSON 键、用 bool/小数代替整数、越界值和逃出应用目录的路径。编译器按代码和 16 KiB 栈选择初始内存，最大内存受清单限制。完整包没有单独的单包上限，资源计入总长；`pack` 只做 16 MiB 格式检查，安装时以目标宿主 HELLO 公布的包库数据区为准（S31 V2 为 3960 KiB）。更新同一应用需要再有一段同样大小的连续空闲区，超过数据区一半的包需先卸载再安装。使用 Level 4 扩展配额时须声明 `"min_api_level": 4` 或更高。宿主另行检查运行时总内存。

### 外部文本输入（Level 8）

应用在清单中声明 REMOTE_INPUT（4096），用 `text_prompt` 发布最多四个字段。pogo 外设可直接输入。需要 BLE 时调用 `link_open(TINYRT_LINK_BLE)`，它需要已绑定设备，窗口忙或未绑定时返回 −2。未声明该权限的 Level 8 应用调用 `link_open` 返回 −1。

`TINYRT_EV_TEXT`（14）在 x、y、arg 中给出字段号、UTF-8 字节数与来源（0 pogo，1 BLE）。在该回调中调用 `text_read`，缓冲过短可在回调结束前重试。`TINYRT_EV_LINK`（15）的 x 表示关闭、广播、已认证或会话活动（0～3）。两种事件由权限控制。

运行 `python tools/tinyrt.py new my-network --template wifi_input --title "Wi-Fi 输入"` 创建配网项目，清单中的应用 ID 默认取自新目录名。模板包含接受外部输入、设置会话网络和读取 HTTPS 响应的完整流程。详见 [Wi-Fi 输入模板](templates/wifi_input/README.md)。

### 焦点式文本输入（Level 9）

Level 9 用“焦点”取代 Level 8 的字段表单：应用自己画输入框，用户点中某个框时调用 `text_focus`，已绑定的手机或电脑上唯一的输入框立即切到这个框，两端实时双向同步。仍使用 REMOTE_INPUT（4096）权限，不需要调用 `link_open`/`link_close`，宿主随焦点自动开关 BLE 输入窗口。

- `text_focus(flags, max, hint, hint_len, text, text_len, caret)`：声明或切换焦点。flags 可取 `TINYRT_TEXT_SECRET`（宿主只向编辑端提供已有内容的长度）、`TINYRT_TEXT_MULTILINE`（允许换行），以及一个键盘类型 `TINYRT_TEXT_KIND_TEXT/NUMBER/URL/ASCII`。max 为 1..256 字节，hint 是编辑端的标签（≤ 32 字节），text 是框里已有的内容，caret 为 −1 表示末尾。返回 0 表示有可用的编辑通道，−2 表示暂无可用通道（本地焦点仍有效），−1 表示参数无效。
- `TINYRT_EV_EDIT`（16）：编辑端每次改动都会触发，最多每秒 20 次，最后的值和完成动作一定送达。x 为光标字节位置，y 为当前值字节数；arg 低 4 位为来源（0 pogo，1 BLE，2 USB 数据线），另有 `TINYRT_EDIT_COMMIT`（点了完成）、`TINYRT_EDIT_CANCEL`、`TINYRT_EDIT_FOCUS_LOST`（编辑端断开）。
- `text_value(buf, cap)`：随时读取当前完整值，可多次读取。
- `text_set(text, len, caret)`：屏幕键盘或清空按钮改了内容时推送给编辑端。
- `text_blur()`：退出输入态；应用退出时宿主自动执行。

```c
/* 点中 API Key 输入框 */
text_focus(TINYRT_TEXT_SECRET | TINYRT_TEXT_KIND_ASCII, 128, "API Key", 7, key, key_len, -1);
/* 事件里 */
if (kind == TINYRT_EV_EDIT) {
    key_len = text_value(key, sizeof key);           /* 重画输入框 */
    if (arg & TINYRT_EDIT_COMMIT) { text_blur(); save_key(); }
}
```

可用普通 USB 数据线从电脑填写焦点输入框，开发固件和正式固件都支持，无需蓝牙配对。数据线与 pogo、BLE 使用同一套编辑端协议（固件仓库 `esp32/components/acc_proto/PROTOCOL.md` 的「USB 数据线」）。在设备上打开应用后，从固件仓库根目录运行：

```powershell
python esp32/tools/dev/usb_input.py --port COM9 --text-only
```

将 `COM9` 换成实际串口。点选输入框后输入内容并按回车提交，Level 8 的编号字段用 `编号=内容` 提交。

蓝牙联调在固件仓库根目录运行 `python esp32/tools/dev/ble_input.py --focus`。手机编辑端协议见固件仓库 `esp32/components/acc_proto/PROTOCOL.md` 的「焦点式文本」。桌面预览可用 `edit <flags> <caret> <十六进制值>` 命令模拟编辑端（flags：1 COMMIT、2 CANCEL、4 FOCUS_LOST），runner 会打印应用调用 `text_focus`/`text_set`/`text_blur` 时传入的参数。

### 本次运行的 Wi-Fi 凭据（Level 7）

应用在自己的页面获取 SSID 和密码，再调用 `wifi_configure(ssid, ssid_len, password, password_len)`。配置和查询状态需要 WIFI_CONFIG（2048），发起 HTTPS 请求还需要 NETWORK（1024）。同时使用这两组接口时，将 `app.json` 的 `permissions` 加上两位（合计 3072），可在 init 或 event 提供凭据。SSID 占 1 至 32 字节。开放网络传零长度密码，加密网络传 8 至 63 字节密码或 64 个 ASCII 十六进制字符。两个字段都按字节计长，且不能包含 NUL。

配置返回 0 表示本次运行的凭据已生效，−1 表示参数无效，−2 表示宿主忙或服务不可用。`wifi_status()` 返回 0 表示本次运行尚无凭据，1 表示已有凭据、当前离线，2 表示已联网，−2 表示服务不可用。`wifi_configure(0, 0, 0, 0)` 清除本次运行的凭据。退出或重新启动应用后，宿主也会清除它们。

如果应用提供“记住网络”，需要另外声明 STORAGE（4），并自行把 SSID 和密码写入该 `app_id` 的存档。使用 `blob_write` 时，将凭据与其他存档字段一同编码。下次启动后，用 `blob_read` 读出并校验，再调用 `wifi_configure`。应用的“忘记网络”应同时移除存档中的凭据并清除本次运行的凭据。每个应用只能恢复自己保存的网络。

下面是游戏已有一个 blob 时的写法。示例存档含已解锁关卡和可选网络字段。游戏更新关卡时也应读出整条记录，修改关卡后整体写回。已有其他存档布局的应用需要先迁移自己的版本。

```c
#include "tinyrt.h"

typedef struct {
    uint8_t ssid_len, password_len;
    char ssid[32], password[64];
} network_t;

typedef struct {
    uint8_t version, unlocked_stage;
    network_t network;
} game_save_t;

static int load_game(game_save_t *save) {
    int32_t n = blob_read(save, sizeof(*save));
    if (n == 0) {
        *save = (game_save_t){ .version = 1, .unlocked_stage = 1 };
        return 0;
    }
    return n == (int32_t)sizeof(*save) && save->version == 1 ? 0 : -1;
}

// 在 tinyrt_init 中调用。返回负值时由应用处理存档错误或重新询问网络。
static int restore_wifi(void) {
    game_save_t save;
    if (load_game(&save) < 0) return -1;
    network_t *net = &save.network;
    if (net->ssid_len > sizeof(net->ssid) ||
        net->password_len > sizeof(net->password)) return -1;
    if (net->ssid_len == 0) return net->password_len == 0 ? 0 : -1;
    return wifi_configure(net->ssid, net->ssid_len, net->password, net->password_len);
}

// 表单先将 network_t 初始化为 {0}，再填入实际字节和长度。
// 输入网络时传 &net 和“记住”选项。点“忘记网络”时传 (0, 0)。
static int set_wifi(const network_t *net, int remember) {
    if (net && (net->ssid_len == 0 || net->ssid_len > sizeof(net->ssid) ||
                net->password_len > sizeof(net->password))) return -1;
    int rc = net ? wifi_configure(net->ssid, net->ssid_len, net->password, net->password_len)
                 : wifi_configure(0, 0, 0, 0);
    if (rc < 0) return rc;

    game_save_t save;
    if (load_game(&save) < 0) return -1;
    if (net && remember) save.network = *net;
    else {
        if (save.network.ssid_len == 0 && save.network.password_len == 0) return 0;
        save.network = (network_t){0};
    }
    return blob_write(&save, sizeof(save)) == (int32_t)sizeof(save) ? 0 : -1;
}
```

此例需要 NETWORK、WIFI_CONFIG、STORAGE 三项权限（合计 3076，另加游戏所需的绘图等权限）。未勾选“记住”时，新凭据仅在本次运行使用，存档中的旧网络字段会清空。`blob_write` 返回暂存的字节数。存档读写失败时，`set_wifi` 会报告错误，此时本次运行的配置可能已经生效。`blob_write(0, 0)` 会清空整个应用 blob，包括关卡记录。只需临时联网的应用可省去 STORAGE 和上面的存档逻辑，直接调用 `wifi_configure`。

### Opus 语音（Level 10）

固件 0.4.19 支持每个应用同时打开一个 Opus 编码器和一个解码器。声明 AUDIO（16）或 MIC（64）即可调用六个 Opus 接口。导入其中任何一个时，打包器会将最低 API Level 写为 10，并在提高声明值时提示。只用较早接口的包仍按实际导入、权限和清单要求确定最低版本。

- `opus_enc_open(frame_ms, bitrate, complexity)` 配置 16 kHz 单声道编码。帧长可选 20、40、60 ms，码率填 0 表示自动，复杂度范围为 0..10。`opus_encode` 每次输入一帧 S16LE PCM，分别为 640、1280、1920 字节，返回包的字节数。
- `opus_dec_open()` 配置 16 kHz 单声道输出。将一个完整的 Opus 包传给 `opus_decode`，返回解出的 PCM 字节数。24 kHz 语音包也可以直接解码。包长为 0 时执行丢包补偿。输入和输出使用互不重叠的缓冲。
- 打开返回 0 表示成功、1 已打开、−1 参数错误、−2 不可用。编解码返回 −4 表示输出缓冲不足。使用完毕后调用 `opus_enc_close()` 或 `opus_dec_close()`。桌面 runner 的编解码器打开会返回 −2。

Level 10 的 `audio_write` 单次可传 32000 字节，播放队列最长 1 秒，麦克风 FIFO 最长 2 秒。绘制文本上限为 255 个 UTF-8 字节。需要使用这些配额或新增调用阶段、且没有导入 Level 10 接口的应用，应在 `app.json` 声明 `"min_api_level": 10`。

### 网络（Level 9）

需要 POST、流式响应、WebSocket 或原始套接字的应用，在 `app.json` 中把 `min_api_level` 设为 9，权限仍用 NETWORK（1024）。联网前像 Level 7 一样先用 `wifi_configure` 提供本次运行的凭据。固件 0.4.18 起，应用运行期间 Wi-Fi 保持连接，退出后关闭。

**通用约定**
- 打开类调用返回句柄 1..N。0 表示句柄已用完，−1 表示参数无效，−2 表示本次运行没有凭据或服务不可用。句柄只在本次运行有效，退出应用时宿主会全部关闭。
- 读取类调用从不等待网络。在事件里轮询，通常每 20 ms 一个时钟事件（`clock_interval(20)`）。没有数据时返回 `TINYRT_NET_PENDING`（−3），缓冲区不够时返回 `TINYRT_NET_SHORT_BUFFER`（−4）。
- 请求头写成若干 `"Name: value\r\n"` 行，最多 2048 字节。URL 最多 2048 字节，可用明文 `http://`、`ws://`，也可用 `https://`、`wss://`（校验服务器证书）。
- `net_timeout(total_ms, idle_ms)` 设置之后新打开连接的超时。total 为整个请求的时限，0 表示不限；idle 为单次等待数据的上限。默认分别为 120 s 和 30 s。大模型流式输出建议设为 `net_timeout(0, 60000)`。

**HTTP(S)**：每次运行最多 2 个请求同时进行
- `http_request(method, url, url_len, headers, headers_len, body, body_len)`：method 可用 `TINYRT_HTTP_GET/POST/PUT/DELETE/PATCH/HEAD`。body 至多 64 KiB。宿主最多跟随 5 次跳转。
- 跳转支持相对地址。HTTPS 只跳往 HTTPS。协议、主机或端口变化后，应用请求头中只转发 `Accept` 和 `Content-Type`。流式上传遇到需要重发正文的跳转时，`http_status` 返回该 3xx 状态码，应用可读取 `Location` 再决定是否重新上传。
- `http_status(h)`：收到响应头后返回状态码，之前返回 −3，失败返回 −1。
- `http_header(h, "Content-Type", 12, buf, cap)`：读取最终响应头，名称不区分大小写；没有此头时返回 −2。
- `http_read(h, buf, cap)`：流式读取正文，每次返回本次拿到的字节数（缓冲区至多 64 KiB），正文结束时返回 0，失败返回 −1。正文总量不限。宿主缓冲约 32 KiB，读满后暂停接收，所以应用要持续读取。
- 流式上传：method 或上 `TINYRT_HTTP_STREAM_BODY`，`body_len` 填总长度（填 0 表示分块传输）。之后反复调用 `http_write(h, data, len)`，返回实际接受的字节数，0 表示缓冲满了、稍后重试；最后调用 `http_write(h, 0, 0)` 结束正文。适合上传录音、大文件或边录边传。
- `http_close(h)`：读完或中途放弃时都要调用，释放句柄。

```c
/* 流式调用大模型（SSE），边收边显示 */
static const char hdr[] = "Authorization: Bearer <key>\r\nContent-Type: application/json\r\n";
net_timeout(0, 60000);
int32_t h = http_request(TINYRT_HTTP_POST, url, url_len, hdr, sizeof hdr - 1, json, json_len);
/* 时钟事件里： */
int32_t n = http_read(h, buf, sizeof buf);   /* >0 追加并解析 "data: ..." 行；-3 稍后；0 结束 */
if (n == 0 || n == -1) http_close(h);
```

**WebSocket**：每次运行最多 2 条连接
- `ws_open(url, url_len, headers, headers_len)`：打开连接，`ws_state(h)` 依次返回 `TINYRT_NET_CONNECTING`、`TINYRT_NET_OPEN`、`TINYRT_NET_CLOSED`。
- `ws_send(h, TINYRT_WS_TEXT 或 TINYRT_WS_BINARY, data, len)`：发送整条消息（≤ 64 KiB）。返回 0 表示已入队，1 表示尚未连接或队列已满。
- `ws_recv(h, buf, cap, &type)`：取一条完整消息。接收队列最多 128 条或 256 KiB，超出时丢弃最早的消息。
- 断开后先 `ws_close(h)`，再重新 `ws_open`。

**套接字**：每次运行最多 2 个
- `sock_open(TINYRT_SOCK_TCP / TINYRT_SOCK_TLS / TINYRT_SOCK_UDP, host, host_len, port)`：host 可以是域名或 IP。可用于 MQTT、自定义协议、UDP 语音等。
- TCP/TLS：`sock_send` 返回接受的字节数，0 表示缓冲满；`sock_recv` 读取字节流，连接关闭且数据读完后返回 −1。
- UDP：`sock_send` 发送整个数据报（≤ 1472 字节）；`sock_recv` 每次取一个数据报，缓冲区不够时返回 −4 并保留该数据报。
- `sock_close(h)` 释放句柄。

**本机信息**：Level 9 应用可传入 76 字节的 `tinyrt_sys_info_v9_t`，`wifi_mac` 为本机 Wi-Fi STA MAC，可作为设备标识。

**桌面预览**：`http_request` 一个虚拟毫秒后返回状态 200，正文为 `--https-response` 指定的文件，按 1 KiB 分段读出；上传的数据会被丢弃，响应头只提供 `Content-Type`。WebSocket 和套接字都模拟回显服务器，发送的内容会原样收回。

### HTTPS GET（Level 6）

天气、行情等应用在 `permissions` 加入 NETWORK（1024）。在 init 或 event 中调用 `https_get(url, length)`，传入最多 512 字节的 ASCII HTTPS URL。宿主验证服务器证书，接受 2xx 响应。请求不跟随重定向，每个应用最多保留一个请求和 8192 字节的响应体。URL 不可包含用户信息或片段，接口不提供请求头、凭据或 TLS 选项。

在后续 event（如 CLOCK）中调用 `https_read(dst, capacity)`。返回非负数时得到完整响应的字节数，空响应为 0，宿主不追加 NUL。`TINYRT_HTTPS_PENDING` 表示请求进行中，等下一次事件再读。`TINYRT_HTTPS_SHORT_BUFFER` 可用更大缓冲区重试。返回 −1 时请求已结束，可重新请求。离开页面时可调用 `https_cancel()`，退出应用时运行时会释放请求。自固件 0.4.18 起，同时声明 MIC 与 NETWORK 的应用也可读取原始 PCM。

桌面预览从无凭据状态启动。`run <应用目录> --https-response weather.json` 设置本地响应体。Guest 在本次运行调用 `wifi_configure` 后才能发起模拟请求，读取响应需等待虚拟时钟推进。省略响应文件可验证离线分支。固件 0.4.13 与配套预览器运行仅声明 NETWORK 的旧 Level 6 包时，`https_get` 会因本次运行缺少凭据返回 −2。要恢复联网，更新应用并重新打包为 Level 7，声明 WIFI_CONFIG 和 NETWORK，在请求前提供凭据。

### 中文与多语言（Level 5）

应用大厅名称可用 `"titles": {"zh": "水流模拟器"}` 提供翻译。当前系统语言无对应译文时显示 `title`。每个译文最多 63 个 UTF-8 字节，至少一项非空。该字段不改变应用 ID。

### 自带字体（Level 11）

应用需要的字形全部随包分发，存放在应用分区，不占固件空间。加字号、加字体或改文案只需重新打包，不需要更新固件或 SDK。

```json
"font": {
  "source": "fonts/NotoSansSC-Medium.ttf",
  "license": "fonts/OFL.txt",
  "sizes": [24],
  "faces": [
    {"px": 48, "chars": "0123456789:"},
    {"px": 16, "family": 1, "source": "fonts/pixel.ttf", "license": "fonts/pixel-OFL.txt", "chars_file": "hud.txt"}
  ]
}
```

每个字号是一组 `(family, px)`，各自只存自己的字：

- `sizes`：默认字体（family 0）的字号列表，12–96，按自动规则收字：源码中的非 ASCII 字符串字面量、`i18n/strings.csv`、可选的 `chars_file` 和可打印 ASCII。
- `faces`：逐个声明字号。写了 `chars` 或 `chars_file` 的字号只存这些字；都不写时按自动规则收字。`family` 为 0–15，非 0 字体可用自己的 `source` 和 `license`。
- 最多 16 个字号（含标题字号），总长不超过 512 KiB。大字号建议用 `chars` 限定实际用到的字。

绘制时用 `TR_FONT(family, px)` 选择字号，例如 `draw_text_box(..., TR_FONT(1, 16), ...)`；直接写 18/24/36/48 等同默认字体。包里没有该字号时，宿主用最接近的系统字号绘制。打包结果会列出每个字号的字形数量、位图大小和源字体缺失的字符。发布时 `license` 必填，SDK 将所有字体许可附入 `LICENSES.md`。

应用大厅和安装确认页用包内默认字体的 28 px 字号显示名称，与「添加应用」共用系统行高和基线。声明 `font` 后，SDK 自动从 `title` 和 `titles` 收集标题字形。自动生成的 28 px 标题优先使用 SDK 随附的 Noto Sans CJK KR Medium 子集（覆盖可打印 ASCII 与示例标题），缺字时从应用的 `font.source` 补齐。

只需要大厅标题时，可用 `"font": {"charset": "titles"}`。在此配置中指定 `source`，或用 `sizes` / `faces` 显式声明默认字体的 28 px 字号，SDK 会优先使用应用指定的字体，并从随附子集补充缺少的标题字形。两种字体都缺字时，打包会报出需要补齐的 Unicode 码点。未提供包内字体时，大厅用系统字体显示标题，缺字时依次回退到默认名称和应用 ID。

声明 `font` 的包最低为 Level 11，需要固件 0.4.22 及以上。

应用可在 `i18n/strings.csv` 提供 `key,en,zh,ja,ko` 五列。构建时生成 `tinyrt_strings.h`，在源码包含后用 `tr(STR_HELLO)` 读取 `hello` 的当前系统语言文案，缺少的翻译回退到英语。应用也可以直接读取 `tinyrt_sys_info_v5_t`。翻译表会自动提高包级别到 Level 5，字库提高到 Level 11。

Level 5 可在文本框的对齐字段加入 `TINYRT_TEXT_WRAP`，并用 `text_measure` 取得宽、高和行数。仅使用换行时在 `app.json` 显式声明 `"min_api_level": 5`。Level 5 也支持 8 KiB 单块存档，具体返回值见 [API 参考](docs/api.md)。

Windows 自带的 runner 支持用 `run <应用目录> --locale zh` 预览语言和包内字形。使用另行构建的 runner 时传入 `--runner <路径>`。桌面排版与设备可能有差异，`text_measure` 在无宿主回调的 runner 上返回 −2。

### 图像和音频资源

字符串形式的 `assets` 原样打包文件。列表形式按顺序拼接图像和声音，例如：

```json
{
  "assets": [
    "background.png",
    {"path": "art/hero.png", "format": "index8", "name": "player"},
    "audio/click.wav"
  ]
}
```

PNG 默认生成小端 RGB565（忽略透明度）。`index8` 输出逐像素索引，后接小端 RGB565 调色板。索引 0 表示透明，最多使用 255 个不透明颜色。以 0 为透明索引的调色板 PNG 保留原有索引顺序。其他 PNG 按像素首次出现的颜色分配索引，alpha 小于 128 的像素透明。PCM WAV 支持 8、16、24、32 位采样，混合声道并线性重采样到 16 kHz 单声道 PCM16。WAV 条目可设置 `"clip": "effect"` 去除首尾静音、截取至多一秒，并将末尾 10 ms 淡出。

`build` 会生成 `build/assets/<摘要>/resources.bin` 和 `assets_generated.h`。在 C 源码中使用 `#include <assets_generated.h>`，即可引用如 `ASSET_PLAYER_OFFSET` 和 `ASSET_PLAYER_LENGTH` 的字节偏移及长度。图像还提供 `WIDTH`、`HEIGHT`，索引图另提供 `PALETTE_OFFSET`、`PALETTE_COUNT`。修改素材或顺序后重新执行 `build`，再预览或打包。

`asset_read(offset,ptr,len)`在init/event中只读当前包资源，每次最多4096字节；尚无通用私有文件系统API。每个应用可保存 16 个 i32 KV 槽，Level 4 可保存 24 个槽，并新增最多 2048 字节的私有 blob。guest 不能依赖 WASI/libc、构造器或耗尽预算来让出执行；长任务需主动分片并成功返回。

当前 core 将普通 KV 保存尝试按 manager 全局五秒合并，正常停止强制刷新；`kv_set` 成功只表示 RAM 更新，突然断电可能丢失未持久化变化。故障回调不会获得 stop 补救机会。正常停止及重启是节流例外，应用仍应只保存有意义的变化。

当前固定的 core 支持 `draw_round_rect`、`draw_arc` 和单行 `draw_text_box`；文本框可选择 18/24/36/48 号字体与左/中/右对齐。旧 core 会拒绝尚不支持的导入，包信封通过不能证明图形兼容。普通 clear/rect/text 应用仍可使用原接口。

可选 `int32_t tinyrt_stop(void)` 用于正常离场前的有界保存；省略该定义的旧应用仍可构建。支持它的宿主在初始化成功后最多调用一次，失败或断电不保证调用；返回成功才提交变化的 KV，随后销毁实例。它不是 guest 主动退出接口。Zig 0.13 通过头文件的 Wasm `export_name` 属性导出已定义回调，Clang 同时使用 `--export-if-defined`。

## 示例和安装

- [Flappy Bird / 圆屏 Flappy Bird](examples/flappy/README.md)：466×466 满屏像素场景，触摸起跳、碰撞重试、最高分保存，短按 KEY1 返回大厅。使用经典精灵与音效；素材授权状态见示例 NOTICE。
- [Wave](examples/wave_sim/README.md)：圆屏二维粒子水面，支持 IMU 重力、点击掀浪、长按换色，短按 KEY1 返回大厅。
- [Pixel Quest](examples/pixel_quest/README.md)：原创横版平台跳跃，倾斜或按住左右侧移动、点按起跳，TILEMAP 关卡窗口加精灵，美术与音效由脚本原创生成。
- [Puff](examples/puff/README.md)：Level 3 吹气气球冒险，倾斜移动，含四个世界 16 关、首领战和无尽模式。

BLE 安装使用单独的 `tools/ble_install.py`，先查看 `--help`。它需要 Bleak；Windows 配对还需要对应 WinRT Python 包。设备配对和具体传输 profile 由产品配置提供，应用构建不依赖这些包。

```powershell
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF --pair install examples/flappy/build/flappy.trpkg
```

支持隔离诊断的宿主在 HELLO capability bit 3 标记能力：`quarantine` 列出损坏包，`uninstall --app-id flappy` 解析当前目录完整身份后卸载，无需原包。`list` 只列健康项。重新 install 相同的原包可修复隔离项；最终 QUERY 仍必须确认完整身份，不能把 VERIFY_FAILED 当成成功。

支持分页的宿主在 HELLO capability bit 4 标记能力，最多安装 16 个应用。客户端使用 `LIST_PAGE=0x18`，每页最多三条 info72；目录在翻页期间变化时，从第一页重新读取，完整读取最多尝试三次。generation 是不透明的 64 位标记，客户端校验每页标记、总数、游标、规范身份和严格递增的 app ID；畸形回复立即失败。管理消息不超过 256 字节。

空间查询需要HELLO capability bit5（32）；详情查询需要bit6（64）的section元数据能力：

```powershell
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF storage
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF info --app-id flappy
python tools/ble_install.py --address AA:BB:CC:DD:EE:FF info examples/flappy/build/flappy.trpkg
```

`storage` 输出实际包字节、4 KiB 对齐占用、总空闲、最大连续空闲、健康和隔离总数及容量限制；总空闲不保证能暂存同样大小的连续更新。传输中返回 BUSY。generation 在 JSON 中是精确的 16 位十六进制字符串，表示 wire 小端 u64 的数值，来源与分页 token 相同。BSP RAM 有效位未设置时，六项 internal/external RAM 指标输出 null；runtime heap 的 limit/used/peak 独立有效，始终校验 used≤peak≤limit。

`info` 仅查询已验证健康应用。包路径使用该文件的完整身份和大小；`--app-id` 先解析健康目录的当前完整身份，再发 APP_INFO。返回 title、key_id、ABI、permissions、memory_pages、instruction_budget、wasm_size、assets_size 和完整身份，可供网站/手机对照应用目录。标题和 ID 本身不证明“官方”；来源由发布平台的 app_id 归属保证，设备不校验。客户端严格检查 STORAGE 92 字节与 APP_INFO schema 1（248 字节）或 schema 2（252 字节）布局、schema/保留位、容量关系、身份匹配与 UTF-8，未知能力或畸形回复直接失败。Python 对应 API 为 `storage_info(link)` 和 `app_info(link, identity68_or_info72)`。带字库或本地化名称的包使用 schema 2，并返回 `font_size` 与 `titles_size`。可用 `info --font-details` 显式请求此布局。

设备靠 BLE 配对和屏幕确认决定谁能安装。同一 app_id 的新包会替换旧包并沿用存档，所以社区发布时 app_id 归属由网站保证。

HELLO bit6（64）声明PACKAGE_SECTIONS能力。当前格式1安装要求此位；APP_INFO使用70字节schema1请求、248字节schema1回复。输出`package_format=1`、`selected_backend`、`fallback_reason`及各section大小；总长包含16字节表项、最小4字节对齐和256字节AOT元数据。

`python tools/ble_install.py --address AA:BB:CC:DD:EE:FF runtime`或`await runtime_info(link)`查询实际运行时profile：格式位图（格式1=1）、后端、目标、compat_id、选项摘要与WAMR提交。未启用AOT时全部AOT/profile字段为零；未知schema/位、尺寸矛盾与不完整profile会失败。字段见 [BLE合同](https://github.com/No-Chicken/tinyrt/blob/main/specs/package.md#ble-协商合同)。

Windows 仅在系统发出 PIN 请求后读取控制台，支持退格、Enter、Ctrl-C（取消）和 Ctrl-Z（EOF）。读取使用可取消的异步轮询；系统拒绝配对时会结束读取，不留下阻塞 `input()` 的后台线程。非交互终端必须提供 `--pin`。Python 自动验收可调用 `await windows_pair(address, pin_reader=reader)`，其中 `reader` 是无参数的异步函数，在收到请求后返回六位数字字符串；仍可用原有 `pin` 参数直接提供值。

安装成功、信封校验成功与实际应用行为通过是不同层次的证据。桌面预览只提供有界真实WAMR运行和画面审阅，实际设备行为另行验证。

## 验证

```powershell
# TINYRT_CC 让独立复制构建测试使用明确的工具链；未提供时该编译测试可跳过。
$env:TINYRT_CC = "path/to/zig.exe"
python -m unittest discover -s tests/sdk -v
python -m unittest discover -s tests/transport -v
python -m unittest discover -s tests/package -v
python tests/flappy/run_native.py --cc path/to/zig.exe
python tests/pixel_quest/run_native.py --cc path/to/zig.exe
python tools/tinyrt.py build examples/flappy --cc path/to/zig.exe
```


源码仓库不包含构建缓存、应用包或本机工具链路径。产物保留在被忽略的 `build/` 中，发布时另作附件。

## 契约同步与来源固定

日常 new/build/pack/validate 使用随 SDK 发布的 `include/tinyrt.h` 和 `contracts/` 快照，无需核心仓库。维护者更新 ABI/包/协议契约时，显式指定核心根目录与完整 commit：

```powershell
python scripts/sync_contracts.py --core path/to/tinyrt --revision <40-character-core-commit>
python scripts/sync_contracts.py --core path/to/tinyrt --check
```

同步器验证该路径本身是 core Git 根目录、HEAD 与请求 revision 一致，四件权威契约在该提交中均为普通文件。生成内容直接读取固定 commit 的 Git blob，同时逐字节比对工作区源文件；即使设置 assume-unchanged 或 skip-worktree 也不能隐藏未提交修改。它记录 `contracts/source.json` 中的来源 revision，以及 `guest-v1.h`、`guest-gfx-v1.h`、`abi-v1.json`、`wire-v1.json` 的 SHA-256；生成的 `include/tinyrt.h` 和 `include/tinyrt_gfx.h` 必须与对应权威 guest 头逐字节相同。`--check` 校验 revision、源摘要、快照及生成头，不写文件。SDK 为这些文件固定 LF 换行，不受本机 autocrlf 设置影响。输出写前检查路径，并通过同目录临时文件与原子替换断开已有硬链接，避免改写 SDK 外共用同一文件内容的路径。

除显式更新 revision 外，普通同步也要求锁定的来源 hash 一致。同步方向始终为 core → SDK，核心构建不读取 SDK。

应用版本、ZIP 命名和兼容性注意事项见 [版本管理](specs/version-management.md)。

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
