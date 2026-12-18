#include "CppUTest/TestHarness.h"

#include <string.h>

/*
 * Screen text: turns the UI state into the two lines of text shown on the OLED. No pixels, no hardware.
 *
 * Expects main/view/view.h and view.c (view.h includes ../ui/ui.h for UiScreen):
 *
 *   typedef struct {
 *       UiScreen screen;
 *       int menuIndex;         // UiFeature highlighted in the menu
 *       int lightsHighlight;   // 1 = ON highlighted, 0 = OFF highlighted
 *       int tempShown;         // degrees on the temp screen
 *       int hour;              // 0..23, or -1 when the time is not known yet
 *       int minute;            // 0..59
 *   } ViewInput;
 *
 *   typedef struct {
 *       char title[17];        // top line, may be empty
 *       char body[17];         // main line
 *   } ViewText;                // both are NUL-terminated and at most 16 characters (128 px / 8 px per char)
 *
 *   ViewText viewRender(const ViewInput* in);
 *
 * The test Makefile must list view_tdd.cpp and view/view.c.
 */

extern "C" {
    #include "../main/ui/ui.h"
    #include "../main/view/view.h"
}

static const size_t MAX_COLS = 16;

TEST_GROUP(ViewGroup)
{
    ViewInput in;

    void setup()
    {
        in.screen = UI_SCREEN_IDLE;
        in.menuIndex = UI_FEATURE_LIGHTS;
        in.lightsHighlight = 0;
        in.tempShown = 70;
        in.hour = 14;
        in.minute = 5;
    }
};

// Pins down: the idle screen shows the time as HH:MM on 24 hours, with leading zeros.
TEST(ViewGroup, IdleShowsTheTimeWithLeadingZeros)
{
    in.screen = UI_SCREEN_IDLE;
    in.hour = 9;
    in.minute = 7;
    STRCMP_EQUAL("09:07", viewRender(&in).body);
}

// Pins down: two-digit hour and minute need no padding.
TEST(ViewGroup, IdleShowsATwoDigitTime)
{
    in.screen = UI_SCREEN_IDLE;
    in.hour = 14;
    in.minute = 35;
    STRCMP_EQUAL("14:35", viewRender(&in).body);
}

// Pins down: midnight and the last minute of the day.
TEST(ViewGroup, IdleShowsMidnightAndTheLastMinute)
{
    in.screen = UI_SCREEN_IDLE;
    in.hour = 0;
    in.minute = 0;
    STRCMP_EQUAL("00:00", viewRender(&in).body);
    in.hour = 23;
    in.minute = 59;
    STRCMP_EQUAL("23:59", viewRender(&in).body);
}

// DESIGN CALL (veto me): hour = -1 means the clock has not been set yet (no time from the network), so the
// screen shows dashes instead of a wrong time.
TEST(ViewGroup, IdleShowsDashesWhenTheTimeIsNotKnown)
{
    in.screen = UI_SCREEN_IDLE;
    in.hour = -1;
    in.minute = 0;
    STRCMP_EQUAL("--:--", viewRender(&in).body);
}

// Pins down: the idle screen has no title, just the time.
TEST(ViewGroup, IdleHasNoTitle)
{
    in.screen = UI_SCREEN_IDLE;
    STRCMP_EQUAL("", viewRender(&in).title);
}

// Pins down: the menu screen is titled MENU.
TEST(ViewGroup, MenuHasTheTitleMenu)
{
    in.screen = UI_SCREEN_MENU;
    STRCMP_EQUAL("MENU", viewRender(&in).title);
}

// Pins down: the menu shows the highlighted entry between a left and a right arrow.
TEST(ViewGroup, MenuShowsLightsBetweenArrows)
{
    in.screen = UI_SCREEN_MENU;
    in.menuIndex = UI_FEATURE_LIGHTS;
    STRCMP_EQUAL("<  LIGHTS  >", viewRender(&in).body);
}

