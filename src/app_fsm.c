#include "app_fsm.h"

#include "bsp_led.h"

#define STANDBY_TIMEOUT_MS  10000u
#define GAUGE_HOLD_MS        3000u
#define LOW_BATTERY_LEVEL      20u
#define LOW_BATTERY_PWM       125u
#define BLINK_PERIOD_MS      1000u
#define BLINK_ON_MS           500u
#define BREATHE_PERIOD_MS    3200u

static AppState s_state;
static bool     s_power_on;
static bool     s_charger_last;
static uint32_t s_gauge_until;
static uint32_t s_last_activity;
static uint32_t s_now;

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    /* Wrap-safe: true when now is at or after deadline. */
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static bool gauge_is_active(uint32_t now_ms)
{
    return (s_gauge_until != 0u) && !time_reached(now_ms, s_gauge_until);
}

static void render_gauge(uint8_t level)
{
    uint32_t duty = ((uint32_t)level * LED_PWM_MAX) / 100u;

    /* Discharge mapping requested by the task: 50% -> PWM 250. */
    LED_SetAll((uint16_t)duty);
}

static void render_charge(uint8_t level)
{
    uint32_t lit = ((uint32_t)level + 19u) / 20u; /* 1..5, 20% per LED */
    uint8_t i;

    if (lit == 0u) {
        lit = 1u; /* show at least LED1 while charging at 0% */
    }
    if (lit > LED_COUNT) {
        lit = LED_COUNT;
    }

    for (i = 0; i < LED_COUNT; ++i) {
        LED_SetOne(i, (i < lit) ? LED_PWM_MAX : 0u);
    }
}

static void render_low_battery(uint32_t now_ms)
{
    uint16_t duty = ((now_ms % BLINK_PERIOD_MS) < BLINK_ON_MS)
                        ? LOW_BATTERY_PWM
                        : 0u;

    LED_SetAll(duty);
}

static void render_standby(uint32_t now_ms)
{
    uint32_t phase = now_ms % BREATHE_PERIOD_MS;
    uint32_t half = BREATHE_PERIOD_MS / 2u;
    uint32_t duty;

    if (phase < half) {
        duty = (phase * LED_PWM_MAX) / half;
    } else {
        duty = ((BREATHE_PERIOD_MS - phase) * LED_PWM_MAX) / half;
    }

    LED_SetAll((uint16_t)duty);
}

void App_Init(uint32_t now_ms)
{
    s_state = APP_STATE_SHUTDOWN;
    s_power_on = false;
    s_charger_last = false;
    s_gauge_until = 0u;
    s_last_activity = now_ms;
    s_now = now_ms;

    LED_Init();
}

void App_Update(bool charging, uint8_t battery_level,
                bool key_down, KeyEvent key_event, uint32_t now_ms)
{
    s_now = now_ms;

    if (battery_level > 100u) {
        battery_level = 100u;
    }

    /* Any key activity keeps the device out of standby. */
    if (key_down) {
        s_last_activity = now_ms;
    }

    if (key_event == KEY_EVENT_SHORT) {
        s_last_activity = now_ms;
        if (!charging) {
            s_gauge_until = now_ms + GAUGE_HOLD_MS;
        }
    } else if (key_event == KEY_EVENT_LONG) {
        s_power_on = !s_power_on;
        s_last_activity = now_ms;
        s_gauge_until = s_power_on ? (now_ms + GAUGE_HOLD_MS) : 0u;
    }

    /* Charger insertion/removal is an event, not a level. */
    if (charging != s_charger_last) {
        s_charger_last = charging;
        s_last_activity = now_ms;
        if (charging) {
            s_gauge_until = 0u;
        } else if (s_power_on) {
            s_gauge_until = now_ms + GAUGE_HOLD_MS;
        }
    }

    /* Charging has priority over off/on and over the gauge. */
    if (charging) {
        s_state = APP_STATE_CHARGING;
        render_charge(battery_level);
        return;
    }

    if (!s_power_on) {
        s_state = APP_STATE_SHUTDOWN;
        if (gauge_is_active(now_ms)) {
            render_gauge(battery_level);
        } else {
            LED_Off();
        }
        return;
    }

    /* A short press shows the gauge for 3 s without leaving the main state. */
    if (gauge_is_active(now_ms)) {
        s_state = APP_STATE_DISCHARGING;
        render_gauge(battery_level);
        return;
    }

    /* Low battery is a condition, not a fifth main state: keep blinking. */
    if ((uint32_t)(now_ms - s_last_activity) >= STANDBY_TIMEOUT_MS &&
        battery_level >= LOW_BATTERY_LEVEL) {
        s_state = APP_STATE_STANDBY;
        render_standby(now_ms);
        return;
    }

    s_state = APP_STATE_DISCHARGING;
    if (battery_level < LOW_BATTERY_LEVEL) {
        render_low_battery(now_ms);
    } else {
        render_gauge(battery_level);
    }
}

AppState App_GetState(void)
{
    return s_state;
}

const char *App_StateName(AppState state)
{
    switch (state) {
    case APP_STATE_SHUTDOWN:    return "SHUTDOWN";
    case APP_STATE_CHARGING:    return "CHARGING";
    case APP_STATE_DISCHARGING: return "DISCHARGING";
    case APP_STATE_STANDBY:     return "STANDBY";
    default:                    return "UNKNOWN";
    }
}

bool App_GaugeActive(void)
{
    return (s_state != APP_STATE_CHARGING) && gauge_is_active(s_now);
}
