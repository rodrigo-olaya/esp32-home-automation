#include "encoder.h"

static uint8_t prev;

static const int8_t STEP[16] = {
    0, -1, 1, 0,
    1, 0, 0, -1,
    -1, 0, 0, 1,
    0, 1, -1, 0,
};

static int8_t tracker;

void encoderInit(uint8_t clk, uint8_t dt) {
    prev = (clk << 1) | dt;
    tracker = 0;
}

int8_t encoderUpdate(uint8_t clk, uint8_t dt) {
    uint8_t now = (clk << 1) | dt;
    uint8_t index = (prev << 2) | now;

    tracker += STEP[index];
    prev = now;

    if (now == 0b11 && tracker == -4) {
        tracker = 0;
        return -1;
    }
    else if (now == 0b11 && tracker == 4) {
        tracker = 0;
        return 1;
    }
    else if (now == 0b11 && tracker != 4 && tracker != -4) {
        tracker = 0;
        return 0;
    }
    return 0;
}