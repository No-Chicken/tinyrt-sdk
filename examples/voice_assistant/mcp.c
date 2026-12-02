#include "mcp.h"
#include "tinyrt.h"

static int32_t known_brightness=-1;
static void rpc_error(writer_t *out,int code,const char *message){
    append(out,",\"error\":{\"code\":");append_number(out,code);
    append(out,",\"message\":");append_string(out,message);append(out,"}");
}
static void text_result(writer_t *out,const char *text){
    append(out,",\"result\":{\"content\":[{\"type\":\"text\",\"text\":");
    append_string(out,text);append(out,"}],\"isError\":false}");
}
static void status_result(writer_t *out){
    tinyrt_battery_t b;tinyrt_sys_info_v9_t info;
    char body[192];writer_t w=writer(body,sizeof(body));
    append(&w,"{\"connected\":true");
    if(battery_info(&b,sizeof(b))==0){
        append(&w,",\"battery\":");append_number(&w,b.level_pct);
        append(&w,",\"charging\":");append(&w,b.charging?"true":"false");
    }
    if(sys_info(&info,sizeof(info))==0){append(&w,",\"volume\":");append_number(&w,(int32_t)info.v5.volume);}
    if(known_brightness>=0){append(&w,",\"brightness\":");append_number(&w,known_brightness);}
    append(&w,"}");text_result(out,body);
}
bool mcp_reply(json_value_t envelope,const char *session,writer_t *out){
    json_value_t rpc=json_get(envelope,"payload"),id=json_get(rpc,"id");
    json_value_t method=json_get(rpc,"method"),params=json_get(rpc,"params");
    if(!json_is(json_get(rpc,"jsonrpc"),"2.0")||!method.p||!id.p||id.n>128)return false;
    int32_t integer;
    if(*id.p!='"' && !json_int(id,&integer))return false;
    append(out,"{\"type\":\"mcp\",\"session_id\":");append_string(out,session);
    append(out,",\"payload\":{\"jsonrpc\":\"2.0\",\"id\":");append_n(out,id.p,id.n);
    if(json_is(method,"initialize")){
        append(out,",\"result\":{\"protocolVersion\":\"2024-11-05\",\"capabilities\":{\"tools\":{}},"
                   "\"serverInfo\":{\"name\":\"voice-assistant\",\"version\":\"2.0.0\"}}");
    } else if(json_is(method,"ping")){
        append(out,",\"result\":{}");
    } else if(json_is(method,"tools/list")){
        append(out,",\"result\":{\"tools\":["
                   "{\"name\":\"self.get_device_status\",\"description\":\"Read battery, volume and last requested brightness\","
                   "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"
                   "{\"name\":\"self.screen.set_brightness\",\"description\":\"Set display brightness in percent\","
                   "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"brightness\":{\"type\":\"integer\","
                   "\"minimum\":10,\"maximum\":100}},\"required\":[\"brightness\"]}}]}");
    } else if(json_is(method,"tools/call")){
        json_value_t tool=json_get(params,"name");
        if(json_is(tool,"self.get_device_status"))status_result(out);
        else if(json_is(tool,"self.screen.set_brightness")){
            int32_t value;
            if(!json_int(json_get(json_get(params,"arguments"),"brightness"),&value)||value<10||value>100)
                rpc_error(out,-32602,"brightness must be an integer in 10..100");
            else if(display_brightness(value)<0)rpc_error(out,-32603,"Brightness unavailable");
            else {known_brightness=value;text_result(out,"true");}
        } else rpc_error(out,-32602,"Unknown tool");
    } else rpc_error(out,-32601,"Method not found");
    append(out,"}}");return out->ok;
}
