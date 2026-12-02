#include "face.h"
#include "gfx.h"
#include "tinyrt_libc.h"
#include "tinyrt_gfx.h"

/* Echo-Mate 对话页（Demo4Echo ui_ChatBotPage）的动效时间线，按 320×240 的原始坐标记录，
 * 绘制时以屏幕中心为原点放大 1.4 倍。每条轨道沿用 LVGL 动画的含义：
 * 延迟、时长、起止值、回放延迟与时长、播放次数、缓动曲线；结束后保持终值。 */
enum { EASE_LINEAR, EASE_OUT, EASE_IN_OUT };
enum { P_EYES_X, P_EYES_Y, P_EYES_H, P_INNER_Y, P_EYE_W, P_EYE_H, P_MOUTH_Y, P_MOUTH_BOX_Y,
       P_Q_ROT, P_Q_OPA, P_THINK_ROT, P_THINK_OPA, P_HAND_ROT, P_HAND_OPA, P_COUNT };
typedef struct { uint8_t prop, ease, repeat; uint16_t delay, time; int16_t from, to; uint16_t back_delay, back; } track_t;

static const int16_t base[P_COUNT]={0,-25,80,0,80,80,-40,95,0,0,0,0,-350,0};

static const track_t idle1[]={
    {P_EYES_Y,EASE_IN_OUT,0,0,500,-25,-45,0,0},     {P_EYES_X,EASE_IN_OUT,0,0,500,0,-20,0,0},
    {P_EYES_H,EASE_OUT,2,1000,100,80,10,0,100},      {P_EYES_X,EASE_IN_OUT,0,1500,500,-20,0,0,0},
    {P_EYES_H,EASE_OUT,2,2000,100,80,10,0,100},      {P_EYES_X,EASE_IN_OUT,0,3000,500,0,40,0,0},
    {P_EYES_Y,EASE_IN_OUT,0,3000,500,-45,-5,0,0},    {P_EYES_H,EASE_OUT,2,4000,100,80,10,0,100},
    {P_EYES_X,EASE_IN_OUT,0,5000,500,40,0,0,0},      {P_EYES_Y,EASE_IN_OUT,0,5000,500,-5,-25,0,0},
};
static const track_t idle2[]={
    {P_INNER_Y,EASE_OUT,0,0,500,0,-20,0,0},          {P_INNER_Y,EASE_OUT,0,2500,500,-20,0,0,0},
    {P_EYES_Y,EASE_OUT,0,0,500,-25,-5,0,0},          {P_EYES_Y,EASE_OUT,0,2500,500,-5,-25,0,0},
    {P_THINK_ROT,EASE_IN_OUT,3,0,500,-100,100,0,750},{P_THINK_OPA,EASE_LINEAR,0,0,500,0,255,0,0},
    {P_THINK_OPA,EASE_LINEAR,0,3000,500,255,0,0,0},
};
static const track_t listen[]={
    {P_EYE_W,EASE_OUT,0,0,100,80,50,0,0},            {P_Q_OPA,EASE_LINEAR,0,0,500,0,255,0,0},
    {P_Q_ROT,EASE_IN_OUT,4,0,500,-100,100,0,750},    {P_EYE_W,EASE_OUT,1,1000,100,50,80,0,100},
    {P_EYE_H,EASE_OUT,1,1000,100,80,10,0,100},       {P_EYE_W,EASE_OUT,1,2000,100,50,80,0,100},
    {P_EYE_H,EASE_OUT,1,2000,100,80,10,0,100},       {P_Q_OPA,EASE_LINEAR,0,3500,500,255,0,0,0},
    {P_EYE_W,EASE_OUT,0,3000,100,50,80,0,0},
};
static const track_t think[]={
    {P_HAND_OPA,EASE_LINEAR,0,0,500,0,255,0,0},      {P_HAND_ROT,EASE_IN_OUT,2,0,500,-250,-150,0,750},
    {P_Q_OPA,EASE_LINEAR,0,1500,500,255,0,0,0},      {P_HAND_OPA,EASE_LINEAR,0,1500,500,255,0,0,0},
    {P_EYE_W,EASE_OUT,0,0,100,80,50,0,0},            {P_Q_OPA,EASE_LINEAR,0,0,500,0,255,0,0},
    {P_Q_ROT,EASE_IN_OUT,4,0,500,-100,100,0,750},    {P_EYE_W,EASE_OUT,1,1000,100,50,80,0,100},
    {P_EYE_H,EASE_OUT,1,1000,100,80,10,0,100},       {P_EYE_W,EASE_OUT,1,2000,100,50,80,0,100},
    {P_EYE_H,EASE_OUT,1,2000,100,80,10,0,100},
};
static const track_t speak[]={
    {P_MOUTH_Y,EASE_OUT,6,0,150,-40,-50,0,150},      {P_MOUTH_BOX_Y,EASE_OUT,6,0,150,95,105,0,150},
    {P_EYES_H,EASE_IN_OUT,1,500,200,80,10,0,200},    {P_EYES_H,EASE_IN_OUT,1,2000,200,80,10,0,200},
    {P_MOUTH_Y,EASE_OUT,4,1500,150,-40,-50,0,150},   {P_MOUTH_BOX_Y,EASE_OUT,4,1500,150,95,105,0,150},
};
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))

