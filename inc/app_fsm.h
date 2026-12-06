#ifndef APP_FSM_H
#define APP_FSM_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

typedef enum {
    APP_STATE_SHUTDOWN = 0,
    APP_STATE_CHARGING,
    APP_STATE_DISCHARGING,
    APP_STATE_STANDBY
} AppState;

void        App_Init(uint32_t now_ms);
void        App_Update(bool charging, uint8_t battery_level,
                       bool key_down, KeyEvent key_event, uint32_t now_ms);
AppState    App_GetState(void);
const char *App_StateName(AppState state);
bool        App_GaugeActive(void);

#endif /* APP_FSM_H */
