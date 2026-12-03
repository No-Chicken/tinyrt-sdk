#include "assistant.h"
#include "json.h"
#include "mcp.h"
#include "voice.h"
#include "tinyrt.h"

#define OTA "https://api.tenclass.net/xiaozhi/ota/"
#define ACTIVATE OTA "activate"
#define HELLO "{\"type\":\"hello\",\"version\":1,\"transport\":\"websocket\",\"features\":{\"mcp\":true}," \
              "\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000,\"channels\":1,\"frame_duration\":60}}"

typedef enum { WIFI, BEGIN, OTA_REPLY, ACT_DELAY, ACT_REPLY, SOCKET_WAIT, HELLO_WAIT, ONLINE, BACKOFF, CLOSING, STOPPED } state_t;
typedef enum { RECONNECT, REBIND, CHANGE_WIFI } change_t;
/* Private app storage. The Wi-Fi fields were appended in v4: a v1-v3 record
 * ends at ssid_len and still loads, with no saved network. */
typedef struct {
    char magic[4],uuid[37],url[2049],token[1701];
    uint8_t ssid_len,password_len;
    char ssid[32],password[64];
} binding_t;
#define IDENTITY_SIZE __builtin_offsetof(binding_t,ssid_len)
static binding_t binding;
static assistant_view_t view;
static state_t state;
static uint32_t deadline,backoff,activation_interval,used,tx_size,tx_started,response_deadline;
static uint32_t activation_polls_left,activation_refresh_at;
static uint32_t activation_screen_until;
static enum { PROMPT_NEW, PROMPT_LIT, PROMPT_RELEASED } activation_screen;
static int32_t http_handle,ws_handle;
static bool fetch_configuration, recording, start_pending, releasing, speaking, persist_failed;
static char mac[18],session[160],headers[2049],outbound[2049],wire[16385];
static change_t pending_change;
static bool goodbye_queued;
static uint32_t next_ssid_len,next_password_len;
static char next_ssid[32],next_password[64];
/* A network entered this run is saved only after the device joins it. */
enum { WIFI_JOIN_MS=25000 };
static uint32_t trial_ssid_len,trial_password_len,wifi_since,change_until;
static char trial_ssid[32],trial_password[64];
static bool trial,wifi_seen;
static const char digits[]="0123456789abcdef";

