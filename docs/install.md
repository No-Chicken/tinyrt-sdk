# 安装、查询与诊断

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

## 示例和安装

- [Flappy Bird / 圆屏 Flappy Bird](../examples/flappy/README.md)：466×466 满屏像素场景，触摸起跳、碰撞重试、最高分保存，短按 KEY1 返回大厅。使用经典精灵与音效；素材授权状态见示例 NOTICE。
- [Wave](../examples/wave_sim/README.md)：圆屏二维粒子水面，支持 IMU 重力、点击掀浪、长按换色，短按 KEY1 返回大厅。
- [Pixel Quest](../examples/pixel_quest/README.md)：原创横版平台跳跃，倾斜或按住左右侧移动、点按起跳，TILEMAP 关卡窗口加精灵，美术与音效由脚本原创生成。
- [Puff](../examples/puff/README.md)：Level 3 吹气气球冒险，倾斜移动，含四个世界 16 关、首领战和无尽模式。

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
