#include "assistant.h"
#include "face.h"
#include "ui.h"
#include "tinyrt.h"

/* 交互：
 * - 表情页：按住中部 150 ms 后开始收音，松开发送；两侧内滑或中部左滑进入设置。
 * - 用户键：表情页按一下开始收音、再按一下发送；其他页面按一下返回。
 *   系统保留长按用户键退出应用，所以这里不用“按住说话”。
 * - 设置、配网、重置页：左上角返回或右滑返回。 */
enum { HOLD_MS=150, SLOP=28, SWIPE=70, EDGE_WIDTH=48, EDGE_SWIPE=60, RADIUS=233 };

static ui_input_t input;
static uint32_t phase_at, seen_revision, press_at;
static char initial_edit[65];
static unsigned initial_length;
static assistant_phase_t seen_phase;
static bool dirty, touch_hold, key_hold, pressing, moved;
static int press_x, press_y, edge_side;

static void clear_initial_edit(void)
{
    volatile char *p=initial_edit;
    for(unsigned i=0;i<sizeof(initial_edit);++i)p[i]=0;
    initial_length=0;
}
static void clear_secret(void)
{
    volatile char *p=input.password;
    for(unsigned i=0;i<sizeof(input.password);++i)p[i]=0;
    input.password_len=0;
}
static void store_edit(void)
{
    if(!input.field)return;
    char *value=input.field==1?input.ssid:input.password;
    int n=text_value(value,input.field==1?32:64);
    if(n>=0){
        value[n]=0;
        if(input.field==1)input.ssid_len=(unsigned)n;
        else input.password_len=(unsigned)n;
    }
    /* The placeholder promises the saved password only for the saved network. */
    input.saved_password=!input.password_len&&assistant_wifi_saved(input.ssid,input.ssid_len);
}
static void end_focus(void)
{
    if(input.field){store_edit();text_blur();input.field=0;}
    clear_initial_edit();
    input.editor_missing=false;
}
static void edit_field(int field)
{
    if(input.field)store_edit();
    input.field=field;
    const char *value=field==1?input.ssid:input.password;
    unsigned n=field==1?input.ssid_len:input.password_len;
    clear_initial_edit();
    initial_length=n;
    for(unsigned i=0;i<n;i++)initial_edit[i]=value[i];
    int rc=field==1?text_focus(0,32,"Wi-Fi 名称",12,value,n,-1):
                    text_focus(TINYRT_TEXT_SECRET,64,"Wi-Fi 密码",12,value,n,-1);
    input.editor_missing=rc==-2;
    input.invalid_wifi=false;
}
static void set_hold(bool touch,bool down)
{
    bool before=touch_hold||key_hold;
    if(touch)touch_hold=down;else key_hold=down;
    if(before!=(touch_hold||key_hold))assistant_hold(touch_hold||key_hold);
    dirty=true;
}
static void show(screen_t s)
{
    end_focus();
    if(input.screen==SHOW_WIFI&&s!=SHOW_WIFI)clear_secret();
    input.screen=s;dirty=true;
}
/* Wi-Fi page starts from the network tried last, so a typo needs only a fix. */
static void open_wifi(void)
{
    end_focus();clear_secret();
    uint32_t password_len=0;
    input.ssid_len=assistant_wifi_prefill(input.ssid,input.password,&password_len);
    input.password_len=password_len;input.invalid_wifi=false;
    input.saved_password=!password_len&&assistant_wifi_saved(input.ssid,input.ssid_len);
    input.screen=SHOW_WIFI;dirty=true;
}
static void back(void)
{
    const assistant_view_t *v=assistant_view();
    if(!ui_can_go_back(v,&input))return;
    if(input.screen==SHOW_RESET)show(SHOW_SETTINGS);
    else if(v->phase==ASSISTANT_WIFI)open_wifi();
    else show(SHOW_ASSISTANT);
}
static void tap(int x,int y)
{
    const assistant_view_t *v=assistant_view();
    hit_t hit=ui_hit(v,&input,x,y);
    if(hit==HIT_BACK){back();return;}
    if(input.screen==SHOW_ASSISTANT){
        if(v->phase==ASSISTANT_RETRY)assistant_retry();
    }else if(input.screen==SHOW_SETTINGS){
        if(hit==HIT_ROW1)open_wifi();
        else if(hit==HIT_ROW2){assistant_retry();show(SHOW_ASSISTANT);}
        else if(hit==HIT_ROW3)show(SHOW_RESET);
        else if(hit==HIT_EXIT)app_exit();
    }else if(input.screen==SHOW_RESET){
        if(hit==HIT_CANCEL)show(SHOW_SETTINGS);
        else if(hit==HIT_CONFIRM){assistant_reset();show(SHOW_ASSISTANT);}
    }else if(input.screen==SHOW_WIFI){
        if(hit==HIT_FIELD1)edit_field(1);
        else if(hit==HIT_FIELD2)edit_field(2);
        else if(hit==HIT_CONNECT){
            end_focus();
            if(!input.ssid_len||assistant_configure(input.ssid,input.ssid_len,input.password,input.password_len)<0){
                input.invalid_wifi=true;return;
            }
            clear_secret();input.screen=SHOW_ASSISTANT;
        }
    }
}
static void pressed(int x,int y)
{
    pressing=true;moved=false;press_x=x;press_y=y;press_at=now_ms();
    int cx=x-RADIUS,cy=y-RADIUS,r2=cx*cx+cy*cy;
    edge_side=0;
    if(cx*cx>=cy*cy&&r2>=(RADIUS-EDGE_WIDTH)*(RADIUS-EDGE_WIDTH)&&r2<=RADIUS*RADIUS)
        edge_side=cx<0?1:-1;
}
static void dragged(int x,int y)
{
    int dx=x-press_x,dy=y-press_y;
    if(pressing&&!touch_hold&&(dx>SLOP||dx<-SLOP||dy>SLOP||dy<-SLOP))moved=true;
}
static void released(int x,int y)
{
    if(!pressing)return;
    dragged(x,y);
    pressing=false;dirty=true;
    if(touch_hold){set_hold(true,false);return;}
    int dx=x-press_x,dy=y-press_y,ady=dy<0?-dy:dy;
    if(moved){
        int inward=dx*edge_side;
        bool from_edge=inward>EDGE_SWIPE&&inward>2*ady;
        bool left_swipe=!edge_side&&dx<-SWIPE&&-dx>ady;
        if((input.screen==SHOW_ASSISTANT&&assistant_view()->phase!=ASSISTANT_LISTENING&&
            (from_edge||left_swipe))||(input.screen==SHOW_WIFI&&from_edge))show(SHOW_SETTINGS);
        else if(input.screen!=SHOW_ASSISTANT&&dx>SWIPE&&dx>ady)back();
        return;
    }
    tap(x,y);
}
/* 按住且没有滑动才开始收音，避免左滑时误触发。 */
static void hold_check(uint32_t now)
{
    if(pressing&&!edge_side&&!moved&&!touch_hold&&input.screen==SHOW_ASSISTANT&&
       assistant_view()->phase==ASSISTANT_READY&&now-press_at>=HOLD_MS)set_hold(true,true);
}
static void user_key(bool down)
{
    if(!down)return;
    const assistant_view_t *v=assistant_view();
    if(input.screen!=SHOW_ASSISTANT){back();return;}
    if(key_hold)set_hold(false,false);
    else if(v->phase==ASSISTANT_READY)set_hold(false,true);
}
static void edit_event(int32_t arg)
{
    dirty=true;
    if(arg&TINYRT_EDIT_CANCEL){
        char *value=input.field==1?input.ssid:input.password;
        for(unsigned i=0;i<=initial_length;i++)value[i]=initial_edit[i];
        if(input.field==1)input.ssid_len=initial_length;
        else input.password_len=initial_length;
        input.saved_password=!input.password_len&&assistant_wifi_saved(input.ssid,input.ssid_len);
        text_blur();input.field=0;input.editor_missing=false;clear_initial_edit();
    }else if(arg&(TINYRT_EDIT_COMMIT|TINYRT_EDIT_FOCUS_LOST))end_focus();
    else store_edit();
}

