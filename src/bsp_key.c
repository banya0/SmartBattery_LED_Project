#include "bsp_key.h"

#define KEY_DEBOUNCE_MS  20u
#define KEY_SHORT_MS     200u
#define KEY_LONG_MS      1500u

void Key_Init(Key_t *key, bool raw_pressed, uint32_t now_ms)
{
    key->initialized   = true;
    key->raw           = raw_pressed;
    key->stable        = raw_pressed;
    key->raw_change_ms = now_ms;
    key->press_start_ms = now_ms;
    key->short_fired   = false;
    key->long_fired    = false;
}

KeyEvent Key_Update(Key_t *key, bool raw_pressed, uint32_t now_ms)
{
    uint32_t held_ms;

    if (!key->initialized) {
        Key_Init(key, raw_pressed, now_ms);
    }

    /* 1. Sample the pin and remember when it last changed. */
    if (raw_pressed != key->raw) {
        key->raw = raw_pressed;
        key->raw_change_ms = now_ms;
    }

    /* 2. Accept a new level only after it stays stable for 20 ms. */
    if (key->stable != key->raw &&
        (uint32_t)(now_ms - key->raw_change_ms) >= KEY_DEBOUNCE_MS) {
        key->stable = key->raw;
        if (key->stable) {
            key->press_start_ms = now_ms;
            key->short_fired = false;
            key->long_fired = false;
        } else {
            /* Short click is reported on release, not while still holding. */
            held_ms = now_ms - key->press_start_ms;
            if (!key->long_fired && held_ms >= KEY_LONG_MS) {
                key->long_fired = true;
                return KEY_EVENT_LONG;
            }
            if (!key->long_fired && !key->short_fired &&
                held_ms >= KEY_SHORT_MS) {
                key->short_fired = true;
                return KEY_EVENT_SHORT;
            }
        }
    }

    if (!key->stable) {
        return KEY_EVENT_NONE;
    }

    held_ms = now_ms - key->press_start_ms;

    /* 3. Long press wins if the key is still held at 1.5 s. */
    if (!key->long_fired && held_ms >= KEY_LONG_MS) {
        key->long_fired = true;
        return KEY_EVENT_LONG;
    }

    return KEY_EVENT_NONE;
}

bool Key_IsDown(const Key_t *key)
{
    return key->stable;
}
