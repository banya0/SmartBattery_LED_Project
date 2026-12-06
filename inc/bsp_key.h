#ifndef BSP_KEY_H
#define BSP_KEY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_SHORT,
    KEY_EVENT_LONG
} KeyEvent;

typedef struct {
    bool     initialized;
    bool     raw;
    bool     stable;
    uint32_t raw_change_ms;
    uint32_t press_start_ms;
    bool     short_fired;
    bool     long_fired;
} Key_t;

void     Key_Init(Key_t *key, bool raw_pressed, uint32_t now_ms);
KeyEvent Key_Update(Key_t *key, bool raw_pressed, uint32_t now_ms);
bool     Key_IsDown(const Key_t *key);

#endif /* BSP_KEY_H */
