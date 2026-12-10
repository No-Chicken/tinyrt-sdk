# 马达与 Opus 语音

麦克风权限与标定见 [麦克风标定与声音检测](../../specs/audio-detectors.md)。

## 马达反馈

应用清单在原权限基础上加 `32`（HAPTIC），例如 DRAW + INPUT + CLOCK + HAPTIC 为 `43`。
在 `tinyrt_init` 或 `tinyrt_event` 中调用 `haptic_pulse(50, 100)`，以 50% 强度震动 100 ms；
`haptic_stop()` 提前停止。调用非阻塞，新脉冲替换旧脉冲；强度范围 1..100%，时长 1..2000 ms。
返回 0 表示成功，1 表示设备无马达或不可用；非法参数、缺权限或在 render/stop 调用会失败。
宿主在应用退出、异常或切换时停止马达。S31 支持，桌面预览返回不支持。
需要支持这些 import 的宿主与桌面 runner；旧宿主拒绝新 import。

## Opus 语音（Level 10）

固件 0.4.19 支持每个应用同时打开一个 Opus 编码器和一个解码器。声明 AUDIO（16）或 MIC（64）即可调用六个 Opus 接口。导入其中任何一个时，打包器会将最低 API Level 写为 10，并在提高声明值时提示。只用较早接口的包仍按实际导入、权限和清单要求确定最低版本。

- `opus_enc_open(frame_ms, bitrate, complexity)` 配置 16 kHz 单声道编码。帧长可选 20、40、60 ms，码率填 0 表示自动，复杂度范围为 0..10。`opus_encode` 每次输入一帧 S16LE PCM，分别为 640、1280、1920 字节，返回包的字节数。
- `opus_dec_open()` 配置 16 kHz 单声道输出。将一个完整的 Opus 包传给 `opus_decode`，返回解出的 PCM 字节数。24 kHz 语音包也可以直接解码。包长为 0 时执行丢包补偿。输入和输出使用互不重叠的缓冲。
- 打开返回 0 表示成功、1 已打开、−1 参数错误、−2 不可用。编解码返回 −4 表示输出缓冲不足。使用完毕后调用 `opus_enc_close()` 或 `opus_dec_close()`。桌面 runner 的编解码器打开会返回 −2。

Level 10 的 `audio_write` 单次可传 32000 字节，播放队列最长 1 秒，麦克风 FIFO 最长 2 秒。绘制文本上限为 255 个 UTF-8 字节。需要使用这些配额或新增调用阶段、且没有导入 Level 10 接口的应用，应在 `app.json` 声明 `"min_api_level": 10`。