// Pins down: same for TEMP. Both bodies are 12 characters wide so the arrows stay in place.
TEST(ViewGroup, MenuShowsTempBetweenArrows)
{
    in.screen = UI_SCREEN_MENU;
    in.menuIndex = UI_FEATURE_TEMP;
    STRCMP_EQUAL("<   TEMP   >", viewRender(&in).body);
}

// Pins down: the lights screen is titled LIGHTS.
TEST(ViewGroup, LightsScreenHasTheTitleLights)
{
    in.screen = UI_SCREEN_LIGHTS;
    STRCMP_EQUAL("LIGHTS", viewRender(&in).title);
}

// DESIGN CALL (veto me): the lights screen shows OFF on the left and ON on the right. The highlighted option
// is in square brackets and the other one is bare, separated by two spaces.
TEST(ViewGroup, LightsScreenBracketsOnWhenOnIsHighlighted)
{
    in.screen = UI_SCREEN_LIGHTS;
    in.lightsHighlight = 1;
    STRCMP_EQUAL("OFF  [ON]", viewRender(&in).body);
}

// Pins down: the other way round, with OFF highlighted.
TEST(ViewGroup, LightsScreenBracketsOffWhenOffIsHighlighted)
{
    in.screen = UI_SCREEN_LIGHTS;
    in.lightsHighlight = 0;
    STRCMP_EQUAL("[OFF]  ON", viewRender(&in).body);
}

// Pins down: the temp screen is titled TEMP.
TEST(ViewGroup, TempScreenHasTheTitleTemp)
{
    in.screen = UI_SCREEN_TEMP;
    STRCMP_EQUAL("TEMP", viewRender(&in).title);
}

// DESIGN CALL (veto me): the temp screen shows the number, a space and F (Fahrenheit). A degree sign is not
// plain ASCII, so it is not used.
TEST(ViewGroup, TempScreenShowsTheShownDegrees)
{
    in.screen = UI_SCREEN_TEMP;
    in.tempShown = 72;
    STRCMP_EQUAL("72 F", viewRender(&in).body);
    in.tempShown = 60;
    STRCMP_EQUAL("60 F", viewRender(&in).body);
    in.tempShown = 85;
    STRCMP_EQUAL("85 F", viewRender(&in).body);
}

// Pins down: each screen only looks at its own fields. The lights screen ignores the temperature and the
// menu index, and the temp screen ignores the lights highlight.
TEST(ViewGroup, ScreensIgnoreFieldsThatBelongToOtherScreens)
{
    in.screen = UI_SCREEN_LIGHTS;
    in.lightsHighlight = 1;
    in.tempShown = 85;
    in.menuIndex = UI_FEATURE_TEMP;
    in.hour = 23;
    STRCMP_EQUAL("OFF  [ON]", viewRender(&in).body);

    in.screen = UI_SCREEN_TEMP;
    in.tempShown = 66;
    in.lightsHighlight = 0;
    STRCMP_EQUAL("66 F", viewRender(&in).body);
}

// Pins down: every line of every screen fits on the 16-column display.
TEST(ViewGroup, EveryLineFitsOnTheDisplay)
{
    UiScreen screens[4] = { UI_SCREEN_IDLE, UI_SCREEN_MENU, UI_SCREEN_LIGHTS, UI_SCREEN_TEMP };
    for (int s = 0; s < 4; s++) {
        for (int feature = 0; feature < 2; feature++) {
            for (int highlight = 0; highlight < 2; highlight++) {
                in.screen = screens[s];
                in.menuIndex = feature;
                in.lightsHighlight = highlight;
                in.tempShown = 85;
                in.hour = 23;
                in.minute = 59;
                ViewText t = viewRender(&in);
                CHECK(strlen(t.title) <= MAX_COLS);
                CHECK(strlen(t.body) <= MAX_COLS);
            }
        }
    }
}
