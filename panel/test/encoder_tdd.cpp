#include "CppUTest/TestHarness.h"

/*
 * KY-040 rotary encoder decoder.
 *
 * Expects main/encoder/encoder.h and encoder.c:
 *
 *   #define ENCODER_STEPS_PER_DETENT 4
 *   void   encoderInit(uint8_t clk, uint8_t dt);     // call once with the idle levels
 *   int8_t encoderUpdate(uint8_t clk, uint8_t dt);   // call every poll with the current levels
 *                                                    // returns +1 / -1 when a detent completes, else 0
 *
 * clk and dt are the raw pin levels, 0 or 1. The knob rests at CLK=1 DT=1 between detents.
 * The sequences below are the ones measured on the real knob with bringup/encoder-check:
 *
 *   one clockwise detent:         (CLK,DT)  11 -> 01 -> 00 -> 10 -> 11
 *   one counter-clockwise detent: (CLK,DT)  11 -> 10 -> 00 -> 01 -> 11
 *
 * Each of those changes is one quarter step, so a detent is four updates. The decoder counts quarter
 * steps and reports one event per detent.
 * The test Makefile must list encoder_tdd.cpp and ../main/encoder/encoder.c.
 */

extern "C" {
    #include "../main/encoder/encoder.h"
}

struct Levels {
    uint8_t clk;
    uint8_t dt;
};

static const Levels REST  = {1, 1};

// Clockwise detent, starting from rest. The last entry is back at rest.
static const Levels CW[4]  = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
// Counter-clockwise detent, starting from rest.
static const Levels CCW[4] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};

TEST_GROUP(EncoderGroup)
{
    void setup()
    {
        encoderInit(REST.clk, REST.dt);
    }

    int8_t feed(Levels l)
    {
        return encoderUpdate(l.clk, l.dt);
    }

    // Feeds a whole detent sequence and returns the sum of every answer, so a test can say
    // "this sequence produced exactly one clockwise event" without caring on which update.
    int feedSequence(const Levels* seq, int n)
    {
        int total = 0;
        for (int i = 0; i < n; i++) {
            total += feed(seq[i]);
        }
        return total;
    }
};

// Pins down: a clean clockwise detent reports exactly one +1.
TEST(EncoderGroup, CleanClockwiseDetentGivesOnePlusOne)
{
    CHECK_EQUAL(1, feedSequence(CW, 4));
}

// Pins down: a clean counter-clockwise detent reports exactly one -1.
TEST(EncoderGroup, CleanCounterClockwiseDetentGivesOneMinusOne)
{
    CHECK_EQUAL(-1, feedSequence(CCW, 4));
}

// Pins down: the event comes on the fourth quarter step, not before.
TEST(EncoderGroup, NothingIsReportedBeforeTheFourthQuarterStep)
{
    CHECK_EQUAL(0, feed(CW[0]));
    CHECK_EQUAL(0, feed(CW[1]));
    CHECK_EQUAL(0, feed(CW[2]));
    CHECK_EQUAL(1, feed(CW[3]));
}

// Pins down: the poll loop runs at 1 kHz, so the same levels are read many times in a row.
// Repeats must change nothing, not even in the middle of a detent.
TEST(EncoderGroup, RepeatedIdenticalLevelsAreIgnored)
{
    for (int i = 0; i < 20; i++) {
        CHECK_EQUAL(0, feed(REST));
    }
    CHECK_EQUAL(0, feed(CW[0]));
    for (int i = 0; i < 20; i++) {
        CHECK_EQUAL(0, feed(CW[0]));
    }
    CHECK_EQUAL(0, feed(CW[1]));
    CHECK_EQUAL(0, feed(CW[2]));
    CHECK_EQUAL(1, feed(CW[3]));
}

// Pins down: two detents in a row give two events, one on each fourth update.
TEST(EncoderGroup, TwoClockwiseDetentsGiveTwoEvents)
{
    CHECK_EQUAL(1, feedSequence(CW, 4));
    CHECK_EQUAL(1, feedSequence(CW, 4));
}

// Pins down: turning one way and then the other gives one event for each, with the right sign.
TEST(EncoderGroup, ClockwiseThenCounterClockwiseGivesPlusOneThenMinusOne)
{
    CHECK_EQUAL(1, feedSequence(CW, 4));
    CHECK_EQUAL(-1, feedSequence(CCW, 4));
}

// Pins down: the measured click nudge. Pressing the knob moved the shaft a quarter step out and back:
// (CLK,DT) 11 -> 10 -> 11. The two steps cancel, so nothing is reported.
TEST(EncoderGroup, ClickNudgeThatReturnsToRestGivesNoEvent)
{
    CHECK_EQUAL(0, feed({1, 0}));
    CHECK_EQUAL(0, feed({1, 1}));
}