/* LVGL 的 lv_cubic_bezier：ease_out = (0,0,0.58,1)，ease_in_out = (0.42,0,0.58,1)。t、返回值均为 0..1024。 */
static int bezier(int t,int x1,int x2)
{
    int lo=0,hi=1024;
    for(int i=0;i<12;i++){
        int u=(lo+hi)/2,v=1024-u;
        int64_t x=(int64_t)3*v*v*u*x1/1024/1024/1024+(int64_t)3*v*u*u*x2/1024/1024/1024+(int64_t)u*u*u/1024/1024;
        if(x<t)lo=u;else hi=u;
    }
    int u=(lo+hi)/2,v=1024-u;
    return (int)((int64_t)3*v*u*u/1024/1024+(int64_t)u*u*u/1024/1024);
}
static int ease(int kind,int t)
{
    if(kind==EASE_OUT)return bezier(t,0,594);
    if(kind==EASE_IN_OUT)return bezier(t,430,594);
    return t;
}
static int lerp(int a,int b,int k){return a+(b-a)*k/1024;}
static int track_end(const track_t *k)
{
    int cycle=k->time+k->back_delay+k->back;
    return k->delay+cycle*(k->repeat?k->repeat:1);
}
static int track_value(const track_t *k,int t)
{
    int local=t-k->delay,cycle=k->time+k->back_delay+k->back,plays=k->repeat?k->repeat:1;
    if(local>=cycle*plays)return k->back?k->from:k->to;
    local%=cycle;
    if(local<k->time)return lerp(k->from,k->to,ease(k->ease,local*1024/k->time));
    if(local<k->time+k->back_delay)return k->to;
    return lerp(k->to,k->from,ease(k->ease,(local-k->time-k->back_delay)*1024/k->back));
}
static void evaluate(const track_t *tracks,unsigned n,int t,int out[P_COUNT])
{
    int started[P_COUNT];
    for(int p=0;p<P_COUNT;p++){out[p]=base[p];started[p]=-1;}
    for(unsigned i=0;i<n;i++){
        const track_t *k=&tracks[i];
        if(t>=k->delay&&k->delay>=started[k->prop]){started[k->prop]=k->delay;out[k->prop]=track_value(k,t);}
    }
}
/* Echo 每 250 ms 检查一次动画是否结束，然后从头播放；周期取完成时刻向上取整。 */
static int loop_period(const track_t *tracks,unsigned n,int done)
{
    (void)tracks;(void)n;
    return (done+249)/250*250;
}
static int last_end(const track_t *tracks,unsigned n,int prop_a,int prop_b)
{
    int end=0;
    for(unsigned i=0;i<n;i++)
        if((tracks[i].prop==prop_a||tracks[i].prop==prop_b)&&track_end(&tracks[i])>end)end=track_end(&tracks[i]);
    return end;
}

