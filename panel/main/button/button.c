#include "button.h"

static buttonState_t currState;
static uint32_t actionStart;
static uint8_t pressDetected;
static uint8_t isStable;
static uint32_t lastRecordedChange;
static uint8_t lastLevel;

void buttonInit(uint8_t level) {
    currState = level;
    isStable = 0;
    lastLevel = level;
    if (level == 0) {
        pressDetected = 1;
    }
    else {
        pressDetected = 0;
    }
}

ButtonEvent buttonUpdate(uint8_t level, uint32_t now) {
    if (level != lastLevel) { lastLevel = level; lastRecordedChange = now; }
    isStable = (now - lastRecordedChange >= 20);

    if (isStable == 0) return BUTTON_NONE;

    if (lastLevel == 1) {
        if (currState == 1) {
            return BUTTON_NONE;
        }
        else if (currState == 0 && pressDetected != 1) {
            lastRecordedChange = now;
            isStable = 0;
            currState = 1;
            pressDetected = 1;
            return BUTTON_CLICK;
        }
        currState = 1;
    }
    else if (lastLevel == 0) {
        if (currState == 1) {
            actionStart = lastRecordedChange;
            currState = 0;
            pressDetected = 0;
            lastRecordedChange = now;
            isStable = 0;
        }
        else if (currState == 0 && now - actionStart >= 600 && pressDetected != 1){
            pressDetected = 1;
            return BUTTON_LONG_PRESS;
        }
        currState = 0;
    }
    return BUTTON_NONE;
}