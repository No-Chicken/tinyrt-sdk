#include "json.h"

typedef struct { uint16_t begin,end,next; } token_t;
static token_t tokens[384];
static const char *source;
static uint32_t limit,pos,count;
static bool digit(char c) { return c>='0' && c<='9'; }
static int hex(char c) {
    if(digit(c)) return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    return c>='A' && c<='F' ? c-'A'+10 : -1;
}
uint32_t str_size(const char *s) { uint32_t n=0; while(s[n]) ++n; return n; }
static bool equal(const char *a,const char *b,uint32_t n) {
    for(uint32_t i=0;i<n;++i) if(a[i]!=b[i]) return false;
    return true;
}
static void space(void) {
    while(pos<limit && (source[pos]==' '||source[pos]=='\n'||source[pos]=='\r'||source[pos]=='\t')) ++pos;
}
static bool quoted(void) {
    ++pos;
    while(pos<limit){
        unsigned char c=(unsigned char)source[pos++];
        if(c=='"') return true;
        if(c<32) return false;
        if(c!='\\') continue;
        if(pos>=limit) return false;
        c=(unsigned char)source[pos++];
        if(c=='u'){
            for(int j=0;j<4;++j) if(pos>=limit || hex(source[pos++])<0) return false;
        } else if(c!='"'&&c!='\\'&&c!='/'&&c!='b'&&c!='f'&&c!='n'&&c!='r'&&c!='t') return false;
    }
    return false;
}
static bool number(void) {
    if(source[pos]=='-') ++pos;
    if(pos==limit || !digit(source[pos])) return false;
    if(source[pos++]!='0') while(pos<limit && digit(source[pos])) ++pos;
    if(pos<limit && source[pos]=='.'){
        if(++pos==limit || !digit(source[pos])) return false;
        while(pos<limit && digit(source[pos])) ++pos;
    }
    if(pos<limit && (source[pos]=='e'||source[pos]=='E')){
        ++pos;
        if(pos<limit && (source[pos]=='+'||source[pos]=='-')) ++pos;
        if(pos==limit || !digit(source[pos])) return false;
        while(pos<limit && digit(source[pos])) ++pos;
    }
    return true;
}
static bool parse_value(unsigned depth) {
    space();
    if(depth>12 || count>=sizeof(tokens)/sizeof(tokens[0]) || pos>=limit) return false;
    uint32_t t=count++;
    tokens[t].begin=(uint16_t)pos;
    char c=source[pos];
    if(c=='{'||c=='['){
        char end=c=='{' ? '}' : ']';
        ++pos; space();
        if(pos<limit && source[pos]!=end) for(;;){
            if(c=='{'){
                if(pos>=limit || source[pos]!='"' || !parse_value(depth+1)) return false;
                space(); if(pos==limit || source[pos++]!=':') return false;
            }
            if(!parse_value(depth+1)) return false;
            space();
            if(pos==limit || source[pos]!=',') break;
            ++pos; space();
        }
        if(pos==limit || source[pos++]!=end) return false;
    } else if(c=='"'){
        if(!quoted()) return false;
    } else if(c=='-' || digit(c)){
        if(!number()) return false;
    } else {
        const char *word=c=='t'?"true":c=='f'?"false":"null";
        uint32_t n=str_size(word);
        if(n>limit-pos || !equal(source+pos,word,n)) return false;
        pos+=n;
    }
    tokens[t].end=(uint16_t)pos;
    tokens[t].next=(uint16_t)count;
    return true;
}
bool json_parse(const char *data,uint32_t size) {
    source=data;limit=size;pos=count=0;
    if(size>65535 || !parse_value(0)){count=0;return false;}
    space();
    if(pos!=limit){count=0;return false;}
    return true;
}
static json_value_t at(unsigned i){
    if(i>=count) return (json_value_t){0,0};
    return (json_value_t){source+tokens[i].begin,tokens[i].end-tokens[i].begin};
}
json_value_t json_root(void){return at(0);}
bool json_is(json_value_t v,const char *s){
    uint32_t n=str_size(s);
    return v.n==n+2 && *v.p=='"' && equal(v.p+1,s,n);
}
json_value_t json_get(json_value_t obj,const char *key) {
    if(obj.p && *obj.p=='{'){
        unsigned a=0,b=count;
        uint32_t offset=(uint32_t)(obj.p-source);
        while(a<b){
            unsigned mid=a+(b-a)/2;
            if(tokens[mid].begin<offset) a=mid+1; else b=mid;
        }
        if(a<count && tokens[a].begin==offset){
            for(unsigned i=a+1;i+1<tokens[a].next;i=tokens[i+1].next)
                if(json_is(at(i),key)) return at(i+1);
        }
    }
    return (json_value_t){0,0};
}
static unsigned code_unit(const char *s){
    unsigned n=0;for(unsigned i=0;i<4;++i)n=n*16+(unsigned)hex(s[i]);return n;
}
bool json_string(json_value_t v,char *out,uint32_t cap,bool truncate){
    if(!cap) return false;
    out[0]=0;
    if(v.n<2 || *v.p!='"') return false;
    uint32_t used=0,end=v.n-1;
    for(uint32_t i=1;i<end;){
        const char *start=v.p+i;
        unsigned char ch=(unsigned char)v.p[i++], bytes[4];
        unsigned n=1;
        if(ch=='\\'){
            ch=(unsigned char)v.p[i++];
            if(ch=='u'){
                unsigned cp=code_unit(v.p+i);i+=4;
                if(cp>=0xd800 && cp<=0xdbff){
                    if(end-i<6 || v.p[i]!='\\' || v.p[i+1]!='u') return false;
                    unsigned second=code_unit(v.p+i+2);
                    if(second<0xdc00 || second>0xdfff) return false;
                    i+=6;cp=0x10000+((cp-0xd800)<<10)+(second-0xdc00);
                } else if(cp>=0xdc00 && cp<=0xdfff) return false;
                if(cp<32 || cp==127) {if(!truncate)return false; cp=' ';}
                if(cp<128) bytes[0]=(unsigned char)cp;
                else {
                    n=cp<0x800?2:cp<0x10000?3:4;
                    for(unsigned k=n-1;k>0;--k){bytes[k]=(unsigned char)(0x80|(cp&63));cp>>=6;}
                    bytes[0]=(unsigned char)((n==2?0xc0:n==3?0xe0:0xf0)|cp);
                }
            } else {
                if(ch!='"' && ch!='/' && ch!='\\'){if(!truncate)return false;ch=' ';}
                bytes[0]=ch;
            }
            start=(const char *)bytes;
        } else if(ch>=128){
            if(ch<0xc2 || ch>0xf4) return false;
            n=ch<0xe0?2:ch<0xf0?3:4;
            if(n-1>end-i) return false;
            unsigned char first=(unsigned char)v.p[i];
            if((ch==0xe0&&first<0xa0)||(ch==0xed&&first>=0xa0)||
               (ch==0xf0&&first<0x90)||(ch==0xf4&&first>=0x90)) return false;
            for(unsigned k=1;k<n;++k) if(((unsigned char)v.p[i++]&0xc0)!=0x80)return false;
        } else if(ch==127) return false;
        if(n>=cap-used){if(!truncate)return false;break;}
        for(unsigned j=0;j<n;++j) out[used++]=start[j];
    }
    out[used]=0; return true;
}
bool json_int(json_value_t v,int32_t *out){
    if(!v.n) return false;
    uint32_t i=v.p[0]=='-',n=0,max=i?2147483648u:2147483647u;
    if(i==v.n)return false;
    for(;i<v.n;++i){if(!digit(v.p[i]))return false;unsigned x=(unsigned)(v.p[i]-'0');
        if(n>(max-x)/10)return false;
        n=n*10+x;
    }
    *out=v.p[0]=='-'?(int32_t)(0u-n):(int32_t)n;return true;
}
writer_t writer(char *buffer,uint32_t cap){
    if(cap) buffer[0]=0;
    return (writer_t){buffer,0,cap,cap!=0};
}
void append_n(writer_t *w,const char *s,uint32_t n){
    if(!w->ok || n>=w->cap-w->len){w->ok=false;return;}
    for(uint32_t i=0;i<n;++i)w->data[w->len++]=s[i];
    w->data[w->len]=0;
}
void append(writer_t *w,const char *s){append_n(w,s,str_size(s));}
void append_number(writer_t *w,int32_t value){
    char buf[12];unsigned i=sizeof(buf);uint32_t u=value<0?0u-(uint32_t)value:(uint32_t)value;
    do{buf[--i]=(char)('0'+u%10);u/=10;}while(u);
    if(value<0)buf[--i]='-';
    append_n(w,buf+i,sizeof(buf)-i);
}
void append_string(writer_t *w,const char *s){
    append(w,"\"");
    while(*s){
        unsigned char c=(unsigned char)*s;
        if(c<32){w->ok=false;return;}
        if(c=='"'||c=='\\')append(w,"\\");
        append_n(w,s++,1);
    }
    append(w,"\"");
}
