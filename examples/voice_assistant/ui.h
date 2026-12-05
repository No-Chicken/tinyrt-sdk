#ifndef VOICE_ASSISTANT_UI_H
#define VOICE_ASSISTANT_UI_H
#include <stdbool.h>
#include <stdint.h>
#include "assistant.h"

typedef enum { SHOW_ASSISTANT, SHOW_WIFI, SHOW_SETTINGS, SHOW_RESET } screen_t;
typedef enum { HIT_NONE, HIT_BACK, HIT_ROW1, HIT_ROW2, HIT_ROW3, HIT_FIELD1, HIT_FIELD2,
               HIT_CONNECT, HIT_CANCEL, HIT_CONFIRM, HIT_EXIT } hit_t;

typedef struct {
    screen_t screen;
    int field;
    bool editor_missing, invalid_wifi, saved_password;
    char ssid[33], password[65];
    unsigned ssid_len, password_len;
} ui_input_t;

bool ui_layout(void);
/* 是否有返回入口：配网是首次启动的必经页面时没有。 */
bool ui_can_go_back(const assistant_view_t *v, const ui_input_t *input);
hit_t ui_hit(const assistant_view_t *v, const ui_input_t *input, int x, int y);
/* age 为进入当前助手状态后的毫秒数；dirty 表示界面数据变了。返回 tinyrt_render 的结果。 */
int32_t ui_render(const assistant_view_t *v, const ui_input_t *input, uint32_t age, bool dirty);
#endif