typedef struct { int state, mouth, glow; int v[P_COUNT]; } pose_t;
static pose_t pose_for(face_state_t s,uint32_t t)
{
    pose_t p={.state=(int)s};
    int ms=(int)(t%3600000u);
    if(s==FACE_IDLE){
        int one=loop_period(idle1,COUNT(idle1),last_end(idle1,COUNT(idle1),P_EYES_X,P_EYES_Y));
        int two=loop_period(idle2,COUNT(idle2),last_end(idle2,COUNT(idle2),P_THINK_OPA,P_THINK_OPA));
        int c=ms%(one+two);
        if(c<one)evaluate(idle1,COUNT(idle1),c,p.v);else evaluate(idle2,COUNT(idle2),c-one,p.v);
    }else if(s==FACE_LISTEN){
        int period=loop_period(listen,COUNT(listen),3100);
        evaluate(listen,COUNT(listen),ms%period,p.v);
    }else if(s==FACE_THINK){
        int period=loop_period(think,COUNT(think),2200);
        evaluate(think,COUNT(think),ms%period,p.v);
    }else if(s==FACE_SPEAK){
        int period=loop_period(speak,COUNT(speak),last_end(speak,COUNT(speak),P_MOUTH_Y,P_MOUTH_Y));
        evaluate(speak,COUNT(speak),ms%period,p.v);p.mouth=true;
    }else{
        for(int i=0;i<P_COUNT;i++)p.v[i]=base[i];
        if(s==FACE_FAULT)p.v[P_EYES_H]=10;
        /* 启动：Echo 只显示静止双眼；这里不显示文字，改为 1.6 s 呼吸亮度。 */
        else p.glow=90+(int)((60*(65536+tr_sin_turn((uint16_t)(ms%1600*65536/1600))))>>17);
    }
    return p;
}

/* Echo 坐标（以屏幕中心为原点）→ 466 圆屏像素。 */
#define CX 233
#define CY 233
static int X(int x){return CX+(x*14+(x<0?-5:5))/10;}
static int Y(int y){return CY+(y*14+(y<0?-5:5))/10;}
static int S(int n){return (n*14+5)/10;}

/* 问号、思考云与手势来自 icons 目录下的 SVG，由 make_icons.py 预先按角度渲染为 INDEX8 帧，
 * 随包存于 icons.bin，依次为：手 100×100（-25°..-15°）、云 100×100（-10°..10°）、
 * 问号 64×96（-10°..10°），每 2° 一帧。索引 1..15 为覆盖度；8 个调色板对应 8 级不透明度，
 * 背景为黑色，按灰度近似淡入淡出。 */
