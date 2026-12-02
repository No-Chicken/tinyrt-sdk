#include "voice.h"
#include "tinyrt.h"

#define FRAME_BYTES 1920u
#define PACKET_MAX 4096u
#define PACKET_COUNT 16u

static bool microphone, encoder, decoder, released, speech_done;
static int16_t frame[FRAME_BYTES/2], tail[32000], decoded[1920];
static uint32_t filled, tail_size, tail_offset, packet_size;
static uint8_t packet[PACKET_MAX];
static uint32_t upload_blocked, play_blocked, play_until, play_remainder;
static bool upload_wait, play_wait, scheduled;
static struct { uint16_t size; uint8_t bytes[PACKET_MAX]; } playback[PACKET_COUNT];
static uint32_t first, count, pcm_size, pcm_offset;

static bool stalled(uint32_t now,uint32_t *start,bool *waiting,uint32_t limit){
    if(!*waiting){*start=now;*waiting=true;}
    return now-*start>=limit;
}

void voice_close(void){
    if(microphone)mic_close();
    if(encoder)opus_enc_close();
    if(decoder)opus_dec_close();
    microphone=encoder=decoder=released=speech_done=false;
    filled=tail_size=tail_offset=packet_size=first=count=pcm_size=pcm_offset=0;
    upload_wait=play_wait=scheduled=false;play_remainder=0;
}

bool voice_listen(void){
    if(microphone||encoder||decoder)return false;
    if(opus_enc_open(60,0,3)!=0)return false;
    encoder=true;
    if(mic_open(16000,TINYRT_MIC_PCM)!=0){voice_close();return false;}
    microphone=true;
    return true;
}

bool voice_release(void){
    if(!microphone)return released;
    /* Snapshot queued PCM at release, then immediately relinquish the microphone. */
    while(tail_size<sizeof(tail)){
        uint32_t n=sizeof(tail)-tail_size;
        if(n>4096)n=4096;
        int32_t got=mic_read((uint8_t *)tail+tail_size,n);
        if(got<0||(uint32_t)got>n||(got&1))return false;
        if(!got)break;
        tail_size+=(uint32_t)got;
    }
    if(mic_close()!=0)return false;
    microphone=false;released=true;
    return true;
}

int voice_upload(int32_t socket,uint32_t now){
    if(!encoder)return -1;
    for(unsigned work=0;work<4;work++){
        if(packet_size){
            int32_t rc=ws_send(socket,TINYRT_WS_BINARY,packet,packet_size);
            if(rc==1)return stalled(now,&upload_blocked,&upload_wait,1500)?-1:0;
            if(rc!=0)return -1;
            packet_size=0;upload_wait=false;
        }
        uint32_t need=FRAME_BYTES-filled;
        if(released){
            uint32_t n=tail_size-tail_offset;
            if(n>need)n=need;
            for(uint32_t i=0;i<n;i++)((uint8_t *)frame)[filled+i]=((const uint8_t *)tail)[tail_offset+i];
            tail_offset+=n;filled+=n;
            if(!filled){voice_close();return 1;}
            while(filled<FRAME_BYTES)((uint8_t *)frame)[filled++]=0;
        }else{
            int32_t got=mic_read((uint8_t *)frame+filled,need);
            if(got<0||(uint32_t)got>need||(got&1))return -1;
            filled+=(uint32_t)got;
            if(filled<FRAME_BYTES)return 0;
        }
        int32_t encoded=opus_encode(frame,sizeof(frame),packet,sizeof(packet));
        if(encoded<1||(uint32_t)encoded>sizeof(packet))return -1;
        packet_size=(uint32_t)encoded;filled=0;
    }
    return 0;
}

bool voice_speak(void){
    if(decoder)return true;
    if(encoder||opus_dec_open()!=0)return false;
    decoder=true;return true;
}
bool voice_has_room(void){return count<PACKET_COUNT;}
bool voice_enqueue(const void *src,uint32_t size){
    if(!decoder||!size||size>PACKET_MAX||!voice_has_room())return false;
    uint32_t pos=(first+count)%PACKET_COUNT;
    playback[pos].size=(uint16_t)size;
    for(uint32_t i=0;i<size;i++)playback[pos].bytes[i]=((const uint8_t *)src)[i];
    count++;return true;
}
void voice_finish_speech(void){speech_done=true;}

int voice_play(uint32_t now){
    if(!decoder)return -1;
    for(unsigned work=0;work<4;work++){
        if(pcm_offset==pcm_size){
            if(!count){
                uint32_t end=play_until+(play_remainder!=0);
                if(speech_done&&(!scheduled||(int32_t)(now-end)>=0)){voice_close();return 1;}
                return 0;
            }
            int32_t n=opus_decode(playback[first].bytes,playback[first].size,decoded,sizeof(decoded));
            if(n<=0||(uint32_t)n>sizeof(decoded)||(n&1))return -1;
            pcm_size=(uint32_t)n;pcm_offset=0;
            first=(first+1)%PACKET_COUNT;count--;
        }
        int32_t room=audio_queue_free();
        if(room<0)return -1;
        uint32_t n=pcm_size-pcm_offset;
        if(n>(uint32_t)room)n=(uint32_t)room;
        n &= ~1u;
        int32_t wrote=n?audio_write((uint8_t *)decoded+pcm_offset,n):0;
        if(wrote==0||wrote==-2)return stalled(now,&play_blocked,&play_wait,3000)?-1:0;
        if(wrote<0||(uint32_t)wrote>n||(wrote&1))return -1;
        pcm_offset+=(uint32_t)wrote;play_wait=false;
        if(!scheduled||(int32_t)(now-play_until)>0){play_until=now;play_remainder=0;}
        uint32_t bytes=play_remainder+(uint32_t)wrote;
        play_until+=bytes/32u;play_remainder=bytes%32u;scheduled=true;
    }
    return 0;
}
