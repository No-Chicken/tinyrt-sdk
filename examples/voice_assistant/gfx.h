#ifndef VOICE_ASSISTANT_GFX_H
#define VOICE_ASSISTANT_GFX_H
#include <stdint.h>

/* 一帧绘制。g_begin 走 raster 记录（支持裁剪与圆弧，用于表情）；g_begin_text 走普通绘制命令
 * （用于带文字的页面，字形与桌面预览一致）。颜色为 0xRRGGBB。 */
void g_begin(unsigned rgb);
void g_begin_text(unsigned rgb);
void g_rect(int x,int y,int w,int h,unsigned rgb);
void g_round(int x,int y,int w,int h,int r,unsigned rgb);
void g_disc(int cx,int cy,int r,unsigned rgb);
void g_capsule(int x0,int y0,int x1,int y1,int r,unsigned rgb);
void g_arc(int cx,int cy,int r,int thickness,int start,int end,unsigned rgb);
void g_clip(int x,int y,int w,int h);
void g_unclip(void);
/* 整张 INDEX8 纹理，索引 0 透明，颜色取自 pal 号调色板。 */
void g_sprite(int x,int y,int w,int h,unsigned tex,unsigned pal);
/* 单行文字，≤63 字节，font_px 为 24 或 36，align 0 左 1 中 2 右。 */
void g_text(int x,int y,int w,int h,const char *s,int font_px,int align,unsigned rgb);
int g_end(void);
unsigned g_gray(int level);
#endif
