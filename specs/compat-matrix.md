# S31 应用兼容矩阵

| Guest ABI | API Level | 首个支持固件 | AOT compat_id 前八位 | 基线 SDK |
|---|---|---|---|---|
| 1 | 1 | 0.1.0 | 4da78074 | 0.1.0 |
| 1 | 2 | 0.4.0 | 4da78074 | 0.4.0 |
| 1 | 3 | 0.4.0 | 4da78074 | 0.4.0 |
| 1 | 4 | 0.4.0 | 4da78074 | 0.4.0 |
| 1 | 5 | 0.4.11 | 4da78074 | 0.4.1 |
| 1 | 6 | 0.4.12 | 4da78074 | 0.4.2 |
| 1 | 7 | 0.4.13 | 4da78074 | 0.4.3 |
| 1 | 8 | 0.4.17 | 4da78074 | 0.4.4 |

设备安装时校验完整 compat_id。上表中的短值仅供识别。S31 包元数据的架构是 riscv32，CPU 是 generic-rv32。发布新 Level 后登记首个正式固件及对应 SDK。

固件 0.4.13 的 Wi-Fi 凭据仅在当前应用会话生效。仅使用 NETWORK 的 Level 6 包仍可安装和运行，但 `https_get` 会因没有会话凭据返回 −2。需要联网的应用应升级到 Level 7，声明 WIFI_CONFIG 与 NETWORK，并在启动后提供凭据。应用可以另外声明 STORAGE，自行记住该 `app_id` 的网络。

Level 5 增加按包字库、多语言应用名、文本测量和换行、系统状态和 8 KiB 存档。与 Level 4 使用相同 AOT compat_id。

Level 2～4 都由固件 0.4.0 首次提供；0.2.x 和 0.3.x 没有对外发布。网站按“包的 Level → 首个支持固件”显示最低固件要求，例如需要 Level 3 的包显示“需要固件 0.4.0 及以上”。

麦克风权限 MIC（64）及 `mic_open`、`mic_read`、`mic_features`、`mic_gain`、`mic_close` 均要求 ABI 1、API Level 3。特征帧和应用端校准见[声音检测器](audio-detectors.md)。
