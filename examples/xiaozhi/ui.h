#ifndef XIAOZHI_UI_H
#define XIAOZHI_UI_H
#include <stdbool.h>
#include <stdint.h>
#include "assistant.h"

typedef enum { SHOW_ASSISTANT, SHOW_WIFI, SHOW_SETTINGS, SHOW_RESET } screen_t;

typedef struct {
    screen_t screen;
    int field;
    bool editor_missing, invalid_wifi;
    char ssid[33], password[65];
    unsigned ssid_len, password_len;
} ui_input_t;

bool ui_layout(void);
void ui_render(const assistant_view_t *v, const ui_input_t *input, uint32_t age, uint32_t subtitle_age);
int ui_animation_key(const assistant_view_t *v, const ui_input_t *input, uint32_t age, uint32_t subtitle_age);
#endif
