# 语音助手

在 466×466 圆屏吧唧上按住说话，松手后听小智回答。圆屏用眼睛、嘴形、问号和手势表现待机、聆听、思考和回答。应用需要 ESP32-S31、TinyRT ABI 1 / API Level 10、麦克风、扬声器及能访问小智服务的 Wi-Fi。

## 首次使用

1. 在应用大厅打开「语音助手」。它使用新 ID `voice-assistant`，可与 v1「小智」并存，首次启动会创建自己的本地身份。出现配网页时，点「网络名称」，在已配对、支持焦点输入的编辑端填写并提交，再点「密码」填写密码，最后点「连接」。开放网络可留空密码。
2. 使用 Windows 电脑做编辑端时，在 Magie 固件仓库根目录运行下列命令。等终端提示当前输入框后，输入完整值并按回车。若提交后连接关闭，点下一个框再运行一次命令。

   ```powershell
   python esp32/tools/dev/ble_input.py --focus
   ```

3. 保持吧唧联网。如果屏幕显示六位激活码，登录小智控制台，在智能体的「添加设备」中输入该码。应用会自动刷新激活码与绑定状态，取得语音服务配置后连接。[小智控制台](https://xiaozhi.me/)
4. 双眼变白并开始左右张望后即可对话：按住屏幕任意位置讲话，松开发送；或按一下用户键开始、再按一下发送。小智说完后可继续下一轮。长按用户键由系统退出应用。

## 连接与设备身份

在主画面向左滑进入「设置」，点左上角箭头、向右滑或按一下用户键返回。「无线网络」可更换当前网络，「重新连接」立即重试语音服务。网络或服务暂时中断时，双眼闭成两条线，应用自动延时重试，也可轻点屏幕立即重试。

已有语音会话时，更换网络、重置绑定和手动重连都会尝试发送小智的 `goodbye` 消息。应用最多给发送队列 350 ms，然后关闭旧连接。通过系统退出时，TinyRT 宿主直接释放网络与音频资源。

网络名称限 32 个 UTF-8 字节。WPA 密码使用 8～63 个字节或 64 个十六进制字符。屏幕用圆点遮住密码。应用把凭据交给本次 TinyRT 会话，随后清空自己的密码副本。再次启动时，如设备未联网，须重新配网。

本机绑定记录保存客户端 UUID、服务颁发的令牌和语音服务地址。「重置绑定」需要二次确认，会生成新的本地 UUID、清除原本地授权并重新获取服务配置。服务端根据设备身份决定是否再次下发激活码。如要从账户移除设备，请在小智控制台操作。

应用使用 HTTPS 访问 `api.tenclass.net/xiaozhi/ota/` 获取激活信息和语音服务配置。建立 WSS 会话后，收音期间采集 16 kHz 单声道语音，以 60 ms 的 Opus 帧上传；松开后播放服务返回的音频。设备可通过 MCP 回报状态和按要求调整屏幕亮度。音量取当前系统设置。

## 构建与安装

在 TinyRT SDK 根目录运行。将 `$app` 和 Zig 路径改成自己的实际位置。设备端安装使用包含 S31 AOT 的包。

```powershell
$app = "examples/voice_assistant"
python -m pip install -r requirements.txt
python tools/tinyrt.py build $app --cc path/to/zig.exe
python tools/tinyrt.py pack $app
python tools/tinyrt.py validate "$app/build/voice-assistant.trpkg" --rebuild-aot
```

在吧唧应用大厅打开「添加」，运行以下命令并按屏幕提示确认，然后从应用大厅打开「语音助手」。

```powershell
python tools/tinyrt.py install "$app/build/voice-assistant.trpkg" --transport ble
```

运行 `python tools/tinyrt.py run $app --frames 0 --output preview` 可用桌面解释器查看应用首屏。联网、激活、麦克风、扬声器和面板帧率需要在相应设备与服务上验证。

## 圆屏界面

对话主页用表情代替 v1 的字幕和按钮。动效参考 Echo-Mate 对话页的状态机与时间线，将 320×240 的坐标以屏幕中心为原点放大 1.4 倍。眼睛和嘴由圆角矩形绘制。问号、思考气泡和手指来自 `icons/` 下的 SVG，由 `make_icons.py` 每隔 2° 预渲染一帧，共 28 帧，存入随包资源 `icons.bin`。修改 SVG 后运行 `python make_icons.py` 重新生成。[Demo4Echo 对话页](https://github.com/No-Chicken/Demo4Echo/blob/main/DeskBot_demo/gui_app/pages/ui_ChatBotPage/ui_ChatBotPage.c)

| 助手状态 | 画面 |
| --- | --- |
| 待机 | 两段动画轮流：①双眼移到左上，眨两次，再移到右下后回中；②眼睛上沿被收起成半月形，右上出现摆动的思考气泡 |
| 聆听 | 双眼收窄，右上问号淡入并左右摆动，期间两次眯眼 |
| 思考 | 同聆听的眯眼，下方手指托腮摆动，问号与手指在 1.5 s 后淡出 |
| 说话 | 下方半圆形嘴巴开合，期间眨眼两次 |
| 启动 | 双眼灰色缓慢呼吸（原页面显示文字，这里不显示） |
| 故障 | 双眼闭成两条线，下方一个琥珀色圆点；轻点屏幕重试 |

动画使用 33 ms 时钟，画面无变化时调用 `draw_skip()`。配网、设置和重置页使用 24/36 px 随包字体，左上角返回箭头与右滑都能返回。

SDK 从源码字符串、默认标题和三种标题译文自动收字。24 px 和 36 px 字库用于应用界面，28 px 字库只含标题字，用于大厅。字体源文件 `dialogue.ttf` 基于 Noto Sans SC Medium，已重命名为 Badge Dialogue Medium；标题所需的其余日文、韩文字形取自 SDK 随附的 Noto Sans CJK KR Medium 子集。两者均按 SIL Open Font License 1.1 分发。封面为 210×210 像素的原创绘图。[字体许可](OFL.txt)
