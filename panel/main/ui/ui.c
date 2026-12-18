#include "ui.h"

#define TIMEOUT_MS 10000

static UiScreen uiState;
static UiFeature uiFeature;
static uint32_t lastMovementAt;

static int lightState;
static int thermistorTemp;

static int highlightedLightState;
static int shownTemp;

static UiCommand noCommand(void) {
    UiCommand c = { UI_CMD_NONE, 0 };
    return c;
}

void uiInit(void) {
    uiState = UI_SCREEN_IDLE;
    uiFeature = UI_FEATURE_LIGHTS;
    shownTemp = thermistorTemp;
}

void uiSetLightsState(int on) {
    lightState = on;
}

void uiSetSetpoint(int degrees) {
    thermistorTemp = degrees;
}

UiCommand uiOnRotate(int8_t dir, uint32_t nowMs) {
    UiCommand uiCommand = noCommand();

    if (uiState == UI_SCREEN_MENU) {
        uiFeature = (uiFeature == UI_FEATURE_LIGHTS) ? UI_FEATURE_TEMP : UI_FEATURE_LIGHTS;
    }
    else if (uiState == UI_SCREEN_LIGHTS) {
        if (dir == -1) {
            highlightedLightState = 0;
        }
        else if (dir == 1) {
            highlightedLightState = 1;
        }
    }
    else if (uiState == UI_SCREEN_TEMP) {
        if (dir == -1 && shownTemp > MIN_TEMP) {
            shownTemp--;
        }
        else if (dir == 1 && shownTemp < MAX_TEMP) {
            shownTemp++;
        }
    }

    lastMovementAt = nowMs;
    return uiCommand;
}

UiCommand uiOnButton(ButtonEvent e, uint32_t nowMs) {
    UiCommand uiCommand = noCommand();

    if (e == BUTTON_NONE) return uiCommand;

    if (uiState == UI_SCREEN_IDLE) {
        if (e == BUTTON_CLICK) {
            uiState = UI_SCREEN_MENU;
            uiFeature = UI_FEATURE_LIGHTS;
        }
    }
    else if (uiState == UI_SCREEN_MENU) {
        if (e == BUTTON_LONG_PRESS) {
            uiState = UI_SCREEN_IDLE;
            uiFeature = UI_FEATURE_LIGHTS;
        }
        else if (uiFeature == UI_FEATURE_LIGHTS) {
            uiState = UI_SCREEN_LIGHTS;
            highlightedLightState = lightState;
        }
        else if (uiFeature == UI_FEATURE_TEMP) {
            uiState = UI_SCREEN_TEMP;
            shownTemp = thermistorTemp;
        }
    }
    else if (uiState == UI_SCREEN_LIGHTS) {
        if (e == BUTTON_LONG_PRESS) {
            uiState = UI_SCREEN_MENU;
        }
        else if (highlightedLightState != lightState) {
            uiCommand.type = UI_CMD_SET_LIGHTS;
            uiCommand.value = highlightedLightState;
        }
    }
    else if (uiState == UI_SCREEN_TEMP) {
        if (e == BUTTON_LONG_PRESS) {
            shownTemp = thermistorTemp;
            uiState = UI_SCREEN_MENU;
        }
        else if (shownTemp != thermistorTemp) {
            uiCommand.type = UI_CMD_SET_SETPOINT;
            uiCommand.value = shownTemp;
        }
    }

    lastMovementAt = nowMs;
    return uiCommand;
}

void uiTick(uint32_t nowMs) {
    if (nowMs - lastMovementAt >= TIMEOUT_MS) {
        uiState = UI_SCREEN_IDLE;
    }
}

UiScreen uiScreen(void) {
    return uiState;
}

int uiMenuIndex(void) {
    return (int)uiFeature;
}

int uiLightsHighlight(void) {
    return highlightedLightState;
}

int uiTempShown(void) {
    return shownTemp;
}
