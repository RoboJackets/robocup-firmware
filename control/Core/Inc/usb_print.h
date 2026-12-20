#ifndef USB_PRINT_H
#define USB_PRINT_H

#ifdef __cplusplus
extern "C" {
#endif

void USB_Print_Init(void);
void TaskUSB(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* USB_PRINT_H */