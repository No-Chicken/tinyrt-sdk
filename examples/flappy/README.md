# Flappy Bird · 466×466 圆屏演示

开发版固件可从 SDK 根目录运行 `python tools/tinyrt.py dev examples/flappy` 构建、安装并启动应用。加 `--watch` 后会在源码变化时重装。

客户版固件先运行 `python tools/tinyrt.py build examples/flappy` 和 `python tools/tinyrt.py pack examples/flappy`。在设备应用大厅打开“添加”页，运行 `python tools/tinyrt.py install examples/flappy/build/flappy.trpkg --transport ble`，在设备上确认安装，再从大厅启动。

目标设备为 Magie S31，最低固件为 0.4.22（TinyRT ABI 1 / API Level 11）。使用 SDK 的 `pack` 或 `release` 生成包含 S31 AOT 的包。

应用发布版本唯一来源为 app.json.version，构建不自动递增。

精灵后端每 33 ms CLOCK 更新物理并提交完整画面，固定 33 ms 物理步长及余数补偿保留。旧 RGB565 后端继续使用 8 ms CLOCK 和四条合成路径。

采用经典 Flappy Bird 小鸟、管道、背景、像素数字、Game Over 计分板和橙色 OK 按钮。画面铺满圆屏，小鸟三帧扇翼、地面滚动，失败后下落并显示得分、最高分、NEW 纪录提示；10 分银牌、20 分金牌。封面也来自游戏内实际素材。

## 操作

- 点击游戏区域起跳。按住、拖动和松手不连跳。
- 穿过管道得分；碰到管道、上边界或地面结束。
- 失败后 600 ms 显示计分板，800 ms 后可点击橙色 OK 重开。
- 最高分写入应用独立 KV；正常退出保存。突然断电仍受 Host 延迟落盘规则影响。
- 短按 KEY1 返回应用大厅；新固件也支持左右边缘侧滑返回。游戏不订阅用户键，沿用宿主退出和最高分保存流程。输入队列取消会清除触摸状态。

音效使用原始 wing、point、hit、die WAV 转换出的 16 kHz 单声道 PCM。碰撞先播放 hit，随后播放 die。宿主后台有界队列播放，不在游戏回调里等待扬声器；队列满时允许丢弃音效。桌面 runner 校验音频请求但静音，不代表真机扬声器已经验收。IMU 和 MIC 未使用。

## 构建与验证

需要 Python、Pillow、SDK requirements、Zig 0.13 和支持 audio_play 的匹配 runner。以下从 SDK 根目录运行：

```powershell
python examples/flappy/prepare_assets.py
python tests/flappy/run_native.py --cc path/to/zig.exe
python tools/tinyrt.py build examples/flappy --cc path/to/zig.exe
python tools/tinyrt.py run examples/flappy --runner path/to/tinyrt-run.exe --events examples/flappy/events.json --frames 32,990,3300,6600,9900,14000 --output examples/flappy/build/classic-preview
python tools/tinyrt.py pack examples/flappy
python tools/tinyrt.py validate examples/flappy/build/flappy.trpkg
python tools/tinyrt.py release examples/flappy --cc path/to/zig.exe --runner path/to/tinyrt-run.exe
```

应用 ID 为 flappy。游戏中分数显示在屏幕 y=88。

游戏使用 33 ms 固定整数物理与有界补帧；8 ms 时钟分四条带合成 233×233 RGB565 完整帧，再由宿主放大到 466×466。一帧只提交一张图，部分合成帧不显示；像素素材通过包内只读资源读取，避免超出解释器回调预算。32 ms 合成周期是软件目标，不是设备帧率实测结果。

测试覆盖持续按压、队列取消、重试、防误触、得分与最高分、时钟回绕、像素/音频资源边界。事件脚本飞行约 12 秒后停止操作，最后一帧展示失败计分板。截图来自真实 WAMR 解释器。

## 网页交付与素材来源

`release/<app_id>-v<version>-wasm-aot.zip` 是本项目唯一交付 ZIP，包含 AOT 应用包、封面、三张真实 WAMR 截图、README、CHANGELOG、LICENSES、网站 v2 清单和构建报告；同目录保留展开文件夹。
listing.json 提供展示资料与截图时刻，release 自动执行原生测试、编译、预览、打包和自检。
应用版本只使用 app.json.version 整数，反复本地构建不自动升版本。release 默认 AOT，默认使用 SDK 内置的 S31 wamrc。
Wasm 文件用于编译与预览，也保留在 AOT 包内；独立 Wasm ZIP 不用于交付。设备验收要确认实际选择 AOT 后端。

原始素材和音效保存在 assets/，转换结果为 resources.bin 与 assets_generated.h。来源与版权说明见 [assets/NOTICE.md](assets/NOTICE.md)。原版素材权利并不因仓库代码开源而自动转授；网页资料明确标注素材授权尚未核实。
