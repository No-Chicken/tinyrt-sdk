#include "ui.h"
#include "tinyrt.h"
#include <stdint.h>

enum { INK=0x10171c, WHITE=0xf4f7f2, MINT=0x91e7cd, MUTED=0xa9b8bb,
       PANEL=0x202d33, EDGE=0x35464a, GOLD=0xf6c782, DANGER=0xffac99 };
static unsigned len(const char *s){unsigned n=0;while(s[n])++n;return n;}
static bool eq(const char *s,const char *t){while(*s&&*s==*t){++s;++t;}return *s==*t;}
static tinyrt_sys_info_t layout;
bool ui_layout(void)
{
    return sys_info(&layout,sizeof(layout))==0 && layout.screen_w==466 && layout.screen_h==466
        && layout.safe_w>=320 && layout.safe_h>=320;
}
static void within_safe(int *start,int *size,unsigned origin,unsigned span)
{
    int end=*start+*size;
    if(*start<(int)origin)*start=(int)origin;
    if(end>(int)(origin+span))end=(int)(origin+span);
    *size=end-*start;
}
static void box(int x,int y,int w,int h,int r,unsigned c)
{
    within_safe(&x,&w,layout.safe_x,layout.safe_w);
    within_safe(&y,&h,layout.safe_y,layout.safe_h);
    if(w<=0||h<=0)return;
    if(r>w/2)r=w/2;
    if(r>h/2)r=h/2;
    draw_round_rect(x,y,w,h,r,c);
}
static void text(int x,int y,int w,int h,const char *s,unsigned color,int size,int align)
{
    within_safe(&x,&w,layout.safe_x,layout.safe_w);
    within_safe(&y,&h,layout.safe_y,layout.safe_h);
    if(w<=0||h<=0)return;
    unsigned n=len(s);if(n)draw_text_box(x,y,w,h,s,n,color,size,align);
}
static void center(int y,int w,int h,const char *s,unsigned c){text((466-w)/2,y,w,h,s,c,18,1);}
static void pill(int x,int y,int w,int h,const char *s,unsigned bg,unsigned fg)
{
    box(x,y,w,h,h/2,bg);text(x+8,y+(h-30)/2,w-16,30,s,fg,18,1);
}
static void dots(int x,int y){for(int i=0;i<3;i++)box(x+10*i,y,6,6,3,MUTED);}
static void back_icon(void)
{
    for(int i=0;i<4;i++){
        box(90+i*2,131-i*2,4,4,2,MINT);
        box(90+i*2,131+i*2,4,4,2,MINT);
    }
    box(92,131,15,4,2,MINT);
}
static int curve(unsigned x,unsigned max)
{
    int t=(int)(x*256/max);
    return t*t*(768-2*t)/65536;
}
static int wave(unsigned t,unsigned period)
{
    t%=period;unsigned half=period/2;
    return t<half?curve(t,half):256-curve(t-half,period-half);
}
static int blink(unsigned t)
{
    t%=4400;
    if(t<3400||t>=3670)return 256;
    if(t<3505)return 256-curve(t-3400,105);
    if(t<3540)return 0;
    return curve(t-3540,130);
}
static bool happy(const char *s)
{
    return eq(s,"happy")||eq(s,"laughing")||eq(s,"funny")||eq(s,"loving")||eq(s,"confident");
}
static bool sleepy(const char *s){return eq(s,"sleepy")||eq(s,"relaxed")||eq(s,"sad")||eq(s,"crying");}
static void eyes(const assistant_view_t *v,unsigned age)
{
    int dx=0,dy=0,w=66,h=74,left=0,right=0;
    int openness=blink(age);
    if(v->phase==ASSISTANT_LISTENING){w=60;h=78;dy=-4;dx=2;}
    else if(v->phase==ASSISTANT_THINKING||v->phase==ASSISTANT_CONNECTING){
        dx=(wave(age,2300)*19)/256-9;dy=-8;left=6;right=-2;
    }else if(v->phase==ASSISTANT_SPEAKING){dy=wave(age,670)*5/256-2;}
    else if(v->phase==ASSISTANT_RETRY){h=36;dy=6;}
    else {unsigned cycle=age%6600;if(cycle>900&&cycle<2600)dx=wave(cycle-900,1700)*13/256;}
    if(eq(v->emotion,"surprised")||eq(v->emotion,"shocked")){w=58;h=87;}
    if(eq(v->emotion,"confused")){left=-9;right=7;}
    bool smile=happy(v->emotion), low=sleepy(v->emotion);
    if(smile)h=49;if(low)h=35;
    h=9+(h-9)*openness/256;
    for(int i=0;i<2;i++){
        int cx=233+(i?65:-65)+dx,cy=190+dy+(i?right:left);
        box(cx-w/2,cy-h/2,w,h,w/2,WHITE);
        if(smile&&h>24)box(cx-w/2-1,cy+1,w+2,h,w/2,INK);
        if(eq(v->emotion,"angry")&&h>25)box(cx-w/2-1,cy-h/2-7+(i?4:0),w+2,19,6,INK);
    }
}
static void phase_tag(const char *s,unsigned c)
{
    unsigned w=18+len(s)/3*18;int x=(466-(int)w)/2;
    box(x,79,7,7,3,c);text(x+15,69,w,28,s,c,18,0);
}
static void eye_mark(void)
{
    box(214,70,14,20,7,MINT);box(238,70,14,20,7,MINT);
}
static void wifi(const assistant_view_t *v,const ui_input_t *a)
{
    eye_mark();if(v->phase!=ASSISTANT_WIFI)back_icon();
    center(103,234,30,"连接 Wi-Fi",WHITE);
    center(136,350,27,a->editor_missing?"请先在设备设置中配对手机":"点输入框，在配对的编辑端填写",MUTED);
    for(int f=1;f<=2;f++){
        int y=f==1?174:239;bool selected=a->field==f;
        box(75,y,316,51,16,selected?MINT:EDGE);box(77,y+2,312,47,14,PANEL);
        const char *value=f==1&&a->ssid_len?a->ssid:f==2&&a->password_len?"••••••":f==1?"Wi-Fi 名称":"密码";
        text(94,y+10,255,30,value,(f==1?a->ssid_len:a->password_len)||selected?WHITE:MUTED,18,0);
        if(selected)box(358,y+19,3,14,1,MINT);
    }
    if(a->invalid_wifi)center(299,350,28,"请检查网络名称和密码",GOLD);
    pill(140,335,186,46,"连接",MINT,INK);
}
static void settings(void)
{
    eye_mark();back_icon();center(118,190,36,"连接设置",WHITE);
    const char *s[]={"无线网络","重新连接","重置绑定"};
    for(int i=0;i<3;i++){
        int y=177+i*64;box(79,y,308,50,16,PANEL);text(103,y+10,230,30,s[i],i==2?DANGER:WHITE,18,0);
        text(327,y+9,36,30,">",MUTED,18,1);
    }
}
static void reset(void)
{
    eye_mark();center(123,285,32,"重置设备身份？",WHITE);
    center(185,310,30,"清除本机的小智授权和设备编号。",MUTED);
    center(223,310,30,"下次连接时将重新向服务申请授权。",MUTED);
    pill(88,291,134,48,"取消",PANEL,WHITE);pill(244,291,134,48,"重置",DANGER,INK);
}
static void activation(const assistant_view_t *v)
{
    static const uint8_t strokes[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    static const uint8_t segments[][4]={{4,0,21,6},{24,4,6,20},{24,25,6,20},
        {4,43,21,6},{0,25,6,20},{0,4,6,20},{4,21,21,6}};
    phase_tag("等待绑定",GOLD);dots(344,97);
    if(!v->activation_code[0]){
        center(213,322,38,"正在等待服务确认",WHITE);
        return;
    }
    center(137,300,35,"设备激活码",WHITE);
    for(unsigned digit=0;digit<6 && v->activation_code[digit];digit++){
        int value=v->activation_code[digit]-'0';
        if(value<0||value>9)continue;
        for(unsigned segment=0;segment<7;segment++){
            if(!(strokes[value]&(1u<<segment)))continue;
            const uint8_t *s=segments[segment];
            box(113+(int)digit*42+s[0],196+s[1],s[2],s[3],3,WHITE);
        }
    }
    center(281,348,30,"打开 xiaozhi.me 控制台",MUTED);
    center(316,340,34,"在「添加设备」中输入上方六位码",MUTED);
}
static unsigned page_end(const char *s,unsigned start)
{
    unsigned i=start,units=0;
    while(s[i]){
        unsigned char c=(unsigned char)s[i];
        unsigned n=c<128?1:(c<224?2:(c<240?3:4));
        unsigned cost=c=='\n'?30:c<128?1:2;
        if(i>start&&units+cost>76)break;
        for(unsigned j=1;j<n;j++)if(!s[i+j])return i;
        i+=n;units+=cost;
    }
    return i;
}
static unsigned subtitle_page(const char *s,unsigned age,char *out)
{
    unsigned starts[16]={0},end=0,pages=0;
    while(s[end]&&pages<15){
        unsigned next=page_end(s,end);if(next<=end)break;
        starts[pages++]=end;end=next;
    }
    if(!pages){out[0]=0;return 0;}
    starts[pages]=end;
    unsigned page=(age/3600)%pages,n=starts[page+1]-starts[page];
    for(unsigned i=0;i<n;i++)out[i]=s[starts[page]+i];
    out[n]=0;
    return page;
}
int ui_animation_key(const assistant_view_t *v,const ui_input_t *a,uint32_t age,uint32_t subtitle_age)
{
    if(a->screen!=SHOW_ASSISTANT || v->phase==ASSISTANT_ACTIVATION)return 0;
    unsigned t=age%4400;
    bool moving=t>=3400&&t<3670;
    if(v->phase==ASSISTANT_READY) {unsigned g=age%6600;moving|=g>900&&g<2600;}
    else if(v->phase==ASSISTANT_SPEAKING||v->phase==ASSISTANT_THINKING||v->phase==ASSISTANT_CONNECTING) moving=true;
    int page=0;
    if(v->subtitle[0] && v->subtitle[page_end(v->subtitle,0)])page=(int)(subtitle_age/3600%16);
    return (moving?1+(int)((age/33)%60000):0)+65536*page;
}
void ui_render(const assistant_view_t *v,const ui_input_t *a,uint32_t age,uint32_t subtitle_age)
{
    draw_clear(INK);
    if(a->screen==SHOW_RESET){reset();return;}
    if(a->screen==SHOW_SETTINGS){settings();return;}
    if(a->screen==SHOW_WIFI){wifi(v,a);return;}
    if(v->phase==ASSISTANT_ACTIVATION){activation(v);return;}
    const char *state=v->phase==ASSISTANT_LISTENING?"正在听":v->phase==ASSISTANT_THINKING?"思考中":
        v->phase==ASSISTANT_SPEAKING?"正在说":v->phase==ASSISTANT_CONNECTING?"连接中":
        v->phase==ASSISTANT_RETRY?"连接中断":"小智";
    phase_tag(state,v->phase==ASSISTANT_RETRY?GOLD:MINT);dots(344,97);eyes(v,age);
    if(v->phase==ASSISTANT_RETRY){
        text(76,266,314,60,v->error[0]?v->error:"暂时无法连接服务",MUTED,18,1|TINYRT_TEXT_WRAP);
        pill(143,332,180,47,"重新连接",MINT,INK);return;
    }
    if(v->error[0] && v->phase==ASSISTANT_READY){
        text(76,266,314,60,v->error,GOLD,18,1|TINYRT_TEXT_WRAP);
    }else if(v->subtitle[0] && (v->phase==ASSISTANT_READY||v->phase==ASSISTANT_THINKING||v->phase==ASSISTANT_SPEAKING)){
        char page[256];subtitle_page(v->subtitle,subtitle_age,page);
        center(239,160,24,v->subtitle_is_user?"你":"小智",MINT);
        text(76,266,314,72,page,WHITE,18,1|TINYRT_TEXT_WRAP);
    }
    if(v->phase==ASSISTANT_READY||v->phase==ASSISTANT_LISTENING)
        pill(148,342,170,42,v->phase==ASSISTANT_READY?"按住说话":"松开发送",v->phase==ASSISTANT_READY?PANEL:MINT,v->phase==ASSISTANT_READY?WHITE:INK);
}
