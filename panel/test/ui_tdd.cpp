#include "CppUTest/TestHarness.h"

#include <stdint.h>

/*
 * Panel UI logic: knob events in, screen state and commands out. No drawing, no hardware.
 *
 * Expects main/ui/ui.h and ui.c (ui.h includes ../button/button.h for ButtonEvent):
 *
 *   typedef enum { UI_SCREEN_IDLE, UI_SCREEN_MENU, UI_SCREEN_LIGHTS, UI_SCREEN_TEMP } UiScreen;
 *   typedef enum { UI_FEATURE_LIGHTS, UI_FEATURE_TEMP } UiFeature;       // the menu entries, in this order
 *   typedef enum { UI_CMD_NONE, UI_CMD_SET_LIGHTS, UI_CMD_SET_SETPOINT } UiCommandType;
 *   typedef struct { UiCommandType type; int value; } UiCommand;       // SET_LIGHTS: 1 on, 0 off; SET_SETPOINT: degrees
 *
 *   void      uiInit(void);                                   // starts idle
 *   void      uiSetLightsState(int on);                       // what the light really is now (1 on, 0 off)
 *   void      uiSetSetpoint(int degrees);                     // what the thermostat setpoint really is now
 *   UiCommand uiOnRotate(int8_t dir, uint32_t nowMs);         // dir is +1 or -1, one detent
 *   UiCommand uiOnButton(ButtonEvent e, uint32_t nowMs);      // BUTTON_NONE is allowed and means "no input"
 *   void      uiTick(uint32_t nowMs);                         // called every poll, handles the inactivity timeout
 *
 *   UiScreen  uiScreen(void);          // which screen is showing
 *   int       uiMenuIndex(void);       // which UiFeature is showing in the menu
 *   int       uiLightsHighlight(void); // on the lights screen: 1 = ON is highlighted, 0 = OFF is highlighted
 *   int       uiTempShown(void);       // on the temp screen: the degrees on screen (may differ from the real setpoint)
 *
 * The test Makefile must list ui_tdd.cpp and ui/ui.c.
 */

extern "C" {
    #include "../main/button/button.h"
    #include "../main/ui/ui.h"
}

static const uint32_t TIMEOUT_MS = 10000;
static const int TEMP_MIN = 60;
static const int TEMP_MAX = 85;

TEST_GROUP(UiGroup)
{
    uint32_t now;
    UiCommand cmd;

    void setup()
    {
        now = 1000;
        uiInit();
        uiSetLightsState(0);
        uiSetSetpoint(70);
        cmd.type = UI_CMD_NONE;
        cmd.value = 0;
    }

    void at(uint32_t ms)      { now = ms; }
    void rotate(int8_t dir)   { cmd = uiOnRotate(dir, now); }
    void click()              { cmd = uiOnButton(BUTTON_CLICK, now); }
    void longPress()          { cmd = uiOnButton(BUTTON_LONG_PRESS, now); }

    int screen()    { return (int)uiScreen(); }
    int cmdType()   { return (int)cmd.type; }

    // idle -> menu (on LIGHTS) -> lights screen
    void openLights() { click(); click(); }
    // idle -> menu -> TEMP entry -> temp screen
    void openTemp()   { click(); rotate(1); click(); }
};

// Pins down: the panel starts on the idle (clock) screen.
TEST(UiGroup, StartsIdle)
{
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}

