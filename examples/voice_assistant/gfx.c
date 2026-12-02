#include "gfx.h"
#include "tinyrt.h"
#include "tinyrt_gfx.h"
#include <stdbool.h>

static uint32_t words[TINYRT_GFX_MAX_SUBMIT/4];
static unsigned used;
static bool ok, immediate;

static uint32_t rgb565(unsigned c)
{
    return ((c>>8)&0xf800)|((c>>5)&0x07e0)|((c>>3)&0x001f);
}
static void push(const uint32_t *w,unsigned n)
{
    if(!ok||used+n>sizeof(words)/4){ok=false;return;}
    for(unsigned i=0;i<n;i++)words[used+i]=w[i];
    used+=n;
}
static uint32_t head(unsigned op,unsigned bytes){return op|(uint32_t)bytes<<16;}
unsigned g_gray(int level)
{
    if(level<0)level=0;
    if(level>255)level=255;
    return (unsigned)level*0x010101u;
}
void g_begin_text(unsigned rgb)
{
    immediate=true;ok=true;
    draw_clear(rgb);
}
void g_begin(unsigned rgb)
{
    immediate=false;used=0;ok=true;
    uint32_t w[]={head(TINYRT_GFX_CLEAR,8),rgb565(rgb)};
    push(w,2);
}
void g_rect(int x,int y,int w,int h,unsigned rgb)
{
    if(w<=0||h<=0)return;
    if(immediate){draw_rect(x,y,w,h,rgb);return;}
    uint32_t r[]={head(TINYRT_GFX_RECT,28),(uint32_t)x,(uint32_t)y,(uint32_t)w,(uint32_t)h,rgb565(rgb),255};
    push(r,7);
}
void g_round(int x,int y,int w,int h,int r,unsigned rgb)
{
    if(w<=0||h<=0)return;
    if(r>w/2)r=w/2;
    if(r>h/2)r=h/2;
    if(r<0)r=0;
    if(immediate){draw_round_rect(x,y,w,h,r,rgb);return;}
    uint32_t q[]={head(TINYRT_GFX_ROUND_RECT,28),(uint32_t)x,(uint32_t)y,(uint32_t)w,(uint32_t)h,(uint32_t)r,rgb565(rgb)};
    push(q,7);
}
void g_disc(int cx,int cy,int r,unsigned rgb){if(r>0)g_round(cx-r,cy-r,2*r,2*r,r,rgb);}
/* 沿线段排列圆点，得到任意角度的圆头粗线。 */
void g_capsule(int x0,int y0,int x1,int y1,int r,unsigned rgb)
{
    int dx=x1-x0,dy=y1-y0,adx=dx<0?-dx:dx,ady=dy<0?-dy:dy;
    int len=adx>ady?adx:ady,step=r/2>1?r/2:1,n=len/step+1;
    for(int i=0;i<=n;i++)g_disc(x0+dx*i/n,y0+dy*i/n,r,rgb);
}
void g_arc(int cx,int cy,int r,int thickness,int start,int end,unsigned rgb)
{
    if(r<=0||thickness<=0)return;
    if(thickness>r)thickness=r;
    while(start<0){start+=360;end+=360;}
    while(start>=360){start-=360;end-=360;}
    if(end<=start)return;
    if(end>360){g_arc(cx,cy,r,thickness,0,end-360,rgb);end=360;}
    uint32_t a[]={head(TINYRT_GFX_ARC,32),(uint32_t)cx,(uint32_t)cy,(uint32_t)r,(uint32_t)thickness,
                  (uint32_t)start,(uint32_t)end,rgb565(rgb)};
    push(a,8);
}
void g_clip(int x,int y,int w,int h)
{
    if(w<1)w=1;
    if(h<1)h=1;
    uint32_t c[]={head(TINYRT_GFX_CLIP,20),(uint32_t)x,(uint32_t)y,(uint32_t)w,(uint32_t)h};
    push(c,5);
}
void g_unclip(void)
{
    uint32_t c[]={head(TINYRT_GFX_CLIP,20),0,0,0,0};
    push(c,5);
}
void g_text(int x,int y,int w,int h,const char *s,int font_px,int align,unsigned rgb)
{
    unsigned n=0;
    while(s[n]&&n<63)++n;
    if(!n)return;
    if(immediate){draw_text_box(x,y,w,h,s,n,rgb,font_px,align);return;}
    uint32_t t[9+16]={head(TINYRT_GFX_TEXT,36+((n+3)&~3u)),(uint32_t)x,(uint32_t)y,(uint32_t)w,(uint32_t)h,
                      (uint32_t)font_px,(uint32_t)align,rgb565(rgb),n};
    uint8_t *bytes=(uint8_t *)&t[9];
    for(unsigned i=0;i<((n+3)&~3u);i++)bytes[i]=i<n?(uint8_t)s[i]:0;
    push(t,9+(n+3)/4);
}
void g_sprite(int x,int y,int w,int h,unsigned tex,unsigned pal)
{
    if(immediate)return;
    uint32_t s[]={head(TINYRT_GFX_SPRITE,52),(uint32_t)x,(uint32_t)y,(uint32_t)w,(uint32_t)h,tex,0,0,
                  (uint32_t)w,(uint32_t)h,TINYRT_GFX_TRANSPARENT,pal,0};
    push(s,13);
}
int g_end(void)
{
    if(immediate)return 0;
    if(!ok||gfx_begin(0))return -1;
    if(gfx_submit(words,used*4))return -1;
    return gfx_end();
}