static bool due(uint32_t now,uint32_t until){return (int32_t)(now-until)>=0;}
static void clear(void *data,uint32_t n){uint8_t *p=data;while(n--)*p++=0;}
static bool same(const char *a,const char *b){while(*a==*b){if(!*a)return true;++a;++b;}return false;}
static void copy(char *dst,uint32_t cap,const char *s){
    uint32_t n=0;
    while(n+1<cap&&s[n]){dst[n]=s[n];++n;}
    dst[n]=0;
}
static void field(char *dst,uint32_t cap,const char *s){if(!same(dst,s)){copy(dst,cap,s);view.revision++;}}
static void phase(assistant_phase_t p){if(view.phase!=p){view.phase=p;view.revision++;}}
static bool printable(const char *s,uint32_t cap,bool spaces){
    for(uint32_t i=0;i<cap;i++){
        unsigned char c=(unsigned char)s[i];
        if(!c)return true;
        if(c<(spaces?32:33)||c>126)return false;
    }
    return false;
}
static bool secure_url(const char *s){
    const char *prefix="wss://";
    while(*prefix){if(*s++!=*prefix++)return false;}
    return *s && *s!='/' && *s!='?' && *s!='#';
}
static bool uuid_ok(const char *s){
    for(unsigned i=0;i<36;i++){
        if(i==8||i==13||i==18||i==23){if(s[i]!='-')return false;}
        else if(!(s[i]>='0'&&s[i]<='9')&&!(s[i]>='a'&&s[i]<='f'))return false;
    }
    return !s[36]&&s[14]=='4'&&(s[19]=='8'||s[19]=='9'||s[19]=='a'||s[19]=='b');
}
static bool credentials_ok(const char *ssid,uint32_t ssid_len,const char *password,uint32_t password_len){
    if(!ssid||!ssid_len||ssid_len>32||password_len>64||
       (password_len&&(!password||password_len<8)))return false;
    for(uint32_t i=0;i<ssid_len;i++)if(!ssid[i])return false;
    for(uint32_t i=0;i<password_len;i++){
        char c=password[i];
        if(!c||(password_len==64&&!(c>='0'&&c<='9')&&!(c>='a'&&c<='f')&&!(c>='A'&&c<='F')))return false;
    }
    return true;
}
/* A new identity keeps the saved network. */
static void make_identity(void){
    clear(&binding,IDENTITY_SIZE);copy(binding.magic,sizeof(binding.magic),"XZ1");
    uint8_t bytes[16];
    for(unsigned i=0;i<16;i+=4){
        uint32_t word=random_u32();
        for(unsigned j=0;j<4;j++)bytes[i+j]=(uint8_t)(word>>(8*j));
    }
    bytes[6]=(uint8_t)((bytes[6]&15)|64);bytes[8]=(uint8_t)((bytes[8]&63)|128);
    unsigned k=0;
    for(unsigned i=0;i<16;i++){
        if(i==4||i==6||i==8||i==10)binding.uuid[k++]='-';
        binding.uuid[k++]=digits[bytes[i]>>4];binding.uuid[k++]=digits[bytes[i]&15];
    }
}
static bool save(void){
    persist_failed=blob_write(&binding,sizeof(binding))!=(int32_t)sizeof(binding);
    if(persist_failed)field(view.error,sizeof(view.error),"无法保存绑定，请检查存储空间");
    return !persist_failed;
}
static bool device_id(void){
    tinyrt_sys_info_v9_t info;
    if(sys_info(&info,sizeof(info))!=0)return false;
    unsigned any=0,k=0;
    for(unsigned i=0;i<6;i++){
        unsigned b=info.wifi_mac[i];any|=b;
        if(i)mac[k++]=':';
        mac[k++]=digits[b>>4];mac[k++]=digits[b&15];
    }
    mac[k]=0;
    return any!=0;
}
static void close_http(void){if(http_handle>0)http_close(http_handle);http_handle=0;used=0;}
static void release_activation_screen(void){
    if(activation_screen==PROMPT_LIT){screen_keep_on(0);activation_screen=PROMPT_RELEASED;}
}
static void disconnect(void){
    voice_close();recording=start_pending=releasing=speaking=false;
    close_http();if(ws_handle>0)ws_close(ws_handle);ws_handle=0;
    tx_size=0;session[0]=0;screen_keep_on(0);
    if(activation_screen==PROMPT_LIT)activation_screen=PROMPT_RELEASED;
}
static void failure(uint32_t now,const char *reason){
    if(wifi_seen&&wifi_status()==1)reason="Wi-Fi 已断开，正在重连";
    if(state==SOCKET_WAIT||state==HELLO_WAIT)fetch_configuration=true;
    disconnect();field(view.error,sizeof(view.error),reason);phase(ASSISTANT_RETRY);
    state=BACKOFF;deadline=now+backoff;
    if(backoff<32000)backoff*=2;
}
static void begin(void){
    if(wifi_status()<=0){state=WIFI;phase(ASSISTANT_WIFI);field(view.error,sizeof(view.error),"");return;}
    state=BEGIN;phase(ASSISTANT_CONNECTING);
}
static void common_headers(writer_t *w){
    append(w,"Device-Id: ");append(w,mac);
    append(w,"\r\nClient-Id: ");append(w,binding.uuid);append(w,"\r\n");
}
static void post(bool activate,uint32_t now){
    writer_t h=writer(headers,sizeof(headers));
    common_headers(&h);
    append(&h,"Activation-Version: 1\r\nUser-Agent: magie-tinyrt/1.0.0\r\n"
              "Accept-Language: zh-CN\r\nContent-Type: application/json\r\n");
    char body[640];writer_t b=writer(body,sizeof(body));
    if(activate)append(&b,"{}");
    else {
        append(&b,"{\"version\":2,\"language\":\"zh-CN\",\"mac_address\":");append_string(&b,mac);
        append(&b,",\"uuid\":");append_string(&b,binding.uuid);
        append(&b,",\"application\":{\"name\":\"voice-assistant\",\"version\":\"2.0.0\"},"
                  "\"board\":{\"type\":\"wifi\",\"name\":\"magie\",\"mac\":");append_string(&b,mac);
        append(&b,"},\"protocol\":{\"features\":{\"mcp\":true}}}");
    }
    const char *url=activate?ACTIVATE:OTA;
    http_handle=http_request(TINYRT_HTTP_POST,url,str_size(url),headers,h.len,body,b.len);
    if(http_handle<=0){failure(now,"无法连接激活服务");return;}
    used=0;state=activate?ACT_REPLY:OTA_REPLY;deadline=now+90000;
}
static void open_socket(uint32_t now){
    writer_t h=writer(headers,sizeof(headers));
    common_headers(&h);append(&h,"Protocol-Version: 1\r\n");
    if(binding.token[0]){
        append(&h,"Authorization: ");
        bool scheme=false;
        for(const char *p=binding.token;*p;p++)if(*p==' ')scheme=true;
        if(!scheme)append(&h,"Bearer ");
        append(&h,binding.token);append(&h,"\r\n");
    }
    state=SOCKET_WAIT;
    ws_handle=h.ok?ws_open(binding.url,str_size(binding.url),headers,h.len):-1;
    clear(headers,sizeof(headers));
    if(ws_handle<=0){failure(now,"无法连接语音服务");return;}
    deadline=now+30000;
}
static void activation_wait(uint32_t now){
    /* A phone binding gets one visible window per user attempt, across automatic polls. */
    if(activation_screen==PROMPT_NEW){
        activation_screen_until=now+120000;activation_screen=PROMPT_LIT;screen_keep_on(1);
    }
    state=ACT_DELAY;phase(ASSISTANT_ACTIVATION);deadline=now+activation_interval;
}
static void ota_result(uint32_t now){
    if(!json_parse(wire,used)){failure(now,"激活服务返回的数据无效");return;}
    json_value_t root=json_root(),activation=json_get(root,"activation"),code=json_get(activation,"code");
    json_value_t challenge=json_get(activation,"challenge");
    bool has_challenge=challenge.n>2 && challenge.p[0]=='"';
    bool has_code=code.n>2 && code.p[0]=='"';
    if(has_code||has_challenge){
        char value[7]={0};
        if(has_code){
            if(!json_string(code,value,sizeof(value),false)||str_size(value)!=6){failure(now,"激活码格式无效");return;}
            for(unsigned i=0;i<6;i++)if(value[i]<'0'||value[i]>'9'){failure(now,"激活码格式无效");return;}
        }
        int32_t interval;
        activation_interval=3000;
        if(json_int(json_get(activation,"timeout_ms"),&interval)&&interval>=1000&&interval<=60000)
            activation_interval=(uint32_t)interval;
        /* v1 uses an empty proof body. Only a challenge enables /activate. */
        activation_polls_left=has_challenge?10:0;
        activation_refresh_at=now+120000;
        field(view.activation_code,sizeof(view.activation_code),value);
        if(binding.url[0]||binding.token[0]){
            clear(binding.url,sizeof(binding.url));clear(binding.token,sizeof(binding.token));
            if(!save()){failure(now,"无法保存绑定，请检查存储空间");return;}
        }
        close_http();backoff=1000;activation_wait(now);return;
    }
    json_value_t ws=json_get(root,"websocket"),token=json_get(ws,"token");
    release_activation_screen();
    /* Parse into scratch buffers before replacing a previously saved credential. */
    char url[sizeof(binding.url)],auth[sizeof(binding.token)]={0};
    if(!json_string(json_get(ws,"url"),url,sizeof(url),false)||!printable(url,sizeof(url),false)||!secure_url(url)||
       (token.p&&!json_string(token,auth,sizeof(auth),false))||!printable(auth,sizeof(auth),true)){
        failure(now,"服务未返回可用的安全语音地址");return;
    }
    clear(binding.url,sizeof(binding.url));clear(binding.token,sizeof(binding.token));
    copy(binding.url,sizeof(binding.url),url);copy(binding.token,sizeof(binding.token),auth);
    clear(auth,sizeof(auth));clear(wire,used);
    close_http();
    if(!save()){failure(now,"无法保存绑定，请检查存储空间");return;}
    fetch_configuration=false;field(view.activation_code,sizeof(view.activation_code),"");
    state=BEGIN;phase(ASSISTANT_CONNECTING);
}
static void poll_http(uint32_t now){
    if(state==ACT_REPLY&&due(now,activation_refresh_at)){close_http();post(false,now);return;}
    if(due(now,deadline)){failure(now,"激活服务连接超时");return;}
    int32_t status=http_status(http_handle);
    if(status==TINYRT_NET_PENDING)return;
    if(state==ACT_REPLY){
        if(status==202){close_http();activation_wait(now);return;}
        if(status==200){release_activation_screen();close_http();fetch_configuration=true;phase(ASSISTANT_CONNECTING);post(false,now);return;}
        failure(now,"激活失败，稍后重新获取激活码");return;
    }
    if(status!=200){failure(now,"激活服务暂时不可用");return;}
    for(unsigned work=0;work<4;work++){
        uint32_t available=sizeof(wire)-used;
        if(!available){failure(now,"激活响应过大");return;}
        if(available>2048)available=2048;
        int32_t n=http_read(http_handle,wire+used,available);
        if(n==TINYRT_NET_PENDING)return;
        if(n==0){ota_result(now);return;}
        if(n<0||(uint32_t)n>available){failure(now,"激活响应读取失败");return;}
        used+=(uint32_t)n;
    }
}
static void session_message(writer_t *w,const char *type){
    append(w,"{\"type\":");append_string(w,type);append(w,",\"session_id\":");append_string(w,session);
}
static bool listen_message(bool start,uint32_t now){
    if(tx_size)return false;
    writer_t w=writer(outbound,sizeof(outbound));session_message(&w,"listen");
    append(&w,start?",\"state\":\"start\",\"mode\":\"manual\"}":",\"state\":\"stop\"}");
    if(!w.ok)return false;
    tx_size=w.len;tx_started=now;return true;
}
static bool flush(uint32_t now){
    if(!tx_size)return true;
    int32_t sent=ws_send(ws_handle,TINYRT_WS_TEXT,outbound,tx_size);
    if(!sent){tx_size=0;return true;}
    if(sent!=1||now-tx_started>=10000)failure(now,"语音服务发送超时");
    return false;
}
static void subtitle(json_value_t value,bool user){
    char text[sizeof(view.subtitle)];
    if(json_string(value,text,sizeof(text),true)){
        field(view.subtitle,sizeof(view.subtitle),text);
        if(view.subtitle_is_user!=user){view.subtitle_is_user=user;view.revision++;}
    }
}
static bool correct_session(json_value_t msg){
    json_value_t id=json_get(msg,"session_id");
    if(!id.p)return true;
    char value[sizeof(session)];
    return json_string(id,value,sizeof(value),false)&&(!session[0]||same(value,session));
}
static bool process_text(uint32_t size,uint32_t now){
    if(!json_parse(wire,size))return false;
    json_value_t root=json_root(),type=json_get(root,"type");
    if(json_is(type,"hello")&&state==HELLO_WAIT){
        json_value_t params=json_get(root,"audio_params"),format=json_get(params,"format");
        json_value_t id=json_get(root,"session_id");
        session[0]=0;
        if(!json_is(json_get(root,"transport"),"websocket")||(format.p&&!json_is(format,"opus"))||
           (id.p&&!json_string(id,session,sizeof(session),false)))return false;
        int32_t v;json_value_t version=json_get(root,"version"),channels=json_get(params,"channels");
        if((version.p&&(!json_int(version,&v)||v!=1))||(channels.p&&(!json_int(channels,&v)||v!=1)))return false;
        state=ONLINE;backoff=1000;phase(ASSISTANT_READY);screen_keep_on(1);
        field(view.error,sizeof(view.error),"");return true;
    }
    if(state!=ONLINE||!correct_session(root))return true;
    if(json_is(type,"mcp")){
        writer_t w=writer(outbound,sizeof(outbound));
        if(mcp_reply(root,session,&w)){tx_size=w.len;tx_started=now;}
        return w.ok;
    }
    if(json_is(type,"stt"))subtitle(json_get(root,"text"),true);
    else if(json_is(type,"llm")){
        char emotion[sizeof(view.emotion)];
        if(json_string(json_get(root,"emotion"),emotion,sizeof(emotion),true))field(view.emotion,sizeof(view.emotion),emotion);
        subtitle(json_get(root,"text"),false);
    }else if(json_is(type,"tts")){
        json_value_t mode=json_get(root,"state");
        if(json_is(mode,"start")){
            if(recording||!voice_speak())return false;
            speaking=true;response_deadline=now+60000;phase(ASSISTANT_SPEAKING);
        }else if(json_is(mode,"sentence_start"))subtitle(json_get(root,"text"),false);
        else if(json_is(mode,"stop")&&speaking)voice_finish_speech();
    }else if(json_is(type,"goodbye")){failure(now,"语音会话已结束");}
    else if(json_is(type,"error")){failure(now,"语音服务返回错误");}
    return true;
}
static void service_socket(uint32_t now){
    if(ws_state(ws_handle)!=TINYRT_NET_OPEN){failure(now,"语音连接已断开");return;}
    if(!flush(now))return;
    if(start_pending){
        if(!listen_message(true,now)){failure(now,"无法开始语音会话");return;}
        start_pending=false;
        if(!flush(now))return;
    }
    if(recording){
        int sent=voice_upload(ws_handle,now);
        if(sent<0){failure(now,"录音或语音上传失败");return;}
        if(sent>0){
            recording=releasing=false;
            if(!listen_message(false,now)){failure(now,"无法发送录音");return;}
            phase(ASSISTANT_THINKING);response_deadline=now+60000;
            if(!flush(now))return;
        }
    }
    if(speaking){
        int played=voice_play(now);
        if(played<0){failure(now,"语音播放失败");return;}
        if(played>0){speaking=false;phase(ASSISTANT_READY);}
    }
    if(state==HELLO_WAIT&&due(now,deadline)){failure(now,"语音握手超时");return;}
    if((view.phase==ASSISTANT_THINKING||speaking)&&due(now,response_deadline)){failure(now,"等待回答超时");return;}
    for(unsigned n=0;n<6&&voice_has_room()&&!tx_size;n++){
        uint32_t type=0;
        int32_t size=ws_recv(ws_handle,wire,sizeof(wire),&type);
        if(size==TINYRT_NET_PENDING)return;
        if(size<0){failure(now,size==TINYRT_NET_SHORT_BUFFER?"语音消息过大":"语音连接已断开");return;}
        if(type==TINYRT_WS_TEXT){
            if(!process_text((uint32_t)size,now)){failure(now,"语音消息格式或音频参数无效");return;}
            if(state!=ONLINE&&state!=HELLO_WAIT)return;
        }else if(type==TINYRT_WS_BINARY&&speaking){
            if(!voice_enqueue(wire,(uint32_t)size)){failure(now,"语音数据包无效");return;}
            response_deadline=now+60000;
        }
    }
}

