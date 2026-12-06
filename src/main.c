#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

#include "app_fsm.h"
#include "bsp_key.h"
#include "bsp_led.h"

#define DEMO_END_MS 40000u
#define TICK_MS        10u

/*
 * Simulated hardware inputs. In a real board:
 *   level    <- battery voltage -> percent
 *   charging <- CHRG pin (active low)
 *   key_raw  <- POWER key (active low, debounced by Key_Update)
 */
static void scenario(uint32_t t, uint8_t *level, bool *charging, bool *key_raw)
{
    *level = 50u;
    *charging = false;
    *key_raw = false;

    if (t < 500u) {
        *level = 50u;                         /* off */
    } else if (t < 800u) {
        *level = 50u;                         /* short press */
        *key_raw = true;
    } else if (t < 4300u) {
        *level = 50u;                         /* gauge, then off */
    } else if (t < 5900u) {
        *level = 50u;                         /* long press -> power on */
        *key_raw = true;
    } else if (t < 10000u) {
        *level = 60u;                         /* discharging */
    } else if (t < 13000u) {
        *level = 15u;                         /* low battery blink */
    } else if (t < 18000u) {
        *level = 60u;                         /* idle -> standby at 15.8 s */
    } else if (t < 22000u) {
        *level = 35u;
        *charging = true;                     /* charger inserted at 18 s */
    } else if (t < 26000u) {
        *level = 60u;
        *charging = true;
    } else if (t < 30000u) {
        *level = 80u;
        *charging = true;
    } else if (t < 34000u) {
        *level = 100u;
        *charging = true;                     /* full */
    } else if (t < 37000u) {
        *level = 100u;                        /* unplug -> gauge for 3 s */
    } else if (t < 38600u) {
        *level = 100u;                        /* long press -> power off */
        *key_raw = true;
    } else {
        *level = 100u;                        /* off */
    }
}

static void print_frame(uint32_t now_ms, uint8_t level, bool charging)
{
    const char *state_name;
    uint8_t i;

    state_name = App_GaugeActive() ? "GAUGE" : App_StateName(App_GetState());

    printf("%6lu ms  %-11s  %3u%%  CHG:%s  PWM:",
           (unsigned long)now_ms,
           state_name,
           (unsigned int)level,
           charging ? "YES" : "NO");

    for (i = 0; i < LED_COUNT; ++i) {
        printf(" %3u", (unsigned int)LED_Get(i));
    }
    printf("\n");
}

int main(void)
{
    Key_t key;
    uint32_t now_ms;
    uint8_t i;

    App_Init(0u);
    Key_Init(&key, false, 0u);

    printf("Five-LED battery / charging indicator - host simulation\n");
    printf("time       state        level charger pwm1 pwm2 pwm3 pwm4 pwm5\n");
    printf("----------------------------------------------------------------\n");

    for (now_ms = 0u; now_ms <= DEMO_END_MS; now_ms += TICK_MS) {
        uint8_t level;
        bool charging;
        bool key_raw;
        KeyEvent event;

        scenario(now_ms, &level, &charging, &key_raw);
        event = Key_Update(&key, key_raw, now_ms);
        App_Update(charging, level, Key_IsDown(&key), event, now_ms);

        if ((now_ms % 500u) == 0u) {
            print_frame(now_ms, level, charging);
        }

        for (i = 0; i < LED_COUNT; ++i) {
            if (LED_Get(i) > LED_PWM_MAX) {
                fprintf(stderr, "PWM out of range at %lu ms\n",
                        (unsigned long)now_ms);
                return 1;
            }
        }
    }

    return 0;
}