int32_t tinyrt_init(int32_t width,int32_t height)
{
    if(width!=466||height!=466||!ui_layout()||!face_init())return -1;
    if(input_events(TINYRT_INPUT_LIFECYCLE_MASK|TINYRT_INPUT_USER_KEY_MASK|TINYRT_INPUT_EDGE_MASK)<0)return -1;
    clock_interval(33);assistant_init();
    seen_phase=assistant_view()->phase;phase_at=now_ms();
    input.screen=seen_phase==ASSISTANT_WIFI?SHOW_WIFI:SHOW_ASSISTANT;
    dirty=true;
    return 0;
}
int32_t tinyrt_event(int32_t kind,int32_t x,int32_t y,int32_t arg)
{
    if(kind==TINYRT_CLOCK_EVENT){uint32_t now=now_ms();assistant_tick(now);hold_check(now);}
    else if(kind==TINYRT_TOUCH_PRESS)pressed(x,y);
    else if(kind==TINYRT_TOUCH_MOVE)dragged(x,y);
    else if(kind==TINYRT_TOUCH_CANCEL){pressing=false;if(touch_hold)set_hold(true,false);}
    else if(kind==TINYRT_TOUCH_RELEASE)released(x,y);
    else if(kind==TINYRT_USER_KEY_EVENT&&x==1)user_key(y!=0);
    else if(kind==TINYRT_EV_EDIT&&input.field)edit_event(arg);
    const assistant_view_t *v=assistant_view();
    if(v->phase!=seen_phase){
        phase_at=now_ms();seen_phase=v->phase;dirty=true;
        if(v->phase!=ASSISTANT_LISTENING&&(key_hold||touch_hold)){key_hold=touch_hold=false;}
        if(v->phase==ASSISTANT_WIFI&&input.screen==SHOW_ASSISTANT)open_wifi();
    }
    if(v->revision!=seen_revision){seen_revision=v->revision;dirty=true;}
    return 0;
}
int32_t tinyrt_render(void)
{
    const assistant_view_t *v=assistant_view();
    bool was=dirty;dirty=false;
    return ui_render(v,&input,now_ms()-phase_at,was);
}
int32_t tinyrt_stop(void)
{
    clear_initial_edit();clear_secret();assistant_stop();return 0;
}