const assistant_view_t *assistant_view(void){return &view;}
void assistant_init(void){
    clear(&view,sizeof(view));view.revision=1;
    backoff=1000;http_handle=ws_handle=0;fetch_configuration=false;persist_failed=false;activation_screen=PROMPT_NEW;
    net_timeout(90000,15000);
    clear(&binding,sizeof(binding));
    int32_t n=blob_read(&binding,sizeof(binding));
    bool known=(n==(int32_t)sizeof(binding)||n==(int32_t)IDENTITY_SIZE)&&binding.magic[0]=='X'&&
        binding.magic[1]=='Z'&&binding.magic[2]=='1'&&!binding.magic[3]&&uuid_ok(binding.uuid);
    if(!known){clear(&binding,sizeof(binding));make_identity();save();}
    /* Host credentials last for one run only; restore the saved network. */
    trial=wifi_seen=false;wifi_since=now_ms();
    if(binding.ssid_len&&credentials_ok(binding.ssid,binding.ssid_len,binding.password,binding.password_len))
        wifi_configure(binding.ssid,binding.ssid_len,binding.password,binding.password_len);
    if(!printable(binding.url,sizeof(binding.url),false)||!secure_url(binding.url)||
       !printable(binding.token,sizeof(binding.token),true))fetch_configuration=true;
    field(view.emotion,sizeof(view.emotion),"neutral");begin();
}
static void forget_wifi_input(void){
    volatile char *secret=next_password;
    for(unsigned i=0;i<sizeof(next_password);i++)secret[i]=0;
    clear(next_ssid,sizeof(next_ssid));next_password_len=next_ssid_len=0;
}
static void forget_trial(void){
    volatile char *secret=trial_password;
    for(unsigned i=0;i<sizeof(trial_password);i++)secret[i]=0;
    clear(trial_ssid,sizeof(trial_ssid));trial_ssid_len=trial_password_len=0;trial=false;
}
/* Called while the join is unconfirmed; the first online status saves a new network. */
static void watch_wifi(uint32_t now){
    if(wifi_seen)return;
    if(wifi_status()==2){
        wifi_seen=true;
        if(trial){
            clear(binding.ssid,sizeof(binding.ssid));clear(binding.password,sizeof(binding.password));
            for(uint32_t i=0;i<trial_ssid_len;i++)binding.ssid[i]=trial_ssid[i];
            for(uint32_t i=0;i<trial_password_len;i++)binding.password[i]=trial_password[i];
            binding.ssid_len=(uint8_t)trial_ssid_len;binding.password_len=(uint8_t)trial_password_len;
            forget_trial();save();
        }
        return;
    }
    if(!due(now,wifi_since+WIFI_JOIN_MS))return;
    /* Never joined: stop the radio and ask again. A saved network stays saved. */
    disconnect();wifi_configure(0,0,0,0);
    state=WIFI;phase(ASSISTANT_WIFI);field(view.error,sizeof(view.error),"连不上，请检查网络和密码");
}
static int32_t finish_change(void){
    disconnect();activation_screen=PROMPT_NEW;backoff=1000;field(view.error,sizeof(view.error),"");
    int32_t rc=0;
    if(pending_change==CHANGE_WIFI){
        rc=wifi_configure(next_ssid,next_ssid_len,next_password,next_password_len);
        /* The host frees closed sockets in the background; retry briefly while busy. */
        if(rc==-2&&!due(now_ms(),change_until)){state=CLOSING;deadline=now_ms();return 0;}
        if(!rc){
            forget_trial();
            for(uint32_t i=0;i<next_ssid_len;i++)trial_ssid[i]=next_ssid[i];
            for(uint32_t i=0;i<next_password_len;i++)trial_password[i]=next_password[i];
            trial_ssid_len=next_ssid_len;trial_password_len=next_password_len;trial=true;
            wifi_seen=false;wifi_since=now_ms();
        }
    }else if(!wifi_seen)wifi_since=now_ms();
    forget_wifi_input();
    if(rc){state=WIFI;phase(ASSISTANT_WIFI);field(view.error,sizeof(view.error),"无法配置 Wi-Fi");return rc;}
    begin();return 0;
}
static void try_goodbye(void){
    writer_t w=writer(outbound,sizeof(outbound));session_message(&w,"goodbye");append(&w,"}");
    goodbye_queued=w.ok&&ws_send(ws_handle,TINYRT_WS_TEXT,outbound,w.len)==0;
}
static int32_t change(change_t action){
    pending_change=action;change_until=now_ms()+3000;
    if(state==CLOSING)return 0;
    if(state!=ONLINE||ws_handle<=0)return finish_change();
    voice_close();recording=start_pending=releasing=speaking=false;tx_size=0;
    state=CLOSING;phase(ASSISTANT_CONNECTING);deadline=now_ms()+350;try_goodbye();
    return 0;
}
void assistant_retry(void){forget_wifi_input();change(RECONNECT);}
void assistant_reset(void){
    forget_wifi_input();make_identity();save();fetch_configuration=true;
    field(view.activation_code,sizeof(view.activation_code),"");field(view.subtitle,sizeof(view.subtitle),"");
    field(view.emotion,sizeof(view.emotion),"neutral");change(REBIND);
}
int32_t assistant_configure(const char *ssid,uint32_t ssid_len,const char *password,uint32_t password_len){
    /* An empty password for the saved network keeps the saved password. */
    if(!password_len&&assistant_wifi_saved(ssid,ssid_len)){password=binding.password;password_len=binding.password_len;}
    if(!credentials_ok(ssid,ssid_len,password,password_len))return -1;
    forget_wifi_input();
    for(uint32_t i=0;i<ssid_len;i++)next_ssid[i]=ssid[i];
    for(uint32_t i=0;i<password_len;i++)next_password[i]=password[i];
    next_ssid_len=ssid_len;next_password_len=password_len;
    return change(CHANGE_WIFI);
}
void assistant_hold(bool pressed){
    if(state!=ONLINE)return;
    uint32_t now=now_ms();
    if(pressed&&view.phase==ASSISTANT_READY){
        if(!voice_listen()){field(view.error,sizeof(view.error),"麦克风或语音编码器不可用");return;}
        start_pending=true;
        recording=true;releasing=false;phase(ASSISTANT_LISTENING);field(view.error,sizeof(view.error),"");
    }else if(!pressed&&recording&&!releasing){
        if(!voice_release()){failure(now,"无法结束录音");return;}
        releasing=true;
    }
}
void assistant_tick(uint32_t now){
    if(activation_screen==PROMPT_LIT&&due(now,activation_screen_until))release_activation_screen();
    if(state==WIFI||state==STOPPED)return;
    watch_wifi(now);
    switch(state){
        case WIFI: case STOPPED:return;
        case BEGIN:
            if(persist_failed&&!save()){failure(now,"无法保存绑定，请检查存储空间");return;}
            if(!device_id()){failure(now,"无法读取设备标识");return;}
            if(fetch_configuration||!binding.url[0])post(false,now);else open_socket(now);
            return;
        case OTA_REPLY: case ACT_REPLY:poll_http(now);return;
        case ACT_DELAY:
            if(due(now,activation_refresh_at))post(false,now);
            else if(due(now,deadline)){
                bool activate=activation_polls_left!=0;
                if(activate)--activation_polls_left;
                post(activate,now);
            }
            return;
        case BACKOFF:if(due(now,deadline))begin();return;
        case CLOSING:
            if(ws_state(ws_handle)!=TINYRT_NET_OPEN||due(now,deadline))finish_change();
            else if(!goodbye_queued)try_goodbye();
            return;
        case SOCKET_WAIT:{
            int32_t s=ws_state(ws_handle);
            if(s==TINYRT_NET_OPEN){
                copy(outbound,sizeof(outbound),HELLO);tx_size=sizeof(HELLO)-1;tx_started=now;
                state=HELLO_WAIT;deadline=now+15000;service_socket(now);
            }else if(s!=TINYRT_NET_CONNECTING||due(now,deadline))failure(now,"语音服务连接失败");
            return;
        }
        case HELLO_WAIT:case ONLINE:service_socket(now);return;
    }
}
void assistant_stop(void){
    forget_wifi_input();forget_trial();disconnect();clear(binding.token,sizeof(binding.token));
    clear(binding.password,sizeof(binding.password));clear(wire,sizeof(wire));state=STOPPED;
}
/* The saved password is never sent back to the editor; only a password typed
 * this run is kept, so a failed join can be fixed without retyping. */
bool assistant_wifi_saved(const char *ssid,uint32_t ssid_len){
    if(!binding.password_len||ssid_len!=binding.ssid_len)return false;
    for(uint32_t i=0;i<ssid_len;i++)if(ssid[i]!=binding.ssid[i])return false;
    return true;
}
uint32_t assistant_wifi_prefill(char ssid[33],char password[65],uint32_t *password_len){
    const char *n=trial?trial_ssid:binding.ssid,*p=trial_password;
    uint32_t nl=trial?trial_ssid_len:binding.ssid_len,pl=trial?trial_password_len:0;
    if(nl>32||pl>64)nl=pl=0;
    for(uint32_t i=0;i<nl;i++)ssid[i]=n[i];
    for(uint32_t i=0;i<pl;i++)password[i]=p[i];
    ssid[nl]=0;password[pl]=0;*password_len=pl;
    return nl;
}