// Pins down: turning the knob on the idle screen does nothing.
TEST(UiGroup, RotatingWhileIdleDoesNothing)
{
    rotate(1);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
    rotate(-1);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: a long press on the idle screen does nothing, there is no "back" from idle.
TEST(UiGroup, LongPressWhileIdleDoesNothing)
{
    longPress();
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: a click on the idle screen opens the menu, on the first entry, and sends nothing.
TEST(UiGroup, ClickInIdleOpensTheMenuOnLights)
{
    click();
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    CHECK_EQUAL((int)UI_FEATURE_LIGHTS, uiMenuIndex());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: turning clockwise in the menu moves to the next entry.
TEST(UiGroup, MenuClockwiseMovesToTemp)
{
    click();
    rotate(1);
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    CHECK_EQUAL((int)UI_FEATURE_TEMP, uiMenuIndex());
}

// DESIGN CALL (veto me): the menu wraps around. Clockwise past the last entry goes back to the first.
TEST(UiGroup, MenuWrapsForwardFromLastToFirst)
{
    click();
    rotate(1);
    rotate(1);
    CHECK_EQUAL((int)UI_FEATURE_LIGHTS, uiMenuIndex());
}

// DESIGN CALL (veto me): counter-clockwise from the first entry wraps to the last.
TEST(UiGroup, MenuWrapsBackwardFromFirstToLast)
{
    click();
    rotate(-1);
    CHECK_EQUAL((int)UI_FEATURE_TEMP, uiMenuIndex());
}

// Pins down: a long press in the menu is "back", which from the menu means idle.
TEST(UiGroup, LongPressInMenuGoesToIdle)
{
    click();
    longPress();
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}

// Pins down: a click on LIGHTS opens the lights screen with the CURRENT state highlighted. Light is on here.
TEST(UiGroup, LightsScreenOpensHighlightingOnWhenTheLightIsOn)
{
    uiSetLightsState(1);
    openLights();
    CHECK_EQUAL((int)UI_SCREEN_LIGHTS, screen());
    CHECK_EQUAL(1, uiLightsHighlight());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: same, with the light off.
TEST(UiGroup, LightsScreenOpensHighlightingOffWhenTheLightIsOff)
{
    uiSetLightsState(0);
    openLights();
    CHECK_EQUAL((int)UI_SCREEN_LIGHTS, screen());
    CHECK_EQUAL(0, uiLightsHighlight());
}

// DESIGN CALL (veto me): left/right on the lights screen moves the highlight between OFF (left) and ON (right).
// It does not toggle, and it stops at the ends: clockwise always ends on ON, counter-clockwise on OFF.
TEST(UiGroup, LightsClockwiseHighlightsOnAndStaysThere)
{
    uiSetLightsState(0);
    openLights();
    rotate(1);
    CHECK_EQUAL(1, uiLightsHighlight());
    rotate(1);
    CHECK_EQUAL(1, uiLightsHighlight());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: counter-clockwise highlights OFF and stays there.
TEST(UiGroup, LightsCounterClockwiseHighlightsOffAndStaysThere)
{
    uiSetLightsState(1);
    openLights();
    rotate(-1);
    CHECK_EQUAL(0, uiLightsHighlight());
    rotate(-1);
    CHECK_EQUAL(0, uiLightsHighlight());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: moving the highlight only previews it. Nothing is sent until the click.
TEST(UiGroup, ClickOnANewLightsOptionSendsItAndStaysOnTheLightsScreen)
{
    uiSetLightsState(0);
    openLights();
    rotate(1);
    click();
    CHECK_EQUAL((int)UI_CMD_SET_LIGHTS, cmdType());
    CHECK_EQUAL(1, cmd.value);
    CHECK_EQUAL((int)UI_SCREEN_LIGHTS, screen());
}

// Pins down: turning the light off works the same way, with value 0.
TEST(UiGroup, ClickOnOffWhileTheLightIsOnSendsOff)
{
    uiSetLightsState(1);
    openLights();
    rotate(-1);
    click();
    CHECK_EQUAL((int)UI_CMD_SET_LIGHTS, cmdType());
    CHECK_EQUAL(0, cmd.value);
}

// Pins down: clicking the option that is already active sends nothing.
TEST(UiGroup, ClickOnTheCurrentLightsOptionSendsNothing)
{
    uiSetLightsState(1);
    openLights();
    click();
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
    CHECK_EQUAL((int)UI_SCREEN_LIGHTS, screen());
}

// Pins down: a long press on the lights screen goes back one level, to the menu, still on LIGHTS.
TEST(UiGroup, LongPressOnLightsGoesBackToTheMenuOnLights)
{
    openLights();
    longPress();
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    CHECK_EQUAL((int)UI_FEATURE_LIGHTS, uiMenuIndex());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: an unsent highlight is thrown away. Reopening shows the real state again.
TEST(UiGroup, LightsHighlightIsResetWhenTheScreenIsReopened)
{
    uiSetLightsState(0);
    openLights();
    rotate(1);
    longPress();
    click();
    CHECK_EQUAL((int)UI_SCREEN_LIGHTS, screen());
    CHECK_EQUAL(0, uiLightsHighlight());
}

// Pins down: a click on TEMP opens the temp screen showing the current setpoint.
TEST(UiGroup, TempScreenOpensShowingTheCurrentSetpoint)
{
    openTemp();
    CHECK_EQUAL((int)UI_SCREEN_TEMP, screen());
    CHECK_EQUAL(70, uiTempShown());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: the value shown comes from what the thermostat reported, not from a stale copy.
TEST(UiGroup, TempScreenShowsASetpointThatChangedWhileIdle)
{
    uiSetSetpoint(72);
    openTemp();
    CHECK_EQUAL(72, uiTempShown());
}

// Pins down: each detent changes the shown value by one degree, clockwise up, counter-clockwise down.
// Turning only changes what is shown, it sends nothing.
TEST(UiGroup, TempChangesOneDegreePerDetentAndSendsNothing)
{
    openTemp();
    rotate(1);
    CHECK_EQUAL(71, uiTempShown());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
    rotate(1);
    CHECK_EQUAL(72, uiTempShown());
    rotate(-1);
    CHECK_EQUAL(71, uiTempShown());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// DESIGN CALL (veto me): the setpoint is limited to 60..85 degrees (the constants at the top of this file),
// and turning past either end does nothing. Degrees are assumed Fahrenheit.
TEST(UiGroup, TempStopsAtTheUpperLimit)
{
    uiSetSetpoint(TEMP_MAX - 1);
    openTemp();
    rotate(1);
    rotate(1);
    rotate(1);
    CHECK_EQUAL(TEMP_MAX, uiTempShown());
}

// Pins down: same at the lower limit.
TEST(UiGroup, TempStopsAtTheLowerLimit)
{
    uiSetSetpoint(TEMP_MIN + 1);
    openTemp();
    rotate(-1);
    rotate(-1);
    rotate(-1);
    CHECK_EQUAL(TEMP_MIN, uiTempShown());
}

// Pins down: a click sends the shown value as the new setpoint and stays on the temp screen.
TEST(UiGroup, ClickOnTempSendsTheShownValueAndStaysOnTheScreen)
{
    openTemp();
    rotate(1);
    rotate(1);
    click();
    CHECK_EQUAL((int)UI_CMD_SET_SETPOINT, cmdType());
    CHECK_EQUAL(72, cmd.value);
    CHECK_EQUAL((int)UI_SCREEN_TEMP, screen());
}

// Pins down: clicking without having changed the value sends nothing.
TEST(UiGroup, ClickOnTempWithoutChangingItSendsNothing)
{
    openTemp();
    click();
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
    CHECK_EQUAL((int)UI_SCREEN_TEMP, screen());
}

// Pins down: a long press on the temp screen goes back to the menu, still on TEMP, and the unsent edit is gone.
TEST(UiGroup, LongPressOnTempGoesBackToTheMenuOnTemp)
{
    openTemp();
    longPress();
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    CHECK_EQUAL((int)UI_FEATURE_TEMP, uiMenuIndex());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: backing out without clicking discards the edit. Reopening shows the real setpoint.
TEST(UiGroup, UnsentTempEditIsDiscardedWhenGoingBack)
{
    openTemp();
    rotate(1);
    rotate(1);
    rotate(1);
    longPress();
    click();
    CHECK_EQUAL((int)UI_SCREEN_TEMP, screen());
    CHECK_EQUAL(70, uiTempShown());
}

// DESIGN CALL (veto me): leaving the menu all the way to idle, then opening it again, always starts on LIGHTS,
// even if you were on TEMP before.
TEST(UiGroup, MenuAlwaysOpensOnLightsFromIdle)
{
    click();
    rotate(1);
    longPress();
    click();
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    CHECK_EQUAL((int)UI_FEATURE_LIGHTS, uiMenuIndex());
}

// Pins down: the menu times out to idle after 10 s with no input, and not a moment before.
TEST(UiGroup, MenuTimesOutToIdleAfterTenSeconds)
{
    at(1000);
    click();
    uiTick(1000 + TIMEOUT_MS - 1);
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    uiTick(1000 + TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}

// Pins down: the 10 s are counted from the LAST input, so turning the knob keeps the menu alive.
TEST(UiGroup, EveryInputRestartsTheTimeout)
{
    at(1000);
    click();
    at(10000);
    rotate(1);
    uiTick(10000 + TIMEOUT_MS - 1);
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    uiTick(10000 + TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}

// DESIGN CALL (veto me): BUTTON_NONE is not an input, so calling uiOnButton(BUTTON_NONE) on every poll
// must not keep the menu alive.
TEST(UiGroup, NoneButtonEventsDoNotRestartTheTimeout)
{
    at(1000);
    click();
    cmd = uiOnButton(BUTTON_NONE, 5000);
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
    CHECK_EQUAL((int)UI_SCREEN_MENU, screen());
    uiTick(1000 + TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}

// Pins down: a feature screen also times out all the way to idle, and the unsent edit is thrown away.
TEST(UiGroup, TempScreenTimesOutToIdleAndDiscardsTheEdit)
{
    at(1000);
    openTemp();
    rotate(1);
    uiTick(1000 + TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
    openTemp();
    CHECK_EQUAL((int)UI_SCREEN_TEMP, screen());
    CHECK_EQUAL(70, uiTempShown());
}

// Pins down: the lights screen times out the same way, with no command sent.
TEST(UiGroup, LightsScreenTimesOutToIdleWithoutSendingAnything)
{
    at(1000);
    openLights();
    rotate(1);
    uiTick(1000 + TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
    CHECK_EQUAL((int)UI_CMD_NONE, cmdType());
}

// Pins down: ticking while idle changes nothing.
TEST(UiGroup, TickWhileIdleStaysIdle)
{
    uiTick(1000 + 5 * TIMEOUT_MS);
    CHECK_EQUAL((int)UI_SCREEN_IDLE, screen());
}
