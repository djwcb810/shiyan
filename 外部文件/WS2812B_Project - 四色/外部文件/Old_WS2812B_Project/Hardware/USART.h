#ifndef __USART_H__
#define __USART_H__

#include <stdint.h>

void USART1_Init(uint32_t baudrate);
void USART1_SendString(const char *str);
int USART1_Printf(const char *fmt, ...);

#endif // __USART_H__ 
