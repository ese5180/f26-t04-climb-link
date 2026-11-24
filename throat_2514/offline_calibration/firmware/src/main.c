#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/dt-bindings/adc/nrf-saadc.h>
#include <zephyr/kvss/nvs.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/atomic.h>
#include <errno.h>
#include <string.h>
#include "voice.h"
#include "window.h"
#include "monitor.h"

#include <bluetooth/services/nus.h>
#include <stdio.h>
#include <strings.h>
enum phase { PH_EMPTY, PH_IDLE, PH_GUIDE, PH_SETTLE, PH_LISTEN, PH_FAULT };
enum reason { OK, ACCEPTED, RETRY, TIMEOUT, SAVED, STORAGE, ADC_ERROR, CANCELLED };
enum { START=1, ARM, CANCEL, MODEL_ID=0x5414, FORMAT=0x54430002 };
static atomic_t pending, lost, subscribed, refresh;
static bool running;
static const char *const words[]={"LOWER","STOP","TAKE","BEGIN"};
static struct model current, draft;
static float durations[REPS];
static struct nvs_fs fs;
static bool trained;
static uint8_t phase,reason,total,last=255;
static int64_t deadline;
static const struct device *adc=DEVICE_DT_GET(DT_NODELABEL(adc));
static const struct gpio_dt_spec led=GPIO_DT_SPEC_GET(DT_ALIAS(led0),gpios);
static int64_t led_until;

static int64_t marker_left=-1,marker_right=-1,armed_tick=-1,last_end=-1;
static int64_t next_reminder;
#define REMINDER_MS 60000
static void send_line(const char *message)
{
    for(size_t pos=0,len=strlen(message);pos<len;pos+=20){
        if(bt_nus_send(NULL,(const uint8_t *)&message[pos],MIN(20,len-pos))) break;
    }
}
static void publish(void)
{
    monitor_state(window_last(),phase,total,reason,last,marker_left,marker_right);
    if(phase!=PH_IDLE || !atomic_get(&subscribed)) next_reminder=0;
    if(!atomic_get(&subscribed)) return;
    char message[160];
    const char *result=last<WORDS ? words[last] : last==254 ? "UNKNOWN" : "none";
    if(reason==STORAGE || reason==ADC_ERROR){
        snprintf(message,sizeof(message),"Error: %s. %s\n",reason==STORAGE?"flash storage":"ADC",
                 phase==PH_FAULT?"Restart after checking hardware.":"Previous model retained; send START to retry.");
    } else if(phase==PH_EMPTY){
        snprintf(message,sizeof(message),"NOT Calibrated. Fit the sensor and send START.\n");
    } else if(phase==PH_IDLE){
        bool first=!next_reminder;
        snprintf(message,sizeof(message),"Ready. Last Command: %s.%s\n",result,
                 first?" START to recalibrate.":"");
        if(first) next_reminder=k_uptime_get()+REMINDER_MS;
    } else if(phase==PH_LISTEN){
        snprintf(message,sizeof(message),"%s %s once now (%u/6)\n",total%REPS==0?"SAY":"Say",words[total/REPS],1+total%REPS);
    } else if(phase==PH_SETTLE){
        snprintf(message,sizeof(message),"Stay quiet.\n");
    } else {
        const char *note=reason==TIMEOUT?"No word; try again. ":reason==RETRY?"Sample not counted. ":"";
        const char *resume=running?"":" Send GO.";
        if(total && total%REPS==0 && reason==ACCEPTED){
            snprintf(message,sizeof(message),"%s complete. Next: %s (1/6).%s\n",
                     words[total/REPS-1],words[total/REPS],resume);
        } else {
            snprintf(message,sizeof(message),"%sSaved %u/24. Next: %s (%u/6).%s\n",
                     note,total,words[total/REPS],1+total%REPS,resume);
        }
    }
    send_line(message);
}
static void receive(struct bt_conn *conn,const uint8_t *data,uint16_t len)
{
    while(len && (data[len-1]=='\r' || data[len-1]=='\n' || data[len-1]==' ')) len--;
    int cmd=0;
    if(len==5 && !strncasecmp((const char *)data,"START",5)) cmd=START;
    if(len==2 && !strncasecmp((const char *)data,"GO",2)) cmd=ARM;
    if(len==6 && !strncasecmp((const char *)data,"CANCEL",6)) cmd=CANCEL;
    if(cmd && atomic_cas(&pending,0,cmd)) return;
    atomic_set(&refresh,1);
}
static void subscription(enum bt_nus_send_status status)
{
    atomic_set(&subscribed,status==BT_NUS_SEND_STATUS_ENABLED);
    atomic_set(&refresh,1);
}
static struct bt_nus_cb nus_callbacks={.received=receive,.send_enabled=subscription};
static const struct bt_data ad[]={BT_DATA_BYTES(BT_DATA_FLAGS,BT_LE_AD_GENERAL|BT_LE_AD_NO_BREDR),
                                  BT_DATA_BYTES(BT_DATA_UUID128_ALL,BT_UUID_NUS_VAL)};