// Pins down: after a nudge, the next real detent still gives exactly one event.
// This is the case that breaks a decoder which forgets to cancel steps, or forgets to start fresh at rest.
TEST(EncoderGroup, RealDetentAfterAClickNudgeStillGivesExactlyOneEvent)
{
    feed({1, 0});
    feed({1, 1});
    CHECK_EQUAL(1, feedSequence(CW, 4));
}

// Pins down: the measured wobble at the start of a counter-clockwise turn:
// 11 -> 10 -> 11 -> 10 -> 00 -> 01 -> 11. The first two steps cancel, then four real steps follow.
// Exactly one -1 is reported, and not on the early updates.
TEST(EncoderGroup, WobbleAtTheStartOfATurnStillGivesExactlyOneEvent)
{
    CHECK_EQUAL(0, feed({1, 0}));
    CHECK_EQUAL(0, feed({1, 1}));
    CHECK_EQUAL(0, feed({1, 0}));
    CHECK_EQUAL(0, feed({0, 0}));
    CHECK_EQUAL(0, feed({0, 1}));
    CHECK_EQUAL(-1, feed({1, 1}));
}

// Pins down: a turn that goes halfway and comes back (11 -> 01 -> 00 -> 01 -> 11) is no event.
TEST(EncoderGroup, HalfTurnThatReversesBackToRestGivesNoEvent)
{
    CHECK_EQUAL(0, feed({0, 1}));
    CHECK_EQUAL(0, feed({0, 0}));
    CHECK_EQUAL(0, feed({0, 1}));
    CHECK_EQUAL(0, feed({1, 1}));
}

// Pins down: a partial turn that comes back to rest must not leave leftover steps behind.
// After it, one full detent gives exactly one event, not two and not zero.
TEST(EncoderGroup, PartialTurnLeavesNoLeftoverStepsForTheNextDetent)
{
    feed({0, 1});
    feed({0, 0});
    feed({0, 1});
    feed({1, 1});
    CHECK_EQUAL(1, feedSequence(CW, 4));
}

// Pins down: the real measured clockwise capture, two detents, positions 141 to 148 in the log.
TEST(EncoderGroup, MeasuredTwoClockwiseDetentsGiveTwoEventsOnTheFourthAndEighthUpdate)
{
    int8_t answers[8];
    for (int i = 0; i < 4; i++) {
        answers[i] = feed(CW[i]);
    }
    for (int i = 0; i < 4; i++) {
        answers[4 + i] = feed(CW[i]);
    }
    CHECK_EQUAL(0, answers[0]);
    CHECK_EQUAL(0, answers[1]);
    CHECK_EQUAL(0, answers[2]);
    CHECK_EQUAL(1, answers[3]);
    CHECK_EQUAL(0, answers[4]);
    CHECK_EQUAL(0, answers[5]);
    CHECK_EQUAL(0, answers[6]);
    CHECK_EQUAL(1, answers[7]);
}

// DESIGN CALL (veto me): if the poll misses a sample, both lines change at once, e.g. 11 -> 00.
// That jump has no direction, so it counts as nothing and is never reported as an event.
TEST(EncoderGroup, ImpossibleJumpOfBothLinesIsNotAnEvent)
{
    CHECK_EQUAL(0, feed({0, 0}));
}

// DESIGN CALL (veto me): a detent that contained a missed sample is lost, but it must not poison
// the next one. After the jump, the decoder carries on from the new levels (00), the knob settles
// at rest with fewer than four counted steps, and that count is thrown away at rest.
// The next clean detent then gives exactly one event.
TEST(EncoderGroup, LostSampleCostsThatDetentButNotTheNextOne)
{
    CHECK_EQUAL(0, feed({0, 0}));   // missed the 01 sample: 11 -> 00 in one poll
    CHECK_EQUAL(0, feed({1, 0}));   // 00 -> 10, one counted step
    CHECK_EQUAL(0, feed({1, 1}));   // 10 -> 11, back at rest, only two steps counted: no event, start fresh
    // The next detent must report on its own fourth update, not early because of leftover steps.
    CHECK_EQUAL(0, feed(CW[0]));
    CHECK_EQUAL(0, feed(CW[1]));
    CHECK_EQUAL(0, feed(CW[2]));
    CHECK_EQUAL(1, feed(CW[3]));
    // And the one after that is normal too.
    CHECK_EQUAL(1, feedSequence(CW, 4));
}
