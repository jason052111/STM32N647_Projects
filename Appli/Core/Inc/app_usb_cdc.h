#ifndef APP_USB_CDC_H
#define APP_USB_CDC_H

#include <stdint.h>

int32_t app_usb_cdc_start(void);
int32_t app_usb_cdc_is_ready(void);
int32_t app_usb_cdc_write(const void *data, uint32_t length);
void app_usb_cdc_irq_handler(void);

extern volatile int32_t g_991_usb_cdc_state;
extern volatile int32_t g_991_usb_cdc_ready_reason;
extern volatile uint32_t g_991_usb_cdc_tx_count;
extern volatile uint32_t g_991_usb_cdc_irq_count;
extern volatile uint32_t g_991_usb_cdc_last_irq_status;

#endif