static const struct bt_data sd[]={BT_DATA(BT_DATA_NAME_COMPLETE,CONFIG_BT_DEVICE_NAME,sizeof(CONFIG_BT_DEVICE_NAME)-1)};
static void advertise(struct k_work *w){
    bt_le_adv_start(BT_LE_ADV_CONN_FAST_2,ad,ARRAY_SIZE(ad),sd,ARRAY_SIZE(sd));
}
K_WORK_DEFINE(adv_work,advertise);
static void disconnected(struct bt_conn *conn,uint8_t why){ atomic_clear(&subscribed); atomic_set(&lost,1); }
static void recycled(void){ k_work_submit(&adv_work); }
BT_CONN_CB_DEFINE(callbacks)={.disconnected=disconnected,.recycled=recycled};

static int load_model(void)
{
    fs.flash_device=PARTITION_DEVICE(storage_partition);
    fs.offset=PARTITION_OFFSET(storage_partition);
    struct flash_pages_info info;
    if(!device_is_ready(fs.flash_device)) return -ENODEV;
    int err=flash_get_page_info_by_offs(fs.flash_device,fs.offset,&info);
    if(err) return err;
    fs.sector_size=2*info.size;
    fs.sector_count=PARTITION_SIZE(storage_partition)/fs.sector_size;
    if((err=nvs_mount(&fs))) return err;
    int n=nvs_read(&fs,MODEL_ID,&current,sizeof(current));
    if(n==-ENOENT) return 0;
    if(n>=0 && current.format!=FORMAT) return 0;
    if(n!=sizeof(current)) return -EINVAL;
    trained=true;
    return 0;
}
static void handle(int cmd)
{
    if(cmd==START && (phase==PH_EMPTY || phase==PH_IDLE)){
        memset(&draft,0,sizeof(draft)); draft.format=FORMAT;
        total=0; phase=PH_GUIDE; reason=OK; running=true; deadline=k_uptime_get()+1300;
    } else if(cmd==ARM && phase==PH_GUIDE){
        running=true; marker_left=marker_right=-1; phase=PH_SETTLE; reason=OK; deadline=k_uptime_get()+750;
    } else if(cmd==CANCEL && phase>=PH_GUIDE && phase<=PH_LISTEN){
        total=0; phase=trained?PH_IDLE:PH_EMPTY; reason=CANCELLED; marker_left=marker_right=-1;
    }
    publish();
}
static void accepted(const float *v)
{
    for(int i=0;i<DIM;i++) draft.centroid[total/REPS][i]+=v[i]/REPS;
    durations[total%REPS]=voice_duration();
    if(total%REPS==REPS-1) draft.duration[total/REPS]=voice_median(durations,REPS);
    total++; phase=PH_GUIDE; reason=ACCEPTED;
    if(total==WORDS*REPS){
        /* One CRC-protected record; the old model stays active until commit. */
        int n=nvs_write(&fs,MODEL_ID,&draft,sizeof(draft));
        if(n<0){phase=trained?PH_IDLE:PH_EMPTY; reason=STORAGE;}
        else {current=draft; trained=true; phase=PH_IDLE; reason=SAVED; last=255; last_end=marker_right;}
        total=0;
    }
}
struct batch {int64_t tick; int16_t raw[BLOCK];};
K_MSGQ_DEFINE(captured,sizeof(struct batch),64,8);
K_SEM_DEFINE(start_adc,0,1);
static atomic_t adc_fault;
static void acquire(void *a,void *b,void *c){
    struct batch frame;
    const struct adc_sequence_options opt={.interval_us=125,.extra_samplings=BLOCK-1};
    const struct adc_sequence seq={.channels=1,.buffer=frame.raw,.buffer_size=sizeof(frame.raw),
                                   .resolution=12,.options=&opt};
    k_sem_take(&start_adc,K_FOREVER);
    int64_t next=0;
    while(1){
        int64_t now=k_ticks_to_us_floor64(k_uptime_ticks())/125;
        frame.tick=MAX(next,now);
        if(adc_read(adc,&seq)){atomic_set(&adc_fault,1); return;}
        next=frame.tick+BLOCK;
        monitor_samples(frame.tick,frame.raw);
        k_msgq_put(&captured,&frame,K_NO_WAIT);
    }
}
K_THREAD_DEFINE(acquisition,2048,acquire,NULL,NULL,NULL,2,0,0);
int main(void)
{
    int err=load_model();
    reason=err?STORAGE:OK;
    const struct adc_channel_cfg cfg={.gain=ADC_GAIN_1_6,.reference=ADC_REF_INTERNAL,
        .acquisition_time=ADC_ACQ_TIME(ADC_ACQ_TIME_MICROSECONDS,10),.channel_id=0,
        .input_positive=NRF_SAADC_AIN0};
    if(!device_is_ready(adc) || adc_channel_setup(adc,&cfg)) reason=ADC_ERROR;
    phase=reason==OK?(trained?PH_IDLE:PH_EMPTY):PH_FAULT;
    bool led_ready=gpio_is_ready_dt(&led) && !gpio_pin_configure_dt(&led,GPIO_OUTPUT_INACTIVE);
    voice_init(); publish();
    if(bt_nus_init(&nus_callbacks) || bt_enable(NULL)) return 1;
    k_work_submit(&adv_work);
    float feature[DIM];
    struct batch frame; int64_t next_analysis=0;
    monitor_init();
    if(reason!=ADC_ERROR) k_sem_give(&start_adc);
    while(1){
        if(atomic_set(&lost,0)){
            atomic_clear(&pending); running=false; next_reminder=0;
            if(phase==PH_SETTLE || phase==PH_LISTEN){phase=PH_GUIDE; reason=RETRY; publish();}
        }
        int cmd=atomic_set(&pending,0);
        if(cmd) handle(cmd); else if(atomic_set(&refresh,0)) publish();
        if(phase==PH_GUIDE && running && atomic_get(&subscribed) && k_uptime_get()>=deadline) handle(ARM);
        if(phase==PH_IDLE && atomic_get(&subscribed) && next_reminder && k_uptime_get()>=next_reminder){
            send_line("START to recalibrate.\n");
            next_reminder=k_uptime_get()+REMINDER_MS;
        }
        if(led_ready && led_until && k_uptime_get()>=led_until){
            gpio_pin_set_dt(&led,0); led_until=0;
        }
        if(atomic_set(&adc_fault,0)){phase=PH_FAULT; reason=ADC_ERROR; publish();}
        if(k_msgq_get(&captured,&frame,K_MSEC(25))) continue;
        window_add(frame.tick,frame.raw,BLOCK);

        if(window_last()<next_analysis || k_msgq_num_used_get(&captured)>1) continue;
        next_analysis=window_last()+1000;
        monitor_state(window_last(),phase,total,reason,last,marker_left,marker_right);
        if(phase!=PH_IDLE && phase!=PH_LISTEN && phase!=PH_SETTLE) continue;
        struct span spans[16];
        int64_t display_end;
        int n=window_spans(spans,ARRAY_SIZE(spans),&display_end);
        monitor_preview(window_last(),window_display_left(),display_end);
        if(phase==PH_SETTLE){
            if(k_uptime_get()>=deadline && (display_end<0 || window_last()-display_end>=5600)){
                armed_tick=window_last();phase=PH_LISTEN;deadline=k_uptime_get()+8000;publish();
            }
            continue;
        }
        for(int j=0;j<n;j++){
            struct span s=spans[j];
            bool enroll=phase==PH_LISTEN;
            if(enroll && s.core<armed_tick) continue;
            if(!enroll && (s.left<=last_end || window_last()-s.right<1600)) continue;
            marker_left=s.left;marker_right=s.right;
            bool valid=voice_extract(s.left,s.right,enroll,feature);
            if(enroll){
                deadline=k_uptime_get()+1500;
                if(valid) accepted(feature);
                else {phase=PH_GUIDE;reason=RETRY;}
                publish();break;
            }
            last_end=s.right;
            if(!valid) continue;
            int w=voice_match(&current,feature);
            last=w<0?254:w;publish();
            if(led_ready && w>=0){gpio_pin_set_dt(&led,1);led_until=k_uptime_get()+250;}
        }
        if(phase==PH_LISTEN && k_uptime_get()>=deadline){
            phase=PH_GUIDE;reason=TIMEOUT;deadline=k_uptime_get()+1500;publish();
        }
    }
    return 0;
}
