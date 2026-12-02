#ifndef VOICE_ASSISTANT_JSON_H
#define VOICE_ASSISTANT_JSON_H

#include <stdbool.h>
#include <stdint.h>

/* 一个网络报文对应一份只读视图，令牌在下次解析时失效。 */
typedef struct { const char *p; uint32_t n; } json_value_t;
bool json_parse(const char *data, uint32_t size);
json_value_t json_root(void);
json_value_t json_get(json_value_t object, const char *key);
bool json_is(json_value_t value, const char *text);
bool json_string(json_value_t value, char *out, uint32_t cap, bool truncate);
bool json_int(json_value_t value, int32_t *number);

typedef struct { char *data; uint32_t len, cap; bool ok; } writer_t;
writer_t writer(char *buffer,uint32_t capacity);
void append_n(writer_t *w,const char *s,uint32_t n);
void append(writer_t *w,const char *s);
void append_number(writer_t *w,int32_t n);
void append_string(writer_t *w,const char *s);
uint32_t str_size(const char *s);

#endif