typedef struct { int w,h,first,frames; } icon_t;
enum { ICON_STEP=20, OPACITY_LEVELS=8 };
static const icon_t icons[]={{100,100,-250,6},{100,100,-100,11},{64,96,-100,11}};
enum { ICON_HAND, ICON_THINK, ICON_QUESTION };
static unsigned first_tex(int icon)
{
    unsigned k=0;
    for(int i=0;i<icon;i++)k+=(unsigned)icons[i].frames;
    return k;
}
bool face_init(void)
{
    uint32_t offset=0;unsigned tex=0;
    for(unsigned i=0;i<sizeof(icons)/sizeof(icons[0]);i++){
        uint32_t bytes=(uint32_t)(icons[i].w*icons[i].h);
        for(int k=0;k<icons[i].frames;k++,tex++,offset+=bytes)
            if(gfx_tex_upload(tex,TINYRT_GFX_INDEX8,(uint32_t)icons[i].w,(uint32_t)icons[i].h,
                              (const void *)(uintptr_t)offset,bytes,TINYRT_GFX_FROM_ASSET))return false;
    }
    for(unsigned level=1;level<=OPACITY_LEVELS;level++){
        uint16_t pal[16];
        for(unsigned i=0;i<16;i++){
            unsigned g=i*255*level/(15*OPACITY_LEVELS);
            pal[i]=(uint16_t)(((g>>3)<<11)|((g>>2)<<5)|(g>>3));
        }
        if(gfx_pal_upload(level-1,0,16,pal))return false;
    }
    return true;
}
/* (x,y) 为图标中心的 Echo 坐标，angle 单位 0.1°（与 LVGL 一致），取最接近的预渲染帧。 */
static void icon(int id,int x,int y,int angle,int opacity)
{
    if(opacity<=0)return;
    const icon_t *c=&icons[id];
    int k=angle<c->first?0:(angle-c->first+ICON_STEP/2)/ICON_STEP;
    if(k>=c->frames)k=c->frames-1;
    int level=(opacity*OPACITY_LEVELS+127)/255;
    if(level<1)level=1;
    g_sprite(X(x)-c->w/2,Y(y)-c->h/2,c->w,c->h,first_tex(id)+(unsigned)k,(unsigned)level-1);
}

/* 父容器裁剪：眼睛只在眼睛面板与内层面板的交集里可见；嘴只在嘴面板里可见。 */
static void eyes(const int *v,unsigned color)
{
    int panel_x=v[P_EYES_X],panel_y=v[P_EYES_Y],panel_h=v[P_EYES_H];
    int top=Y(panel_y-panel_h/2),bottom=Y(panel_y+(panel_h-panel_h/2));
    int inner=panel_y+v[P_INNER_Y];
    int inner_top=Y(inner-40),inner_bottom=Y(inner+40);
    if(inner_top>top)top=inner_top;
    if(inner_bottom<bottom)bottom=inner_bottom;
    if(bottom<=top)return;
    g_clip(X(panel_x-105),top,S(210),bottom-top);
    int w=S(v[P_EYE_W]),h=S(v[P_EYE_H]);
    for(int side=-1;side<=1;side+=2){
        int cx=X(panel_x+side*60),cy=Y(inner);
        g_round(cx-w/2,cy-h/2,w,h,80,color);
    }
    g_unclip();
}
static void mouth(const int *v)
{
    int box=v[P_MOUTH_BOX_Y];
    g_clip(X(-40),Y(box-40),S(80),S(80));
    int cy=Y(box+v[P_MOUTH_Y]);
    g_disc(CX,cy,S(30),0xffffff);
    g_unclip();
}

static pose_t last;
static bool drawn;
bool face_changed(face_state_t s,uint32_t t)
{
    pose_t p=pose_for(s,t);
    bool changed=!drawn||tr_memcmp(&p,&last,sizeof(p));
    last=p;drawn=true;
    return changed;
}
void face_draw(face_state_t s,uint32_t t)
{
    pose_t p=pose_for(s,t);
    last=p;drawn=true;
    int *v=p.v;
    unsigned color=s==FACE_WAKE?g_gray(p.glow):s==FACE_FAULT?0x5a6066:0xffffff;
    eyes(v,color);
    if(p.mouth)mouth(v);
    icon(ICON_QUESTION,100,-80,v[P_Q_ROT],v[P_Q_OPA]);
    icon(ICON_THINK,96,-80,v[P_THINK_ROT],v[P_THINK_OPA]);
    /* 手势比 Echo 原位置（0,55）略低，避免贴近眼睛。 */
    icon(ICON_HAND,0,70,v[P_HAND_ROT],v[P_HAND_OPA]);
    if(s==FACE_FAULT)g_disc(CX,Y(70),S(5),0xf6c782);
}
