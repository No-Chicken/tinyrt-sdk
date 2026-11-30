# Wi-Fi 输入

在支持 ABI 1、API Level 8 的吧唧上启动应用。在已与吧唧绑定的电脑上，从 Magie 固件仓库根目录运行 `python esp32/tools/dev/ble_input.py`。客户端会扫描设备并提示输入 Wi-Fi 名称和密码，输入密码时屏幕不显示字符。

SSID 最多 32 个 UTF-8 字节，开放网络提交空密码，WPA 密码使用 8～63 字节或 64 个十六进制字符的 PSK。应用收到两个有效字段后，把凭据交给本次会话的 Wi-Fi 服务。它留出至少一秒让电脑收到最后一个字段的 ACK，然后关闭 BLE 输入窗口。后续时钟事件确认窗口已关闭后，应用才启动 Wi-Fi，请求 `https://www.apple.com/library/test/success.html`。屏幕显示第一次读到的正文字节数或错误码。

联网失败时屏幕显示错误码。如果最后一个字段来自 BLE，应用会重新开放输入，此时可再次运行电脑客户端，在同一次应用运行中改正密码。通过 pogo 外设输入时也可直接重新提交密码。应用保留本次输入的 SSID，交给 Wi-Fi 服务后立即清零应用内的密码副本，请求结束后清除会话凭据。首次打开 BLE 忙时每秒重试一次，最多约两分钟。已打开的窗口等待认证超时后，退出并重新启动应用可再次打开。

在 SDK 根目录运行以下命令创建项目并构建 S31 应用包。

```powershell
python tools/tinyrt.py new my-network --template wifi_input --title "Wi-Fi 输入"
python tools/tinyrt.py build my-network --cc path/to/zig.exe
python tools/tinyrt.py pack my-network
python tools/tinyrt.py validate my-network/build/my-network.trpkg --rebuild-aot
```

项目在 `main.c` 中声明两个输入字段和状态文案。随包的 24 px 字库覆盖这些中文，在不同系统语言下均可显示。更换文案时请核对字库是否包含新增汉字。源文件 `input-status.ttf` 是 Noto Sans SC Regular 的子集，按随附的 SIL Open Font License 1.1 分发。
