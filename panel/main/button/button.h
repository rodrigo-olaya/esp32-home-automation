#pragma once

#include <stdint.h>

typedef enum {
    DOWN = 0,
    UP
} buttonState_t;

// What one poll can report
typedef enum {
    BUTTON_NONE,        // nothing happened
    BUTTON_CLICK,       // short press, released
    BUTTON_LONG_PRESS,  // held past the threshold
} ButtonEvent;

void buttonInit(uint8_t level);
ButtonEvent buttonUpdate(uint8_t level, uint32_t now);
