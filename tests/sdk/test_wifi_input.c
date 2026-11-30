#include <assert.h>
#include <string.h>
#include "../../templates/wifi_input/main.c"

static int opens, closes, configures, gets, state, unbound, read_result=-3;
static unsigned ms;
static const char *field_text;

uint32_t now_ms(void) { return ms; }
int32_t clock_interval(int32_t interval) { assert(interval==1000); return 0; }
int32_t link_open(uint32_t flags) {
    assert(flags==TINYRT_LINK_BLE);
    opens++;
    if (unbound) return -2;
    state=1;
    return 0;
}
int32_t link_close(void) { closes++; return 0; } /* Closure becomes visible on a later tick. */
int32_t link_status(void) { return state; }
int32_t text_prompt(uint32_t f,uint32_t flags,uint32_t max,const char *label,uint32_t n) {
    assert(f<2 && flags==f && max==(f?64u:32u) && label && n); return 0;
}
int32_t text_read(void *dst,uint32_t cap) {
    size_t n=strlen(field_text); assert(n<=cap); memcpy(dst,field_text,n); return (int)n;
}
int32_t wifi_configure(const char *s,uint32_t n,const char *p,uint32_t m) {
    if (!n && !m) return 0;
    assert(s && n==3 && p); configures++; return m==8?0:-1;
}
int32_t https_get(const char *url,uint32_t n) {
    (void)url; (void)n; assert(state==0); gets++; return 0;
}
int32_t https_read(void *dst,uint32_t cap) { (void)dst; (void)cap; return read_result; }
int32_t draw_clear(uint32_t color) { (void)color; return 0; }
int32_t draw_text_box(int32_t x,int32_t y,int32_t w,int32_t h,const char *s,uint32_t len,
                      uint32_t color,int32_t px,int32_t align) {
    (void)x;(void)y;(void)w;(void)h;(void)s;(void)len;(void)color;(void)px;(void)align; return 0;
}
static void tick(unsigned elapsed) { ms+=elapsed; tinyrt_event(2,0,0,0); }
static void field(int id,int via,const char *value) {
    field_text=value; tinyrt_event(TINYRT_EV_TEXT,id,(int)strlen(value),via);
}
static void closed(void) { state=0; tinyrt_event(TINYRT_EV_LINK,0,0,0); }
static void password_cleared(void) {
    for (unsigned i=0;i<sizeof(password);i++) assert(!password[i]);
}

int main(int argc,char **argv) {
    assert(argc==2);
    int ble=!strcmp(argv[1],"ble");
    unbound=!strcmp(argv[1],"pogo");
    tinyrt_init(466,466);
    if (!strcmp(argv[1],"timeout")) {
        closed(); tick(121000); assert(opens==1 && !gets); return 0;
    }
    if (ble) { state=3; tinyrt_event(TINYRT_EV_LINK,3,0,0); }
    field(0,ble,"lab");
    field(1,ble,"bad");
    assert(!gets && !closes);
    field(1,ble,"sample01");
    password_cleared();
    assert(configures==2 && !gets && !closes);
    tick(1); /* A queued clock event can follow the last field almost immediately. */
    assert(!closes);
    tick(1000);
    if (ble) {
        assert(closes==1 && !gets);
        tick(1000); assert(!gets);
        closed();
    }
    tick(1000); assert(gets==1);
    read_result=-1;
    tick(1000); tick(1000);
    assert(opens==(ble?2:1));
    if (ble) { state=3; tinyrt_event(TINYRT_EV_LINK,3,0,0); }
    field(1,ble,"sample02"); /* The same guest can correct just the password. */
    password_cleared();
    tick(1000);
    if (ble) closed();
    tick(1000); assert(gets==2);
    read_result=69;
    tick(1000); tick(125000);
    assert(opens==(ble?2:1) && phase==SUCCESS);
    return 0;
}
