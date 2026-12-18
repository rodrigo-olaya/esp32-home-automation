#include "CppUTest/TestHarness.h"

#include <stdint.h>

/*
 * KY-040 knob button: debounce, click and long press.
 *
 * Expects main/button/button.h and button.c:
 *
 *   typedef enum { BUTTON_NONE, BUTTON_CLICK, BUTTON_LONG_PRESS } ButtonEvent;
 *   void        buttonInit(uint8_t level);                        // level at startup
 *   ButtonEvent buttonUpdate(uint8_t level, uint32_t nowMs);      // call every poll
 *
 * level is the raw SW pin: 1 = released (pull-up), 0 = pressed.
 * nowMs is a millisecond counter that wraps around at UINT32_MAX.
 */

extern "C" {
    #include "../main/button/button.h"
}

static const uint8_t PIN_UP   = 1;
static const uint8_t PIN_DOWN = 0;

static const uint32_t DEBOUNCE_MS   = 20;
static const uint32_t LONG_PRESS_MS = 600;

TEST_GROUP(ButtonGroup)
{
    int clicks;
    int longPresses;
    uint32_t clickAt;
    uint32_t longAt;
    uint32_t now;

    void setup()
    {
        clicks = 0;
        longPresses = 0;
        clickAt = 0;
        longAt = 0;
        now = 1000;
        buttonInit(PIN_UP);
    }

    // Holds the pin at one level for ms milliseconds, polling once per millisecond.
    void hold(uint8_t level, uint32_t ms)
    {
        for (uint32_t i = 0; i < ms; i++, now++) {
            ButtonEvent e = buttonUpdate(level, now);
            if (e == BUTTON_CLICK) {
                clicks++;
                clickAt = now;
            } else if (e == BUTTON_LONG_PRESS) {
                longPresses++;
                longAt = now;
            }
        }
    }

    // Contact bounce: the pin flips every 2 ms, starting at `level`.
    void bounce(uint8_t level)
    {
        for (int i = 0; i < 4; i++) {
            hold(level, 2);
            hold(level == PIN_UP ? PIN_DOWN : PIN_UP, 2);
        }
    }
};

// Pins down: an untouched button reports nothing.
TEST(ButtonGroup, IdleButtonReportsNothing)
{
    hold(PIN_UP, 1000);
    CHECK_EQUAL(0, clicks);
    CHECK_EQUAL(0, longPresses);
}

// DESIGN CALL: a click fires on release, never while the button is still down.
TEST(ButtonGroup, NothingIsReportedWhileAShortPressIsStillHeld)
{
    hold(PIN_DOWN, 100);
    CHECK_EQUAL(0, clicks);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: the click comes once the release has been stable for the debounce time.
TEST(ButtonGroup, ShortPressClicksOnceAfterTheReleaseSettles)
{
    hold(PIN_DOWN, 100);
    uint32_t releasedAt = now;
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, clicks);
    CHECK_EQUAL(releasedAt + DEBOUNCE_MS, clickAt);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: a blip shorter than the debounce time is noise, not a press.
TEST(ButtonGroup, GlitchShorterThanDebounceIsIgnored)
{
    hold(PIN_DOWN, DEBOUNCE_MS - 1);
    hold(PIN_UP, 500);
    CHECK_EQUAL(0, clicks);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: bouncing contacts on both edges still make exactly one click.
TEST(ButtonGroup, BouncyPressAndReleaseGiveOneClick)
{
    bounce(PIN_DOWN);
    hold(PIN_DOWN, 100);
    bounce(PIN_UP);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, clicks);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: each press gets its own click.
TEST(ButtonGroup, TwoShortPressesGiveTwoClicks)
{
    hold(PIN_DOWN, 100);
    hold(PIN_UP, 100);
    hold(PIN_DOWN, 100);
    hold(PIN_UP, 100);
    CHECK_EQUAL(2, clicks);
}

// DESIGN CALL: the long press fires while still held, LONG_PRESS_MS after the pin went down
// (not after the debounce finished).
TEST(ButtonGroup, LongPressFiresWhileHeldAtTheThreshold)
{
    uint32_t pressedAt = now;
    hold(PIN_DOWN, LONG_PRESS_MS + 1);
    CHECK_EQUAL(1, longPresses);
    CHECK_EQUAL(pressedAt + LONG_PRESS_MS, longAt);
    CHECK_EQUAL(0, clicks);
}

// Pins down: holding for a long time gives one event, not a repeating one.
TEST(ButtonGroup, HoldingForSecondsGivesOnlyOneLongPress)
{
    hold(PIN_DOWN, 5000);
    CHECK_EQUAL(1, longPresses);
}

// Pins down: letting go after a long press is not also a click.
TEST(ButtonGroup, ReleaseAfterLongPressGivesNoClick)
{
    hold(PIN_DOWN, LONG_PRESS_MS + 200);
    bounce(PIN_UP);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, longPresses);
    CHECK_EQUAL(0, clicks);
}

// Pins down: just under the threshold is a click, even though the threshold passes
// while the release is still being debounced.
TEST(ButtonGroup, ReleaseJustBeforeTheThresholdIsAClick)
{
    hold(PIN_DOWN, LONG_PRESS_MS - 1);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, clicks);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: a short dropout in the middle of a hold does not restart the long press timer
// and does not produce a click.
TEST(ButtonGroup, GlitchDuringAHoldDoesNotRestartTheTimer)
{
    uint32_t pressedAt = now;
    hold(PIN_DOWN, 100);
    hold(PIN_UP, 5);
    hold(PIN_DOWN, LONG_PRESS_MS);
    CHECK_EQUAL(1, longPresses);
    CHECK_EQUAL(pressedAt + LONG_PRESS_MS, longAt);
    CHECK_EQUAL(0, clicks);
}

// Pins down: after a long press, the next short press is a normal click.
TEST(ButtonGroup, ClickWorksAfterALongPress)
{
    hold(PIN_DOWN, LONG_PRESS_MS + 200);
    hold(PIN_UP, 100);
    hold(PIN_DOWN, 100);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, longPresses);
    CHECK_EQUAL(1, clicks);
}

// DESIGN CALL: a button already down at startup is ignored until it has been released.
TEST(ButtonGroup, ButtonHeldAtStartupIsIgnoredUntilReleased)
{
    buttonInit(PIN_DOWN);
    hold(PIN_DOWN, 1000);
    hold(PIN_UP, 100);
    CHECK_EQUAL(0, clicks);
    CHECK_EQUAL(0, longPresses);

    hold(PIN_DOWN, 100);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, clicks);
}

// Pins down: the millisecond counter wrapping to zero mid-press changes nothing.
TEST(ButtonGroup, ClickWorksAcrossTimerWrap)
{
    now = UINT32_MAX - 50;
    hold(PIN_DOWN, 100);
    hold(PIN_UP, 100);
    CHECK_EQUAL(1, clicks);
    CHECK_EQUAL(0, longPresses);
}

// Pins down: the long press threshold is also measured correctly across the wrap.
TEST(ButtonGroup, LongPressWorksAcrossTimerWrap)
{
    now = UINT32_MAX - 100;
    uint32_t pressedAt = now;
    hold(PIN_DOWN, LONG_PRESS_MS + 1);
    CHECK_EQUAL(1, longPresses);
    CHECK_EQUAL((uint32_t)(pressedAt + LONG_PRESS_MS), longAt);
}
