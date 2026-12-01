#include "assistant.h"
#include "ui.h"
#include "tinyrt.h"

static ui_input_t input;
static uint32_t phase_at, subtitle_at, seen_revision;
static char previous_subtitle[256], initial_edit[65];
static unsigned initial_length;
static assistant_phase_t seen_phase;
static int last_key;
static bool dirty, touch_hold, key_hold;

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
static bool inside(int x,int y,int l,int t,int w,int h)
{
    return x>=l&&x<l+w&&y>=t&&y<t+h;
}
static void back(void)
{
    end_focus();
    input.screen=assistant_view()->phase==ASSISTANT_WIFI?SHOW_WIFI:SHOW_ASSISTANT;
    dirty=true;
}
static void pressed(int x,int y)
{
    const assistant_view_t *v=assistant_view();
    if(input.screen==SHOW_ASSISTANT && (v->phase==ASSISTANT_READY||v->phase==ASSISTANT_LISTENING)
        && inside(x,y,76,155,314,253))set_hold(true,true);
}
static void released(int x,int y)
{
    const assistant_view_t *v=assistant_view();
    if(touch_hold){set_hold(true,false);return;}
    dirty=true;
    if(input.screen==SHOW_RESET){
        if(inside(x,y,87,285,139,60)){input.screen=SHOW_SETTINGS;return;}
        if(inside(x,y,241,285,139,60)){assistant_reset();back();}
        return;
    }
    if(input.screen==SHOW_SETTINGS){
        if(inside(x,y,67,103,67,60)){back();return;}
        if(inside(x,y,78,174,310,53)){input.screen=SHOW_WIFI;return;}
        if(inside(x,y,78,239,310,53)){assistant_retry();back();return;}
        if(inside(x,y,78,304,310,53))input.screen=SHOW_RESET;
        return;
    }
    if(input.screen==SHOW_WIFI){
        if(v->phase!=ASSISTANT_WIFI && inside(x,y,67,103,67,60)){back();return;}
        if(inside(x,y,73,170,320,54)){edit_field(1);return;}
        if(inside(x,y,73,235,320,54)){edit_field(2);return;}
        if(inside(x,y,137,328,192,58)){
            end_focus();
            if(!input.ssid_len || assistant_configure(input.ssid,input.ssid_len,input.password,input.password_len)<0){
                input.invalid_wifi=true;return;
            }
            clear_secret();input.screen=SHOW_ASSISTANT;
        }
        return;
    }
    if(inside(x,y,320,78,67,53)){input.screen=SHOW_SETTINGS;return;}
    if(v->phase==ASSISTANT_RETRY && inside(x,y,125,321,216,65))assistant_retry();
}
int32_t tinyrt_init(int32_t width,int32_t height)
{
    if(width!=466||height!=466||!ui_layout())return -1;
    input_events(TINYRT_INPUT_LIFECYCLE_MASK|TINYRT_INPUT_USER_KEY_MASK);
    clock_interval(33);assistant_init();
    seen_phase=assistant_view()->phase;phase_at=subtitle_at=now_ms();
    input.screen=seen_phase==ASSISTANT_WIFI?SHOW_WIFI:SHOW_ASSISTANT;
    dirty=true;last_key=-1;
    return 0;
}
int32_t tinyrt_event(int32_t kind,int32_t x,int32_t y,int32_t arg)
{
    if(kind==TINYRT_CLOCK_EVENT)assistant_tick(now_ms());
    else if(kind==TINYRT_TOUCH_PRESS)pressed(x,y);
    else if(kind==TINYRT_TOUCH_CANCEL){if(touch_hold)set_hold(true,false);}
    else if(kind==TINYRT_TOUCH_RELEASE)released(x,y);
    else if(kind==TINYRT_USER_KEY_EVENT && x==1){
        if(!y && key_hold)set_hold(false,false);
        else if(y && input.screen==SHOW_ASSISTANT && assistant_view()->phase==ASSISTANT_READY)set_hold(false,true);
    }else if(kind==TINYRT_EV_EDIT && input.field){
        dirty=true;
        if(arg&TINYRT_EDIT_CANCEL){
            char *value=input.field==1?input.ssid:input.password;
            for(unsigned i=0;i<=initial_length;i++)value[i]=initial_edit[i];
            if(input.field==1)input.ssid_len=initial_length;
            else input.password_len=initial_length;
            text_blur();input.field=0;input.editor_missing=false;clear_initial_edit();
        }else if(arg&(TINYRT_EDIT_COMMIT|TINYRT_EDIT_FOCUS_LOST))end_focus();
        else store_edit();
    }
    const assistant_view_t *v=assistant_view();
    if(v->phase!=seen_phase){
        phase_at=now_ms();seen_phase=v->phase;dirty=true;
        if(v->phase==ASSISTANT_WIFI && input.screen==SHOW_ASSISTANT)input.screen=SHOW_WIFI;
    }
    if(v->revision!=seen_revision){
        seen_revision=v->revision;dirty=true;
        for(unsigned i=0;i<sizeof(previous_subtitle);i++){
            if(previous_subtitle[i]!=v->subtitle[i]){
                for(unsigned j=i;j<sizeof(previous_subtitle);j++){
                    previous_subtitle[j]=v->subtitle[j];
                    if(!v->subtitle[j])break;
                }
                subtitle_at=now_ms();break;
            }
            if(!v->subtitle[i])break;
        }
    }
    return 0;
}
int32_t tinyrt_render(void)
{
    const assistant_view_t *v=assistant_view();uint32_t now=now_ms(),age=now-phase_at;
    int key=ui_animation_key(v,&input,age,now-subtitle_at);
    if(!dirty&&key==last_key)return draw_skip();
    dirty=false;last_key=key;ui_render(v,&input,age,now-subtitle_at);return 0;
}
int32_t tinyrt_stop(void)
{
    clear_initial_edit();clear_secret();assistant_stop();return 0;
}
