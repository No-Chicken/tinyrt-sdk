#include "ui.h"
#include "face.h"
#include "gfx.h"
#include "tinyrt.h"

/* 主画面只有表情，不显示文字；需要文字的设置页统一用 24/36 px 大字。 */
enum { BG=0x000000, WHITE=0xffffff, MUTED=0x8b9196, ACCENT=0x91e7cd, PANEL=0x1d2124,
       DANGER=0xff9a85, GOLD=0xf6c782 };
static tinyrt_sys_info_t layout;

bool ui_layout(void)
{
    return sys_info(&layout,sizeof(layout))==0 && layout.screen_w==466 && layout.screen_h==466
        && layout.safe_w>=320 && layout.safe_h>=320;
}

/* 几何布局，绘制与点击判断共用。 */
enum { ROW_X=83, ROW_W=300, ROW_H=58, ROW1=158, ROW2=224, ROW3=290,
       EXIT_X=138, EXIT_Y=358, EXIT_W=190,
       BTN_Y=306, BTN_H=58, FIELD1=160, FIELD2=226, HINT_Y=288, CONNECT_Y=326 };
static bool inside(int x,int y,int l,int t,int w,int h){return x>=l&&x<l+w&&y>=t&&y<t+h;}

static face_state_t face_for(assistant_phase_t p)
{
    switch(p){
    case ASSISTANT_READY: return FACE_IDLE;
    case ASSISTANT_LISTENING: return FACE_LISTEN;
    case ASSISTANT_THINKING: return FACE_THINK;
    case ASSISTANT_SPEAKING: return FACE_SPEAK;
    case ASSISTANT_RETRY: return FACE_FAULT;
    default: return FACE_WAKE;
    }
}
static bool show_code(const assistant_view_t *v){return v->phase==ASSISTANT_ACTIVATION&&v->activation_code[0];}

bool ui_can_go_back(const assistant_view_t *v,const ui_input_t *a)
{
    return a->screen==SHOW_SETTINGS||a->screen==SHOW_RESET||(a->screen==SHOW_WIFI&&v->phase!=ASSISTANT_WIFI);
}
hit_t ui_hit(const assistant_view_t *v,const ui_input_t *a,int x,int y)
{
    if(ui_can_go_back(v,a)&&inside(x,y,60,88,90,70))return HIT_BACK;
    if(a->screen==SHOW_SETTINGS){
        if(inside(x,y,ROW_X,ROW1,ROW_W,ROW_H))return HIT_ROW1;
        if(inside(x,y,ROW_X,ROW2,ROW_W,ROW_H))return HIT_ROW2;
        if(inside(x,y,ROW_X,ROW3,ROW_W,ROW_H))return HIT_ROW3;
        if(inside(x,y,EXIT_X,EXIT_Y,EXIT_W,BTN_H))return HIT_EXIT;
    }else if(a->screen==SHOW_WIFI){
        if(inside(x,y,ROW_X,FIELD1,ROW_W,ROW_H))return HIT_FIELD1;
        if(inside(x,y,ROW_X,FIELD2,ROW_W,ROW_H))return HIT_FIELD2;
        if(inside(x,y,138,CONNECT_Y,190,BTN_H))return HIT_CONNECT;
    }else if(a->screen==SHOW_RESET){
        if(inside(x,y,83,BTN_Y,145,BTN_H))return HIT_CANCEL;
        if(inside(x,y,238,BTN_Y,145,BTN_H))return HIT_CONFIRM;
    }
    return HIT_NONE;
}

static void back_arrow(void)
{
    g_capsule(112,112,94,128,4,WHITE);
    g_capsule(94,128,112,144,4,WHITE);
}
static void title(const char *s){g_text(133,104,200,48,s,36,1,WHITE);}
static void row(int y,const char *s,unsigned color,bool chevron)
{
    g_round(ROW_X,y,ROW_W,ROW_H,18,PANEL);
    g_text(ROW_X+26,y+12,ROW_W-70,34,s,24,0,color);
    if(chevron){
        g_capsule(ROW_X+ROW_W-36,y+21,ROW_X+ROW_W-28,y+29,3,MUTED);
        g_capsule(ROW_X+ROW_W-28,y+29,ROW_X+ROW_W-36,y+37,3,MUTED);
    }
}
static void button(int x,int y,int w,const char *s,unsigned bg,unsigned fg)
{
    g_round(x,y,w,BTN_H,BTN_H/2,bg);
    g_text(x+8,y+12,w-16,34,s,24,1,fg);
}

