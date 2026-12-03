#ifndef VOICE_ASSISTANT_ASSISTANT_H
#define VOICE_ASSISTANT_ASSISTANT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    ASSISTANT_WIFI, ASSISTANT_CONNECTING, ASSISTANT_ACTIVATION, ASSISTANT_READY,
    ASSISTANT_LISTENING, ASSISTANT_THINKING, ASSISTANT_SPEAKING, ASSISTANT_RETRY
} assistant_phase_t;

typedef struct {
    assistant_phase_t phase;
    uint32_t revision;
    char activation_code[7];
    char subtitle[256];
    char emotion[32];
    char error[96];
    bool subtitle_is_user;
} assistant_view_t;

const assistant_view_t *assistant_view(void);
void assistant_init(void);
void assistant_tick(uint32_t now);
void assistant_hold(bool pressed);
int32_t assistant_configure(const char *ssid,uint32_t ssid_len,const char *password,uint32_t password_len);
void assistant_retry(void);
void assistant_reset(void);
void assistant_stop(void);
/* Whether this SSID is saved with a password that an empty field keeps. */
bool assistant_wifi_saved(const char *ssid,uint32_t ssid_len);
/* Last network tried this run (with its password), else the saved SSID only. Returns the SSID length. */
uint32_t assistant_wifi_prefill(char ssid[33],char password[65],uint32_t *password_len);

#endif
