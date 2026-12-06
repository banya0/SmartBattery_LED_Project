#include "bsp_led.h"

/* In a real target this array would be the timer compare registers. */
static uint16_t pwm_ch[LED_COUNT];

static uint16_t clamp_pwm(uint16_t duty)
{
    return (duty > LED_PWM_MAX) ? LED_PWM_MAX : duty;
}

void LED_Init(void)
{
    uint8_t i;

    for (i = 0; i < LED_COUNT; ++i) {
        pwm_ch[i] = 0;
    }
}

void LED_SetAll(uint16_t duty)
{
    uint8_t i;
    uint16_t value = clamp_pwm(duty);

    for (i = 0; i < LED_COUNT; ++i) {
        pwm_ch[i] = value;
    }
}

void LED_SetOne(uint8_t index, uint16_t duty)
{
    if (index < LED_COUNT) {
        pwm_ch[index] = clamp_pwm(duty);
    }
}

void LED_Off(void)
{
    LED_SetAll(0);
}

uint16_t LED_Get(uint8_t index)
{
    return (index < LED_COUNT) ? pwm_ch[index] : 0;
}
