/*
 * Bring-up: does the SSD1306 OLED at 0x3C initialise and draw?
 * Pins match the carrier board: SDA = GPIO21, SCL = GPIO22 (J5/J6/J7).
 * Draws a border, a diagonal and a checkerboard block, then inverts the display every second.
 * Throwaway: the real driver belongs in the thermostat-panel project.
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"

#define I2C_SDA GPIO_NUM_21
#define I2C_SCL GPIO_NUM_22
#define OLED_ADDR 0x3C    /* 0x3D if the module's address jumper is moved */
#define W 128
#define H 64

static uint8_t fb[W * H / 8];    /* page-major: byte = 8 vertical pixels */
static i2c_master_dev_handle_t oled;

static void cmd(const uint8_t *c, size_t n)
{
    uint8_t buf[16] = {0x00};    /* control byte 0x00 = commands follow */
    memcpy(buf + 1, c, n);
    ESP_ERROR_CHECK(i2c_master_transmit(oled, buf, n + 1, 100));
}

static void px(int x, int y)
{
    if (x >= 0 && x < W && y >= 0 && y < H) fb[(y / 8) * W + x] |= 1 << (y % 8);
}

static void flush(void)
{
    static const uint8_t addr_setup[] = {0x21, 0, W - 1, 0x22, 0, H / 8 - 1};  /* column 0..127, page 0..7 */
    cmd(addr_setup, sizeof addr_setup);
    for (int page = 0; page < H / 8; page++) {
        uint8_t buf[W + 1] = {0x40};    /* control byte 0x40 = display data follows */
        memcpy(buf + 1, &fb[page * W], W);
        ESP_ERROR_CHECK(i2c_master_transmit(oled, buf, sizeof buf, 100));
    }
}

void app_main(void)
{
    printf("\n=== oled-check (addr 0x%02X, SDA GPIO%d, SCL GPIO%d) ===\n", OLED_ADDR, I2C_SDA, I2C_SCL);

    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));

    if (i2c_master_probe(bus, OLED_ADDR, 100) != ESP_OK) {
        printf("no ACK at 0x%02X: check VCC/GND order on the module, SCL/SDA, and the address jumper\n", OLED_ADDR);
        return;
    }
    printf("ACK at 0x%02X\n", OLED_ADDR);

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_config, &oled));

    /* Standard 128x64 init: display off, clock, mux 64, no offset, start line 0, charge pump on,
     * horizontal addressing, remap segments and COM scan so the picture is upright, contrast, display on. */
    static const uint8_t init[][2] = {
        {0xAE, 0}, {0xD5, 0x80}, {0xA8, 0x3F}, {0xD3, 0x00}, {0x40, 0}, {0x8D, 0x14}, {0x20, 0x00},
        {0xA1, 0}, {0xC8, 0}, {0xDA, 0x12}, {0x81, 0xCF}, {0xD9, 0xF1}, {0xDB, 0x40}, {0xA4, 0},
        {0xA6, 0}, {0xAF, 0},
    };
    for (size_t i = 0; i < sizeof init / sizeof init[0]; i++) {
        uint8_t c = init[i][0];
        int has_arg = (c == 0xD5 || c == 0xA8 || c == 0xD3 || c == 0x8D || c == 0x20 || c == 0xDA ||
                       c == 0x81 || c == 0xD9 || c == 0xDB);
        cmd(init[i], has_arg ? 2 : 1);
    }

    for (int x = 0; x < W; x++) { px(x, 0); px(x, H - 1); }
    for (int y = 0; y < H; y++) { px(0, y); px(W - 1, y); }
    for (int i = 0; i < H; i++) px(i * (W - 1) / (H - 1), i);
    for (int y = 20; y < 44; y++)
        for (int x = 80; x < 120; x++)
            if (((x / 4) + (y / 4)) % 2 == 0) px(x, y);
    flush();
    printf("pattern drawn. border, diagonal and checkerboard should show; display inverts every second.\n");

    for (int invert = 0;; invert ^= 1) {
        uint8_t c = invert ? 0xA7 : 0xA6;
        cmd(&c, 1);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
