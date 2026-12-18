#pragma once

#include <stdint.h>
#include "../button/button.h"

#define MAX_TEMP 85
#define MIN_TEMP 60

typedef enum {
    UI_SCREEN_IDLE,
    UI_SCREEN_MENU,
    UI_SCREEN_LIGHTS,
    UI_SCREEN_TEMP,
} UiScreen;

// The menu entries, in menu order
typedef enum {
    UI_FEATURE_LIGHTS,
    UI_FEATURE_TEMP,
} UiFeature;

typedef enum {
    UI_CMD_NONE,
    UI_CMD_SET_LIGHTS,      // value: 1 on, 0 off
    UI_CMD_SET_SETPOINT,    // value: degrees
} UiCommandType;

typedef struct {
    UiCommandType type;
    int value;
} UiCommand;

void      uiInit(void);
void      uiSetLightsState(int on);
void      uiSetSetpoint(int degrees);
UiCommand uiOnRotate(int8_t dir, uint32_t nowMs);
UiCommand uiOnButton(ButtonEvent e, uint32_t nowMs);
void      uiTick(uint32_t nowMs);

UiScreen  uiScreen(void);
int       uiMenuIndex(void);
int       uiLightsHighlight(void);
int       uiTempShown(void);
