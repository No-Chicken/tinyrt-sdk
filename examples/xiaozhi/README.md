# 小智

在 466×466 圆屏吧唧上按住说话，松手后听小智回答。屏幕会显示语音识别的文字、回答的字幕，以及随聆听、思考和说话而变化的眼睛。应用需要 ESP32-S31、TinyRT ABI 1 / API Level 10、麦克风、扬声器及能访问小智服务的 Wi-Fi。

## 首次使用

1. 在吧唧的应用大厅安装并打开「小智」。出现配网页时，先点「Wi-Fi 名称」，在已与吧唧配对、支持焦点输入的编辑端填写并提交，再点「密码」填写密码。开放网络可直接保留空密码。按「连接」。
2. 使用 Windows 电脑做编辑端时，在 Magie 固件仓库根目录运行下列命令。等终端提示当前输入框后，输入完整值并按回车。若提交后连接关闭，点下一个框再运行一次命令。

   ```powershell
   python esp32/tools/dev/ble_input.py --focus
   ```

3. 如果屏幕显示六位激活码，登录小智控制台，在智能体的「添加设备」中输入该码。若屏幕显示「正在等待服务确认」，保持联网即可。吧唧会自动刷新绑定状态和激活码，取得语音服务配置后连接。[小智控制台](https://xiaozhi.me/)
4. 主画面出现「按住说话」后，按住屏幕中央或设备的用户键讲话，松开发送。在小智说完后可继续下一轮。「你」标识识别结果，「小智」标识回答。长字幕会自动翻页。

## 连接与设备身份

点主画面右上角的三个点进入「连接设置」。「无线网络」可更换当前网络，「重新连接」立即重试语音服务。网络或服务暂时中断时，应用会显示原因并自动延时重试。

已有语音会话时，更换网络、重置绑定和手动重连都会尝试发送小智的 `goodbye` 消息。应用最多给发送队列 350 ms，然后关闭旧连接。通过系统退出时，TinyRT 宿主直接释放网络与音频资源。

网络名称限 32 个 UTF-8 字节。WPA 密码使用 8～63 个字节或 64 个十六进制字符。屏幕用圆点遮住密码。应用把凭据交给本次 TinyRT 会话，随后清空自己的密码副本。再次启动时，如设备未联网，须重新配网。

本机绑定记录保存客户端 UUID、服务颁发的令牌和语音服务地址。「重置绑定」需要二次确认，会生成新的本地 UUID、清除原本地授权并重新获取服务配置。服务端根据设备身份决定是否再次下发激活码。如要从账户移除设备，请在小智控制台操作。

应用使用 HTTPS 访问 `api.tenclass.net/xiaozhi/ota/` 获取激活信息和语音服务配置。建立 WSS 会话后，按住期间采集 16 kHz 单声道语音，以 60 ms 的 Opus 帧上传；松开后播放服务返回的音频。设备可通过 MCP 回报状态和按要求调整屏幕亮度。音量取当前系统设置。

## 构建与安装

在 TinyRT SDK 根目录运行。将 `$app` 和 Zig 路径改成自己的实际位置。设备端安装使用包含 S31 AOT 的包。

```powershell
$app = "examples/xiaozhi"
python -m pip install -r requirements.txt
python tools/tinyrt.py build $app --cc path/to/zig.exe
python tools/tinyrt.py pack $app
python tools/tinyrt.py validate "$app/build/xiaozhi.trpkg" --rebuild-aot
```

在吧唧应用大厅打开「添加」，运行以下命令并按屏幕提示确认，然后从应用大厅打开「小智」。

```powershell
python tools/tinyrt.py install "$app/build/xiaozhi.trpkg" --transport ble
```

运行 `python tools/tinyrt.py run $app --frames 0 --output preview` 可用桌面解释器查看应用首屏。联网、激活、麦克风、扬声器和面板帧率需要在相应设备与服务上验证。

## 圆屏界面

Echo-Mate 主仓库将 Demo 指向 Demo4Echo 的 `fc3ccad`。原机的 P024C128-CTP 是 2.4 英寸、240×320 的矩形屏，SDL 横向预览默认 320×240。下表记录对话页面的视觉参考与本应用的实现。小智独立绘制图形和动画。来源为 [Echo-Mate](https://github.com/No-Chicken/Echo-Mate)、[子模块声明](https://github.com/No-Chicken/Echo-Mate/blob/main/.gitmodules)、[Demo 动画](https://github.com/No-Chicken/Demo4Echo/blob/fc3ccad/DeskBot_demo/gui_app/pages/ui_ChatBotPage/ui_ChatBotPage.c)、[SDL 入口](https://github.com/No-Chicken/Demo4Echo/blob/fc3ccad/DeskBot_demo/main.c) 和[面板规格](https://www.polcd.com/sale-51676818-polcd-2-4-inch-transmissive-240x320-brightness-260-driver-ic-st7789v-interface-4-line-serial-tft-lcd.html)。

| 元素 | Echo-Mate 对话页 | 小智圆屏上的位置与绘法 |
| --- | --- | --- |
| 待机 | 80×80 的白眼距中心左右各 60 px。整组在中心上方 25 px | 两个暖白色 66×74 圆角矩形，以 (168,190)、(298,190) 为中心 |
| 注视与眨眼 | 500 ms 缓入缓出平移，100 ms 收窄眼高至 10 px | 整数平滑插值。待机视线最多横移 13 px；每 4.4 s 眨眼，105 ms 闭至 9 px，保持 35 ms，130 ms 睁开 |
| 聆听 | 100 ms 将双眼由 80 px 收窄到 50 px，并出现问号 | 两眼变成 60×78、略微上移，下方按钮显示「松开发送」 |
| 思考 | 双眼收窄，手与问号逐渐显现并摆动 | 两眼上下错开 8 px，再以 2.3 s 周期横向寻找视线。下方保留识别字幕 |
| 说话与情绪 | 嘴部以 150 ms 往返运动，眼睛以 200 ms 眨动。页面按会话状态选择动画 | 眼睛在 670 ms 周期内上下起伏 5 px。服务的开心、惊讶、困倦、困惑和生气等情绪分别改变弧度、高度、位置或上眼睑 |
| 提示与字幕 | 启动和故障提示在上边缘中央，距顶 10 px | 状态在安全区上沿，来源标签在 y=239，字幕从 (76,266) 起排。用带换行的 `draw_text_box`，长句按 UTF-8 边界分页 |

应用启动时读取 `sys_info` 的安全区。466×466 面板的安全区为从 (68,68) 起的 329×329 方框。表中图形、文字与按钮都在安全区内绘制。动画使用 33 ms 时钟；画面无变化时调用 `draw_skip()`。

随包的 18 px 字库覆盖 GB 2312 一级常用汉字、应用界面文字、英文及常用标点。少见字的显示取决于宿主提供的字形。字体源文件 `dialogue.ttf` 基于 Noto Sans SC Medium，已重命名为 Badge Dialogue Medium，按 SIL Open Font License 1.1 分发。封面为 210×210 像素的原创绘图。[字体许可](OFL.txt)
