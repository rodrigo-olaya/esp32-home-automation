#pragma once

#include <stdint.h>

void encoderInit(uint8_t clk, uint8_t dt);
int8_t encoderUpdate(uint8_t clk, uint8_t dt);