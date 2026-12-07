/*
 * Low-level peripheral drivers for SafeHub CH32V003F4P6 firmware.
 * SPDX-License-Identifier: MIT
 */

#ifndef DRIVERS_H
#define DRIVERS_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb_t;

typedef struct {
    bool     present;
    uint16_t mfr_id;
    uint16_t die_id;
} ina3221_info_t;

typedef struct {
    bool    valid;
    int32_t bus_mv;      /* Millivolts (8 mV/LSB, signed) */
    int32_t shunt_uv;    /* Microvolts (40 uV/LSB, signed) */
    int32_t current_ma;  /* Milliamps (positive = forward, negative = backfeed) */
} ina3221_sample_t;

/* Clock & timing */
void     system_init(void);
uint32_t millis(void);
void     delay_us(uint32_t us);
void     delay_ms(uint32_t ms);

/* Watchdog (~2.0 s timeout, disabled if -DDISABLE_IWDG) */
void     iwdg_init_2s(void);
void     iwdg_feed(void);

/* UART1 TX-only (PD5 -> J3.Pin4, 115200 8N1) */
void     uart_init(uint32_t baud);
void     uart_putc(char c);
void     uart_puts(const char *s);
void     uart_put_i32(int32_t v);
void     uart_put_u32(uint32_t v);
void     uart_put_hex16(uint16_t v);

/* Open-drain bit-banged I2C (~100 kHz, stuck-bus recovery) */
void     i2c_init(void);
bool     i2c_bus_recover(void);
bool     i2c_write_reg16(uint8_t addr7, uint8_t reg, uint16_t val);
bool     i2c_read_reg16(uint8_t addr7, uint8_t reg, uint16_t *out);

/* TI INA3221 3-channel voltage/current monitor */
bool     ina3221_probe_and_init(uint8_t addr7, ina3221_info_t *info);
bool     ina3221_read_channel(uint8_t addr7, uint8_t ch, int32_t shunt_mohm, ina3221_sample_t *out);

/* WS2812B-2020 GRB LED chain driver on PC0 */
void     ws2812_init(void);
void     ws2812_send(const rgb_t *leds, uint8_t count);

#endif /* DRIVERS_H */
