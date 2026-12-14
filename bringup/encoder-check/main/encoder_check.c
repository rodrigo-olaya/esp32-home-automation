/*
 * Bring-up: does the KY-040 wiring work, and what does it really output?
 * Pins match the carrier board's J10: CLK = GPIO25, DT = GPIO26, SW = GPIO27.
 * Polls every 1 ms and prints every raw change of the three lines, so you can see the bounce and how
 * many transitions one detent makes. Also prints a rough step count (a quarter-step table, so one
 * detent usually shows as 4 counts) and the click.
 * Throwaway: the real decoder belongs in the thermostat-panel project.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#define PIN_CLK GPIO_NUM_25
#define PIN_DT  GPIO_NUM_26
#define PIN_SW  GPIO_NUM_27

static void input_pullup(gpio_num_t pin)
{
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
}

void app_main(void)
{
    printf("\n=== encoder-check (CLK GPIO%d, DT GPIO%d, SW GPIO%d) ===\n", PIN_CLK, PIN_DT, PIN_SW);
    input_pullup(PIN_CLK);
    input_pullup(PIN_DT);
    input_pullup(PIN_SW);
    vTaskDelay(pdMS_TO_TICKS(10));

    /* Index = (previous CLK DT) << 2 | (new CLK DT). +1 / -1 are valid quarter steps, 0 is no change or a bounce. */
    static const int8_t step_table[16] = {0, -1, +1, 0, +1, 0, 0, -1, -1, 0, 0, +1, 0, +1, -1, 0};

    int prev = (gpio_get_level(PIN_CLK) << 1) | gpio_get_level(PIN_DT);
    int sw_prev = gpio_get_level(PIN_SW);
    int position = 0;
    printf("idle: CLK=%d DT=%d SW=%d (all three should read 1)\n", prev >> 1, prev & 1, sw_prev);
    printf("turn the knob, press it. Ctrl+] quits.\n\n");

    for (;;) {
        int now = (gpio_get_level(PIN_CLK) << 1) | gpio_get_level(PIN_DT);
        if (now != prev) {
            int d = step_table[(prev << 2) | now];
            position += d;
            printf("CLK=%d DT=%d  step %+d  position %d\n", now >> 1, now & 1, d, position);
            prev = now;
        }
        int sw = gpio_get_level(PIN_SW);
        if (sw != sw_prev) {
            printf("SW=%d (%s)\n", sw, sw ? "released" : "pressed");
            sw_prev = sw;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
