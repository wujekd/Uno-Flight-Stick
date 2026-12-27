#include <avr/power.h>
#include <avr/wdt.h>
#include <avr/interrupt.h>
#include "Descriptors.h"
#include "../link.h"

static USB_ClassInfo_CDC_Device_t serial = {.Config={
    .ControlInterfaceNumber=INTERFACE_ID_CDC_CCI,
    .DataINEndpoint={.Address=CDC_TX_EPADDR,.Size=CDC_TXRX_EPSIZE,.Banks=1},
    .DataOUTEndpoint={.Address=CDC_RX_EPADDR,.Size=CDC_TXRX_EPSIZE,.Banks=1},
    .NotificationEndpoint={.Address=CDC_NOTIFICATION_EPADDR,.Size=CDC_NOTIFICATION_EPSIZE,.Banks=1}
}};
static USB_ClassInfo_HID_Device_t stick = {.Config={
    .InterfaceNumber=INTERFACE_ID_Stick,
    .ReportINEndpoint={.Address=STICK_EPADDR,.Size=STICK_EPSIZE,.Banks=1},
    .PrevReportINBufferSize=5
}};
static const uint8_t neutral[5]={0,2,8,0,0}; // X=Y=512, Z=0, buttons released
static uint8_t axes[5], frame[7]={0x5a}, next=7;
static volatile uint8_t queue[128],head,tail,age=255,guard;
static Reader input;
ISR(USART1_RX_vect) {
    uint8_t b=UDR1, h=(head+1)&127;
    if(h!=tail) { queue[head]=b; head=h; }
}
void EVENT_USB_Device_ConfigurationChanged(void) {
    HID_Device_ConfigureEndpoints(&stick);
    CDC_Device_ConfigureEndpoints(&serial);
    serial.State.LineEncoding.BaudRateBPS=115200;
    serial.State.LineEncoding.DataBits=8;
    USB_Device_EnableSOFEvents();
}
void EVENT_USB_Device_StartOfFrame(void) {
    HID_Device_MillisecondElapsed(&stick);
    if(age<255) age++;
    if(guard) guard--;
}
static bool opened(void) {
    return serial.State.ControlLineStates.HostToDevice & CDC_CONTROL_LINE_OUT_DTR;
}
void EVENT_CDC_Device_ControLineStateChanged(USB_ClassInfo_CDC_Device_t *const c) {
    if(opened()) PORTD &= ~_BV(PD7); else PORTD |= _BV(PD7);
    guard=150; next=7; age=255;
}
void EVENT_USB_Device_ControlRequest(void) {
    CDC_Device_ProcessControlRequest(&serial);
    if(USB_ControlRequest.wLength<=8 || (USB_ControlRequest.bmRequestType & REQDIR_DEVICETOHOST))
        HID_Device_ProcessControlRequest(&stick);
}
bool CALLBACK_HID_Device_CreateHIDReport(USB_ClassInfo_HID_Device_t *const h,
    uint8_t *const id,const uint8_t type,void *data,uint16_t *const len) {
    *len=5;
    memcpy(data,type==HID_REPORT_ITEM_Feature ? frame+1 : (age<150?axes:neutral),5);
    return true;
}
void CALLBACK_HID_Device_ProcessHIDReport(USB_ClassInfo_HID_Device_t *const h,
    const uint8_t id,const uint8_t type,const void *data,const uint16_t len) {
    if(type!=HID_REPORT_ITEM_Feature || id || len!=5 || next!=7 || guard || opened() || age>=150) return;
    memcpy(frame+1,data,5);
    frame[6]=checksum(frame);
    next=0;
}
int main(void) {
    MCUSR &= ~_BV(WDRF); wdt_disable(); clock_prescale_set(clock_div_1);
    PORTD |= _BV(PD7); DDRD |= _BV(PD7)|_BV(PD3);
    PORTD |= _BV(PD2);
    UCSR1A=_BV(U2X1); UBRR1=16; // 115200, 8N1, matching Uno Optiboot
    UCSR1C=_BV(UCSZ11)|_BV(UCSZ10);
    UCSR1B=_BV(RXEN1)|_BV(TXEN1)|_BV(RXCIE1);
    USB_Init(); sei();
    for(;;) {
        USB_USBTask();
        if(USB_DeviceState!=DEVICE_STATE_Configured) {tail=head; age=255; next=7; continue;}
        if(UCSR1A & _BV(UDRE1)) {
            int16_t b=CDC_Device_ReceiveByte(&serial);
            if(b>=0) {UDR1=b; guard=200; next=7;}
            else if(next<7 && !guard && !opened()) UDR1=frame[next++];
        }
        if(head!=tail) {
            uint8_t b=queue[tail]; tail=(tail+1)&127;
            if(opened() || guard) {
                CDC_Device_SendByte(&serial,b);
                input.used=0;
            } else if(acceptByte(&input,STICK_SYNC,b)) {
                memcpy(axes,input.data+1,5); age=0;
            }
        }
        CDC_Device_USBTask(&serial);
        HID_Device_USBTask(&stick);
    }
}
