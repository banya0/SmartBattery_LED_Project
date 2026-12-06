#ifndef BSP_LED_H
#define BSP_LED_H

#include <stdint.h>

#define LED_COUNT       5u
#define LED_PWM_MAX     500u

/* 5-channel PWM abstraction. duty range: 0..500. */
void LED_Init(void);
void LED_SetAll(uint16_t duty);
void LED_SetOne(uint8_t index, uint16_t duty);
void LED_Off(void);
uint16_t LED_Get(uint8_t index);

#endif /* BSP_LED_H */
