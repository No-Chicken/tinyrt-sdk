# 联网与附近直连

## 本次运行的 Wi-Fi 凭据（Level 7）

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

## 网络（Level 9）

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

## HTTPS GET（Level 6）

天气、行情等应用在 `permissions` 加入 NETWORK（1024）。在 init 或 event 中调用 `https_get(url, length)`，传入最多 512 字节的 ASCII HTTPS URL。宿主验证服务器证书，接受 2xx 响应。请求不跟随重定向，每个应用最多保留一个请求和 8192 字节的响应体。URL 不可包含用户信息或片段，接口不提供请求头、凭据或 TLS 选项。

在后续 event（如 CLOCK）中调用 `https_read(dst, capacity)`。返回非负数时得到完整响应的字节数，空响应为 0，宿主不追加 NUL。`TINYRT_HTTPS_PENDING` 表示请求进行中，等下一次事件再读。`TINYRT_HTTPS_SHORT_BUFFER` 可用更大缓冲区重试。返回 −1 时请求已结束，可重新请求。离开页面时可调用 `https_cancel()`，退出应用时运行时会释放请求。自固件 0.4.18 起，同时声明 MIC 与 NETWORK 的应用也可读取原始 PCM。

桌面预览从无凭据状态启动。`run <应用目录> --https-response weather.json` 设置本地响应体。Guest 在本次运行调用 `wifi_configure` 后才能发起模拟请求，读取响应需等待虚拟时钟推进。省略响应文件可验证离线分支。固件 0.4.13 与配套预览器运行仅声明 NETWORK 的旧 Level 6 包时，`https_get` 会因本次运行缺少凭据返回 −2。要恢复联网，更新应用并重新打包为 Level 7，声明 WIFI_CONFIG 和 NETWORK，在请求前提供凭据。

## 附近徽章直连（Level 13）

两台徽章通过 ESP-NOW 直接收发数据，适合双人对战、同屏协作。在 `app.json` 中声明 PEER（8192）权限和 `"min_api_level": 13`，需要 S31 固件 0.4.27 或更新版本。设备的 API Level 不足时，安装阶段就会拒绝这个包。见[兼容矩阵](../../specs/compat-matrix.md)。

在 `init` 或 `event` 回调中打开直连，在后续回调里收发数据。以下示例中 `single_player` 是应用保存的单机模式标志，`buf` 和 `n` 是待发送的数据及字节数。

```c
/* 0 为默认 1 号信道，也可选 1、6、11。 */
single_player = peer_open(0, 0) != 0;
```

```c
if (!single_player) {
    int32_t sent = peer_send(TINYRT_PEER_BROADCAST, buf, n);
    /* sent == 1 时可等下一帧重试。 */
    uint32_t from;
    int32_t rssi;
    uint8_t pkt[TINYRT_PEER_MAX_BYTES];
    int32_t len;
    while ((len = peer_recv(&from, &rssi, pkt, sizeof pkt)) >= 0) {
        /* 在这里处理 pkt 的前 len 个字节。from 可用于单播回复。 */
    }
    if (sent == -2 || len == -2) {
        peer_close();
        single_player = 1;
    }
}
```

- **`peer_open` 返回 −2 时退回单机玩法。** 这适用于应用已经启动、宿主无法提供直连的情况，例如未实现直连的模拟器。−1 表示权限、参数或调用时机不符合要求。
- **广播每包最多 1400 字节。** 发送返回 −2 时，可能是射频不可用或发送失败。单播还可能是对端编号已失效。
- 只有 `app_id` 相同的应用能互相收到。宿主在每个包前加入 `app_id` 哈希和协议版本，不同应用互不可见。
- 应用拿到的是会话内的对端编号，不是 MAC 地址。没有配置 Wi-Fi 时，宿主在本次会话使用随机的本地管理 MAC。同一台徽章重新打开应用会得到新编号，请在包里放自己的玩家标识或握手。
- `peer_open` 返回 0 后，射频可能还在后台启动。启动期间 `peer_send` 返回 1；启动失败时 `peer_send`、`peer_recv` 返回 −2。
- `peer_send` 返回 0 表示已入队，1 表示忙（启动中、超过每秒 200 包或突发 20 包、发送队列满），可以下一帧再发。空中丢包不会报告，需要可靠送达时自己做确认和重传。`peer_recv` 一次读一包：−3 暂无数据，−4 缓冲区小（包保留）。
- 会话内最多记住 8 个对端；更多时，最久没出现且未配对的对端编号失效，向它单播返回 −2。
- `peer_pair(peer, code)` 用双方屏幕上显示的同一配对码（0–999999）派生链路密钥，此后发给该对端的单播会加密，最多 6 个对端。两边都要用同一配对码；码不一致时单播会被丢弃。广播始终不加密。配对码只防路人旁听，不能代替账号级别的安全。
- 本次运行已用 `wifi_configure` 配置网络时，直连跟随所连 AP 的信道，两台徽章需要在同一信道上，连接同一个 2.4 GHz AP 即可。直连打开期间 `wifi_configure` 返回 −2。没有配网的应用不需要 WIFI_CONFIG 或 NETWORK 权限。
- 和手机 Magie 输入（BLE 手柄）同时使用时射频分时共享，延迟和丢包会变大，请按实测留余量。
- 应用退出、崩溃或调用 `peer_close` 时宿主关闭直连并释放射频。

桌面预览用本机 UDP 组播（239.255.77.13:47813，仅回环网卡）模拟直连：在同一台电脑上开两个 `tinyrt-run.exe` 运行同一个 Wasm 即可互发包。`--peer-app` 指定模拟的应用 ID（默认取 Wasm 文件名），`--peer-port` 换端口隔离多组测试，`--peer-off 1` 模拟射频不可用。速率限制按虚拟时间计算，丢包和时序取决于本机。
