/* Loss-tolerant, output-only USB monitor. USB never gates acquisition. */
#include "monitor.h"
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>
#include <string.h>
#ifdef CONFIG_CLIMBLINK_THROAT
static const struct device *usb=DEVICE_DT_GET(DT_NODELABEL(throat_monitor));
#else
static const struct device *usb=DEVICE_DT_GET(DT_NODELABEL(board_cdc_acm_uart));
#endif
struct packet {uint16_t len; uint8_t data[18+2*BLOCK+4];};
K_MSGQ_DEFINE(tx,sizeof(struct packet),12,4);
static bool enabled;
static void send_packet(uint8_t type,int64_t tick,const void *payload,uint16_t len){
    uint32_t dtr=0;
    if(!enabled || uart_line_ctrl_get(usb,UART_LINE_CTRL_DTR,&dtr) || !dtr) return;
    struct packet p={.len=18+len+4};
    memcpy(p.data,"THM2",4); p.data[4]=type;
    sys_put_le16(len,p.data+6);sys_put_le64(tick,p.data+8);
    memcpy(p.data+18,payload,len);
    sys_put_le32(crc32_ieee(p.data,18+len),p.data+18+len);
    if(!k_msgq_put(&tx,&p,K_NO_WAIT)) uart_irq_tx_enable(usb);
}
static void drain(const struct device *dev,void *ctx){
    static struct packet p;
    static int pos;
    if(!uart_irq_update(dev) || !uart_irq_tx_ready(dev)) return;
    if(pos==p.len){
        if(k_msgq_get(&tx,&p,K_NO_WAIT)){uart_irq_tx_disable(dev);return;}
        pos=0;
    }
    int n=uart_fifo_fill(dev,p.data+pos,p.len-pos);
    if(n>0) pos+=n;
}
void monitor_init(void){
    enabled=device_is_ready(usb) && !uart_irq_callback_user_data_set(usb,drain,NULL);
}
void monitor_samples(int64_t tick,const int16_t *raw){send_packet(1,tick,raw,BLOCK*2);}
void monitor_state(int64_t tick,uint8_t phase,uint8_t progress,uint8_t reason,uint8_t last,int64_t left,int64_t right){
    uint8_t data[20]={phase,progress,reason,last};
    sys_put_le64(left,data+4);sys_put_le64(right,data+12);
    send_packet(2,tick,data,sizeof(data));
}
void monitor_preview(int64_t tick,int64_t left,int64_t right){
    uint8_t data[16];sys_put_le64(left,data);sys_put_le64(right,data+8);
    send_packet(3,tick,data,sizeof(data));
}
