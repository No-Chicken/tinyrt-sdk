# 输入：手柄、边缘触摸与文本输入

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
请在 CHANGELOG 与 listing 中注明。桌面预览的事件脚本格式见 [specs/gamepad.md](../../specs/gamepad.md)。

## 接管边缘触摸（Level 12）

在 `app.json` 中声明 `"min_api_level": 12`。在 `tinyrt_init` 里用 `input_events` 订阅 `TINYRT_INPUT_LIFECYCLE_MASK | TINYRT_INPUT_EDGE_MASK`，需要用户键时一并加上 `TINYRT_INPUT_USER_KEY_MASK`。S31 会将从两侧边缘起手的按下、移动、松开或取消事件按原坐标交给应用。应用可据此打开自己的菜单。未订阅时，边缘内滑沿用系统返回手势。

在菜单的「返回大厅」按钮事件里调用 `app_exit()`。宿主会在回调结束后正常停止本次会话，执行应用提供的 `tinyrt_stop` 清理函数。长按实体用户键也能退出。使用这些接口的应用需要固件 0.4.25 或更新版本。

## 外部文本输入（Level 8）

应用在清单中声明 REMOTE_INPUT（4096），用 `text_prompt` 发布最多四个字段。pogo 外设和 USB 数据线可直接输入。需要 BLE 时调用 `link_open(TINYRT_LINK_BLE)`，它需要已绑定设备，窗口忙或未绑定时返回 −2。未声明该权限的 Level 8 应用调用 `link_open` 返回 −1。

`TINYRT_EV_TEXT`（14）在 x、y、arg 中给出字段号、UTF-8 字节数与来源（0 pogo，1 BLE，2 USB 数据线）。在该回调中调用 `text_read`，缓冲过短可在回调结束前重试。`TINYRT_EV_LINK`（15）的 x 表示关闭、广播、已认证或会话活动（0～3）。两种事件由权限控制。

运行 `python tools/tinyrt.py new my-network --template wifi_input --title "Wi-Fi 输入"` 创建配网项目，清单中的应用 ID 默认取自新目录名。模板包含接受外部输入、设置会话网络和读取 HTTPS 响应的完整流程。详见 [Wi-Fi 输入模板](../../templates/wifi_input/README.md)。

## 焦点式文本输入（Level 9）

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
