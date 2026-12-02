#ifndef VOICE_ASSISTANT_FACE_H
#define VOICE_ASSISTANT_FACE_H
#include <stdbool.h>
#include <stdint.h>

/* 与 Echo-Mate 对话页一致的四个状态，另加启动与故障两种静态画面。 */
typedef enum { FACE_IDLE, FACE_LISTEN, FACE_THINK, FACE_SPEAK, FACE_WAKE, FACE_FAULT } face_state_t;

/* 上传图标纹理与调色板，在 tinyrt_init 中调用一次。 */
bool face_init(void);
/* t 为进入该状态后的毫秒数。返回 false 表示与上一帧相同，可 draw_skip。 */
bool face_changed(face_state_t state, uint32_t t);
/* 追加整张脸的 raster 记录（调用方负责 g_begin / g_end）。 */
void face_draw(face_state_t state, uint32_t t);
#endif