static void settings(void)
{
    back_arrow();title("设置");
    row(ROW1,"无线网络",WHITE,true);
    row(ROW2,"重新连接",WHITE,true);
    row(ROW3,"重置绑定",DANGER,true);
    button(EXIT_X,EXIT_Y,EXIT_W,"返回大厅",PANEL,WHITE);
}
static void reset(void)
{
    back_arrow();
    g_text(83,150,300,48,"重置绑定？",36,1,WHITE);
    g_text(83,214,300,34,"清除本机绑定记录",24,1,MUTED);
    button(83,BTN_Y,145,"取消",PANEL,WHITE);
    button(238,BTN_Y,145,"重置",DANGER,BG);
}
static void field(int y,bool selected,const char *placeholder,const char *value,unsigned length,bool secret)
{
    g_round(ROW_X,y,ROW_W,ROW_H,18,selected?ACCENT:PANEL);
    if(selected)g_round(ROW_X+3,y+3,ROW_W-6,ROW_H-6,15,PANEL);
    char shown[64];
    const char *s=placeholder;
    if(length){
        if(secret){
            static const char dot[]="•";
            unsigned n=0;
            for(unsigned i=0;i<length&&i<12&&n+3<sizeof(shown);i++)for(unsigned k=0;k<3;k++)shown[n++]=dot[k];
            shown[n]=0;
        }else{
            unsigned n=0;
            while(n<length&&n<sizeof(shown)-1){shown[n]=value[n];n++;}
            shown[n]=0;
        }
        s=shown;
    }
    g_text(ROW_X+26,y+12,ROW_W-52,34,s,24,0,length?WHITE:MUTED);
}
static void wifi(const assistant_view_t *v,const ui_input_t *a)
{
    if(v->phase!=ASSISTANT_WIFI)back_arrow();
    title("连接 Wi-Fi");
    field(FIELD1,a->field==1,"网络名称",a->ssid,a->ssid_len,false);
    field(FIELD2,a->field==2,a->saved_password?"已保存的密码":"密码",a->password,a->password_len,true);
    /* Input problems first, then why the last attempt did not connect. */
    const char *hint=a->invalid_wifi?"请检查名称和密码":a->editor_missing?"请先在手机上完成配对":
                     v->phase==ASSISTANT_WIFI&&v->error[0]?v->error:0;
    if(hint)g_text(83,HINT_Y,300,32,hint,24,1,GOLD);
    button(138,CONNECT_Y,190,"连接",ACCENT,BG);
}
static void activation(const assistant_view_t *v)
{
    static const uint8_t strokes[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    static const uint8_t seg[][4]={{5,0,26,7},{29,5,7,26},{29,32,7,26},{5,57,26,7},{0,32,7,26},{0,5,7,26},{5,29,26,7}};
    for(unsigned d=0;d<6&&v->activation_code[d];d++){
        int value=v->activation_code[d]-'0';
        if(value<0||value>9)continue;
        int x=102+(int)d*46-(value==1?15:0);
        for(unsigned s=0;s<7;s++)
            if(strokes[value]&(1u<<s))
                g_round(x+seg[s][0],196+seg[s][1],seg[s][2],seg[s][3],3,WHITE);
    }
    g_text(83,292,300,34,"xiaozhi.me 添加设备",24,1,MUTED);
}

static int last_screen=-1;
static uint32_t last_code;
int32_t ui_render(const assistant_view_t *v,const ui_input_t *a,uint32_t age,bool dirty)
{
    int screen=a->screen==SHOW_ASSISTANT?(show_code(v)?100:(int)face_for(v->phase)):(int)a->screen+200;
    bool face=a->screen==SHOW_ASSISTANT&&!show_code(v);
    if(screen!=last_screen)dirty=true;
    last_screen=screen;
    uint32_t code=0;
    for(unsigned i=0;i<6&&v->activation_code[i];i++)code=code*16+(uint32_t)(v->activation_code[i]&15);
    if(code!=last_code)dirty=true;
    last_code=code;
    if(face){
        face_state_t s=face_for(v->phase);
        if(!face_changed(s,age)&&!dirty)return draw_skip();
        g_begin(BG);face_draw(s,age);
        /* The fault face names the cause; it retries by itself or on a tap. */
        if(s==FACE_FAULT&&v->error[0])g_text(53,356,360,34,v->error,24,1,MUTED);
        return g_end();
    }
    if(!dirty)return draw_skip();
    g_begin_text(BG);
    if(a->screen==SHOW_RESET)reset();
    else if(a->screen==SHOW_SETTINGS)settings();
    else if(a->screen==SHOW_WIFI)wifi(v,a);
    else activation(v);
    return g_end();
}
