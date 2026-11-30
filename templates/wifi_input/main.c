#include "tinyrt.h"

enum { INPUT, ACK_WAIT, RADIO_CLOSING, REQUEST, FORMAT_ERROR, NETWORK_ERROR, SUCCESS };
static int phase, window, open_retries, retry_ble, result;
static uint32_t submitted_ms;
static char ssid[32], password[64], response[8192];
static int ssid_len, password_len = -1;

static void clear_password(void)
{
    volatile char *p=password;
    for (unsigned i=0;i<sizeof(password);i++) p[i]=0;
    password_len=-1;
}

static void open_window(void)
{
    int rc=link_open(TINYRT_LINK_BLE);
    if (rc==-2 && open_retries>0) open_retries--;
    else open_retries=0;
    window=link_status();
}

int32_t tinyrt_init(int32_t width,int32_t height)
{
    (void)width;(void)height;
    clock_interval(1000);
    open_retries=120;
    open_window();
    static const char name[]="Wi-Fi 名称", secret[]="密码";
    text_prompt(0,0,sizeof(ssid),name,sizeof(name)-1);
    text_prompt(1,TINYRT_PROMPT_SECRET,sizeof(password),secret,sizeof(secret)-1);
    return 0;
}

static void receive_field(int field,int len,int source)
{
    if (phase!=INPUT && phase!=FORMAT_ERROR && phase!=NETWORK_ERROR) return;
    if (field==0) {
        ssid_len=text_read(ssid,sizeof(ssid));
        if (ssid_len<=0 || ssid_len!=len) {
            ssid_len=0;
            clear_password();
            phase=FORMAT_ERROR;
            return;
        }
    } else if (field==1) {
        clear_password();
        password_len=text_read(password,sizeof(password));
        if (password_len<0 || password_len!=len) {
            clear_password();
            phase=FORMAT_ERROR;
            return;
        }
    } else return;
    phase=INPUT;
    if (!ssid_len || password_len<0) return;
    result=wifi_configure(ssid,(uint32_t)ssid_len,password,(uint32_t)password_len);
    clear_password();
    if (result<0) {
        phase=result==-1 ? FORMAT_ERROR : NETWORK_ERROR;
        return;
    }
    retry_ble=source==TINYRT_LINK_BLE;
    open_retries=0;
    submitted_ms=now_ms();
    phase=ACK_WAIT;
}

static void network_failed(void)
{
    wifi_configure(0,0,0,0);
    phase=NETWORK_ERROR;
    if (retry_ble) {
        open_retries=120;
        open_window();
    }
}

int32_t tinyrt_event(int32_t kind,int32_t x,int32_t y,int32_t arg)
{
    if (kind==TINYRT_EV_TEXT) receive_field(x,y,arg);
    if (kind==TINYRT_EV_LINK) {
        window=x;
        if (x==0) {
            clear_password();
            open_retries=0;
        }
    }
    if (kind==2) {
        if (phase==ACK_WAIT) {
            /* A clock event may already be queued behind TEXT. Give the peer
             * time to receive the final ACK before stopping the controller. */
            if (now_ms()-submitted_ms<1000u) return 0;
            if (link_status()>0) link_close();
            phase=RADIO_CLOSING;
        } else if (phase==RADIO_CLOSING) {
            window=link_status();
            if (window==0) {
                static const char url[]="https://www.apple.com/library/test/success.html";
                result=https_get(url,sizeof(url)-1);
                if (result==0) phase=REQUEST;
                else network_failed();
            }
        } else if (phase==REQUEST) {
            result=https_read(response,sizeof(response));
            if (result>0) {
                wifi_configure(0,0,0,0);
                phase=SUCCESS;
            } else if (result!=-3) network_failed();
        } else if (open_retries) open_window();
    }
    return 0;
}

static char *append(char *dst,const char *src)
{
    while (*src) *dst++=*src++;
    return dst;
}

static char *number(char *dst,int value)
{
    char digits[12];
    unsigned n=0, magnitude=(unsigned)value;
    if (value<0) {
        *dst++='-';
        magnitude=0u-magnitude;
    }
    do {
        digits[n++]=(char)('0'+magnitude%10u);
        magnitude/=10u;
    } while (magnitude);
    while (n) *dst++=digits[--n];
    return dst;
}

int32_t tinyrt_render(void)
{
    char message[64], *end=message;
    if (phase==SUCCESS) {
        end=append(end,"联网成功 ");
        end=number(end,result);
        end=append(end," 字节");
    } else if (phase==NETWORK_ERROR) {
        end=append(end,"联网失败 ");
        end=number(end,result);
    } else if (phase==FORMAT_ERROR) end=append(end,"格式不对");
    else if (phase==ACK_WAIT || phase==RADIO_CLOSING || phase==REQUEST) end=append(end,"正在联网");
    else if (window==3) end=append(end,"输入中");
    else if (window==2) end=append(end,"已连接");
    else if (window==1 || open_retries) end=append(end,"等待连接");
    else end=append(end,"已关闭");
    draw_clear(0x101820);
    return draw_text_box(42,195,382,76,message,(uint32_t)(end-message),0xffffff,24,1);
}

int32_t tinyrt_stop(void)
{
    clear_password();
    return 0;
}
