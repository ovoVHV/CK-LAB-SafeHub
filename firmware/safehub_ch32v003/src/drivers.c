/*
 * CK-LAB SafeHub - Low-level bare-metal drivers for WCH CH32V003F4P6.
 *
 * Features:
 *   - 48 MHz HSI x2 PLL clock init + drift-free 32-bit SysTick timebase
 *   - ~2.0 s Independent Watchdog (LSI ~128 kHz)
 *   - USART1 TX-only (PD5 -> J3.Pin4, 115200 8N1), zero-printf formatters
 *   - Bit-banged Open-Drain I2C (~100 kHz) on PC1/PC2 with 9-clock recovery
 *   - TI INA3221 driver (0x40 / 0x41) using exact integer math (no floats)
 *   - WS2812B-2020 GRB driver on PC0 timed from 48 MHz SysTick
 *   - Zero libgcc/libc dependencies (pure RV32EC integer arithmetic)
 *
 * DISCLAIMER: Compiled & statically verified, NOT yet tested on real silicon.
 *
 * SPDX-License-Identifier: MIT
 */

#include "ch32v003_regs.h"
#include "board_config.h"
#include "drivers.h"

/* =========================================================================
 * Minimal runtime helpers (avoids libgcc/libc requirements on RV32EC)
 * ========================================================================= */
void *memset(void *dst, int c, uint32_t n)
{
    uint8_t *p = (uint8_t *)dst;
    while (n--) {
        *p++ = (uint8_t)c;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, uint32_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) {
        *d++ = *s++;
    }
    return dst;
}

static uint32_t u32_div(uint32_t num, uint32_t den)
{
    if (den == 0U) {
        return 0U;
    }
    uint32_t q = 0U;
    uint32_t r = 0U;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((num >> (uint32_t)i) & 1U);
        if (r >= den) {
            r -= den;
            q |= (1UL << (uint32_t)i);
        }
    }
    return q;
}

static int32_t i32_div_round(int32_t num, int32_t den)
{
    if (den <= 0) {
        return 0;
    }
    bool neg = (num < 0);
    uint32_t un = neg ? (uint32_t)(-(num + 1)) + 1U : (uint32_t)num;
    uint32_t ud = (uint32_t)den;
    uint32_t q  = u32_div(un + (ud >> 1), ud);
    return neg ? -(int32_t)q : (int32_t)q;
}

/* =========================================================================
 * Clock (HSI 24 MHz * PLL x2 = 48 MHz) & SysTick timebase
 * ========================================================================= */
static uint32_t s_last_stk = 0U;
static uint32_t s_millis   = 0U;

void system_init(void)
{
    /* Ensure HSI is enabled and ready (24 MHz internal RC) */
    RCC->CTLR |= RCC_HSION;
    while ((RCC->CTLR & RCC_HSIRDY) == 0U) {
    }

    /* Reset system clock source to HSI safely */
    RCC->CFGR0 &= ~(RCC_SW_MASK | RCC_HPRE_MASK);

    /* Ensure HSE is off so PA1/PA2 remain standard GPIO inputs (/PORT3/4_FLT_N) */
    RCC->CTLR &= ~(RCC_HSEON | RCC_PLLON);

    /* 1 wait state required for Flash reads above 24 MHz (CH32V003RM) */
    FLASH->ACTLR = (FLASH->ACTLR & ~0x3UL) | FLASH_LATENCY_1;

    /* Select HSI as PLL source (PLLSRC = 0 -> fixed x2 = 48 MHz), HPRE = /1 */
    RCC->CFGR0 &= ~RCC_PLLSRC_HSE;
    RCC->CFGR0 = (RCC->CFGR0 & ~RCC_HPRE_MASK) | RCC_HPRE_DIV1;

    /* Enable PLL and wait for lock */
    RCC->CTLR |= RCC_PLLON;
    while ((RCC->CTLR & RCC_PLLRDY) == 0U) {
    }

    /* Switch SYSCLK to PLL */
    RCC->CFGR0 = (RCC->CFGR0 & ~RCC_SW_MASK) | RCC_SW_PLL;
    while ((RCC->CFGR0 & RCC_SWS_MASK) != RCC_SWS_PLL) {
    }

    /* Enable GPIOA, GPIOC, GPIOD, AFIO, and USART1 clocks */
    RCC->APB2PCENR |= RCC_APB2_AFIO | RCC_APB2_IOPA | RCC_APB2_IOPC |
                      RCC_APB2_IOPD | RCC_APB2_USART1;

    /* Configure SysTick as free-running 32-bit up-counter at HCLK (48 MHz) */
    STK->CTLR = 0U;
    STK->SR   = 0U;
    STK->CNT  = 0U;
    STK->CMP  = 0xFFFFFFFFUL;
    STK->CTLR = STK_CTLR_STE | STK_CTLR_STCLK;

    s_last_stk = STK->CNT;
    s_millis   = 0U;
}

uint32_t millis(void)
{
    uint32_t now  = STK->CNT;
    uint32_t diff = now - s_last_stk;
    while (diff >= TICKS_PER_MS) {
        diff       -= TICKS_PER_MS;
        s_last_stk += TICKS_PER_MS;
        s_millis++;
    }
    return s_millis;
}

void delay_us(uint32_t us)
{
    /* Avoid 32-bit multiply libcall: 48 = 32 + 16 */
    while (us > 0U) {
        uint32_t chunk = (us > 10000U) ? 10000U : us;
        uint32_t ticks = (chunk << 5) + (chunk << 4);
        uint32_t start = STK->CNT;
        while ((uint32_t)(STK->CNT - start) < ticks) {
        }
        us -= chunk;
    }
}

void delay_ms(uint32_t ms)
{
    uint32_t start = millis();
    while ((uint32_t)(millis() - start) < ms) {
    }
}

/* =========================================================================
 * Independent Watchdog (~2.0 s @ LSI ~128 kHz: 128000 / 256 = 500 Hz)
 * ========================================================================= */
void iwdg_init_2s(void)
{
#ifndef DISABLE_IWDG
    RCC->RSTSCKR |= RCC_LSION;
    uint32_t t0 = millis();
    while (((RCC->RSTSCKR & RCC_LSIRDY) == 0U) &&
           ((uint32_t)(millis() - t0) < 50U)) {
    }

    IWDG->CTLR = IWDG_KEY_UNLOCK;
    IWDG->PSCR = 0x06UL;  /* /256 -> ~500 Hz */
    IWDG->RLDR = 1000UL;  /* ~2.0 s timeout */
    IWDG->CTLR = IWDG_KEY_FEED;
    IWDG->CTLR = IWDG_KEY_START;
#endif
}

void iwdg_feed(void)
{
#ifndef DISABLE_IWDG
    IWDG->CTLR = IWDG_KEY_FEED;
#endif
}

/* =========================================================================
 * USART1 TX-only telemetry (PD5 -> J3.Pin4, default mapping, 8N1)
 * ========================================================================= */
void uart_init(uint32_t baud)
{
    /* PD5 = Alternate Function Push-Pull 50 MHz (leave PD1 SWIO & PD7 NRST intact) */
    gpio_set(UART_TX_PORT, UART_TX_PIN);
    gpio_cfg_pin(UART_TX_PORT, UART_TX_PIN, GPIO_MODE_AF_PP_50M);

    USART1->CTLR1 = 0U;
    USART1->CTLR2 = 0U;
    USART1->CTLR3 = 0U;

    /* BRR = round(SYSCLK_HZ / baud). For 48 MHz / 115200 -> 417 (0x01A1, -0.08%) */
    uint32_t brr = u32_div(SYSCLK_HZ + (baud >> 1), baud);
    USART1->BRR   = brr;
    USART1->CTLR1 = USART_CTLR1_UE | USART_CTLR1_TE;
}

void uart_putc(char c)
{
    uint32_t guard = 200000UL;
    while (((USART1->STATR & USART_STATR_TXE) == 0U) && (--guard > 0U)) {
    }
    USART1->DATAR = (uint8_t)c;
}

void uart_puts(const char *s)
{
    while (*s != '\0') {
        uart_putc(*s++);
    }
}

void uart_put_u32(uint32_t v)
{
    static const uint32_t pow10[] = {
        1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
        10000UL, 1000UL, 100UL, 10UL, 1UL
    };
    bool started = false;
    for (uint8_t i = 0U; i < 10U; i++) {
        uint8_t digit = 0U;
        uint32_t p = pow10[i];
        while (v >= p) {
            v -= p;
            digit++;
        }
        if ((digit > 0U) || started || (i == 9U)) {
            uart_putc((char)('0' + digit));
            started = true;
        }
    }
}

void uart_put_i32(int32_t v)
{
    if (v < 0) {
        uart_putc('-');
        uint32_t uv = (uint32_t)(-(v + 1)) + 1U;
        uart_put_u32(uv);
    } else {
        uart_put_u32((uint32_t)v);
    }
}

void uart_put_hex16(uint16_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    uart_puts("0x");
    uart_putc(hex[(v >> 12) & 0xFU]);
    uart_putc(hex[(v >> 8)  & 0xFU]);
    uart_putc(hex[(v >> 4)  & 0xFU]);
    uart_putc(hex[v         & 0xFU]);
}

/* =========================================================================
 * Open-Drain Bit-Banged I2C (~100 kHz) on PC1 (SDA) / PC2 (SCL)
 * External 4.7k pull-ups are fitted on all three SafeHub PCBs.
 * ========================================================================= */
#define I2C_HALF_US  5U  /* ~100 kHz SCL period (10 us) */

static inline void sda_rel(void)  { gpio_set(I2C_SDA_PORT, I2C_SDA_PIN); }
static inline void sda_low(void)  { gpio_clr(I2C_SDA_PORT, I2C_SDA_PIN); }
static inline void scl_rel(void)  { gpio_set(I2C_SCL_PORT, I2C_SCL_PIN); }
static inline void scl_low(void)  { gpio_clr(I2C_SCL_PORT, I2C_SCL_PIN); }
static inline uint8_t sda_in(void){ return gpio_read(I2C_SDA_PORT, I2C_SDA_PIN); }
static inline uint8_t scl_in(void){ return gpio_read(I2C_SCL_PORT, I2C_SCL_PIN); }

static bool scl_rel_wait(void)
{
    scl_rel();
    uint32_t start = STK->CNT;
    /* Allow up to 2 ms clock stretching before aborting */
    while (scl_in() == 0U) {
        if ((uint32_t)(STK->CNT - start) > (2UL * TICKS_PER_MS)) {
            return false;
        }
    }
    return true;
}

void i2c_init(void)
{
    /* Pre-load outputs HIGH (Hi-Z in open-drain mode) before setting CFGLR */
    sda_rel();
    scl_rel();
    gpio_cfg_pin(I2C_SDA_PORT, I2C_SDA_PIN, GPIO_MODE_OUT_OD_50M);
    gpio_cfg_pin(I2C_SCL_PORT, I2C_SCL_PIN, GPIO_MODE_OUT_OD_50M);
    delay_us(20U);
    (void)i2c_bus_recover();
}

bool i2c_bus_recover(void)
{
    sda_rel();
    scl_rel();
    delay_us(I2C_HALF_US);

    if (sda_in() == 0U) {
        /* Toggle up to 9 SCL pulses to release any stuck slave */
        for (uint8_t i = 0U; i < 9U; i++) {
            scl_low();
            delay_us(I2C_HALF_US);
            scl_rel();
            delay_us(I2C_HALF_US);
            if (sda_in() != 0U) {
                break;
            }
        }
        /* Generate STOP condition */
        sda_low();
        delay_us(I2C_HALF_US);
        scl_rel();
        delay_us(I2C_HALF_US);
        sda_rel();
        delay_us(I2C_HALF_US);
    }
    return (sda_in() != 0U) && (scl_in() != 0U);
}

static bool i2c_start(void)
{
    sda_rel();
    if (!scl_rel_wait()) {
        return false;
    }
    delay_us(I2C_HALF_US);
    if (sda_in() == 0U) {
        return false;
    }
    sda_low();
    delay_us(I2C_HALF_US);
    scl_low();
    delay_us(I2C_HALF_US);
    return true;
}

static void i2c_stop(void)
{
    sda_low();
    delay_us(I2C_HALF_US);
    (void)scl_rel_wait();
    delay_us(I2C_HALF_US);
    sda_rel();
    delay_us(I2C_HALF_US);
}

static bool i2c_write_byte(uint8_t b)
{
    for (uint8_t i = 0U; i < 8U; i++) {
        if ((b & 0x80U) != 0U) {
            sda_rel();
        } else {
            sda_low();
        }
        delay_us(2U);
        if (!scl_rel_wait()) {
            return false;
        }
        delay_us(I2C_HALF_US);
        scl_low();
        delay_us(3U);
        b <<= 1;
    }
    /* Read ACK bit */
    sda_rel();
    delay_us(2U);
    if (!scl_rel_wait()) {
        return false;
    }
    delay_us(I2C_HALF_US);
    bool ack = (sda_in() == 0U);
    scl_low();
    delay_us(3U);
    return ack;
}

static bool i2c_read_byte(uint8_t *out, bool send_ack)
{
    uint8_t val = 0U;
    sda_rel();
    for (uint8_t i = 0U; i < 8U; i++) {
        val <<= 1;
        delay_us(2U);
        if (!scl_rel_wait()) {
            return false;
        }
        delay_us(I2C_HALF_US);
        if (sda_in() != 0U) {
            val |= 1U;
        }
        scl_low();
        delay_us(3U);
    }
    if (send_ack) {
        sda_low();
    } else {
        sda_rel();
    }
    delay_us(2U);
    if (!scl_rel_wait()) {
        return false;
    }
    delay_us(I2C_HALF_US);
    scl_low();
    sda_rel();
    delay_us(3U);
    *out = val;
    return true;
}

bool i2c_write_reg16(uint8_t addr7, uint8_t reg, uint16_t val)
{
    if (!i2c_start()) {
        (void)i2c_bus_recover();
        return false;
    }
    bool ok = i2c_write_byte((uint8_t)(addr7 << 1)) &&
              i2c_write_byte(reg) &&
              i2c_write_byte((uint8_t)(val >> 8)) &&
              i2c_write_byte((uint8_t)(val & 0xFFU));
    i2c_stop();
    if (!ok) {
        (void)i2c_bus_recover();
    }
    return ok;
}

bool i2c_read_reg16(uint8_t addr7, uint8_t reg, uint16_t *out)
{
    uint8_t hi = 0U;
    uint8_t lo = 0U;

    if (!i2c_start()) {
        (void)i2c_bus_recover();
        return false;
    }
    bool ok = i2c_write_byte((uint8_t)(addr7 << 1)) &&
              i2c_write_byte(reg);
    if (!ok) {
        i2c_stop();
        return false;
    }
    /* Repeated START (also safe with STOP+START on clones; repeated START is TI spec) */
    if (!i2c_start()) {
        i2c_stop();
        (void)i2c_bus_recover();
        return false;
    }
    ok = i2c_write_byte((uint8_t)((addr7 << 1) | 1U)) &&
         i2c_read_byte(&hi, true) &&
         i2c_read_byte(&lo, false);
    i2c_stop();
    if (!ok) {
        (void)i2c_bus_recover();
        return false;
    }
    *out = (uint16_t)(((uint16_t)hi << 8) | lo);
    return true;
}

/* =========================================================================
 * TI INA3221 Driver (compatible with domestic drop-in parts)
 *   Reg 0x00: Config  (0x72DF = CH1..3 ON, AVG=4, VBUSCT=588us, VSHCT=588us,
 *                      continuous shunt+bus -> ~14.1 ms full 3-ch sweep)
 *   Reg 0x01/0x03/0x05: Shunt voltage (signed bits[15:3], LSB = 40 uV)
 *   Reg 0x02/0x04/0x06: Bus voltage   (signed bits[15:3], LSB =  8 mV)
 *   Reg 0xFE: Manufacturer ID (genuine TI = 0x5449 "TI")
 *   Reg 0xFF: Die ID          (genuine TI = 0x3220)
 * ========================================================================= */
#define INA3221_REG_CONFIG   0x00U
#define INA3221_REG_MFR_ID   0xFEU
#define INA3221_REG_DIE_ID   0xFFU
#define INA3221_CFG_RESET    0x8000U
#define INA3221_CFG_RUN      0x72DFU

bool ina3221_probe_and_init(uint8_t addr7, ina3221_info_t *info)
{
    uint16_t cfg = 0U;
    info->present = false;
    info->mfr_id  = 0U;
    info->die_id  = 0U;

    if (!i2c_read_reg16(addr7, INA3221_REG_CONFIG, &cfg)) {
        return false;
    }

    /* Issue soft reset, wait 2 ms, write continuous measurement config */
    if (!i2c_write_reg16(addr7, INA3221_REG_CONFIG, INA3221_CFG_RESET)) {
        return false;
    }
    delay_ms(2U);

    if (!i2c_write_reg16(addr7, INA3221_REG_CONFIG, INA3221_CFG_RUN)) {
        return false;
    }

    /* Read MFR/DIE IDs for diagnostics; do not reject compatible clones */
    (void)i2c_read_reg16(addr7, INA3221_REG_MFR_ID, &info->mfr_id);
    (void)i2c_read_reg16(addr7, INA3221_REG_DIE_ID, &info->die_id);

    info->present = true;
    return true;
}

bool ina3221_read_channel(uint8_t addr7, uint8_t ch, int32_t shunt_mohm, ina3221_sample_t *out)
{
    out->valid      = false;
    out->bus_mv     = 0;
    out->shunt_uv   = 0;
    out->current_ma = 0;

    if ((ch < 1U) || (ch > 3U)) {
        return false;
    }

    uint8_t reg_shunt = (uint8_t)(1U + ((ch - 1U) << 1));
    uint8_t reg_bus   = (uint8_t)(reg_shunt + 1U);
    uint16_t raw_shunt = 0U;
    uint16_t raw_bus   = 0U;

    if (!i2c_read_reg16(addr7, reg_bus, &raw_bus)) {
        return false;
    }
    /* Signed arithmetic shift right by 3 (bits [15:3]) */
    int32_t bus_steps = (int32_t)((int16_t)raw_bus) >> 3;
    out->bus_mv = bus_steps << 3;  /* * 8 mV/LSB */

    if (shunt_mohm > 0) {
        if (!i2c_read_reg16(addr7, reg_shunt, &raw_shunt)) {
            return false;
        }
        int32_t sh_steps = (int32_t)((int16_t)raw_shunt) >> 3;
        /* sh_steps * 40 = (sh_steps << 5) + (sh_steps << 3) */
        out->shunt_uv = (sh_steps << 5) + (sh_steps << 3);

        if (shunt_mohm == 20) {
            /* 40 uV / 20 mOhm = exact 2.0 mA/LSB */
            out->current_ma = sh_steps << 1;
        } else if (shunt_mohm == 50) {
            /* 40 uV / 50 mOhm = exact 0.8 mA/LSB = (sh_steps * 4) / 5 */
            out->current_ma = i32_div_round(sh_steps << 2, 5);
        } else {
            out->current_ma = i32_div_round(out->shunt_uv, shunt_mohm);
        }
    }

    out->valid = true;
    return true;
}

/* =========================================================================
 * WS2812B-2020 GRB Driver on PC0 (via U9 74AHCT1G125 non-inverting buffer)
 *
 * Timed from 48 MHz SysTick (1 tick = 20.83 ns):
 *   WS2812B-2020 datasheet window:
 *     T0H = 220..380 ns  -> target ~310 ns (15 ticks, loop adj -> 11)
 *     T0L = 580..1000 ns -> total  ~1250 ns (60 ticks) => T0L ~940 ns
 *     T1H = 580..1000 ns -> target ~750 ns (36 ticks, loop adj -> 32)
 *     T1L = 580..1000 ns -> total  ~1375 ns (66 ticks) => T1L ~625 ns
 *     RES >= 280 us      -> hold LOW 320 us after frame
 *
 * NOTE: Verify actual pulse widths with a logic analyzer on first bring-up
 *       and adjust WS_T0H_TICKS / WS_T1H_TICKS if needed.
 * ========================================================================= */
#define WS_T0H_TICKS    11UL
#define WS_T0TOT_TICKS  58UL
#define WS_T1H_TICKS    32UL
#define WS_T1TOT_TICKS  65UL

void ws2812_init(void)
{
    gpio_clr(LED_DATA_PORT, LED_DATA_PIN);
    gpio_cfg_pin(LED_DATA_PORT, LED_DATA_PIN, GPIO_MODE_OUT_PP_50M);
    delay_us(320U);
}

static void ws2812_send_byte(uint8_t byte)
{
    const uint32_t set_mask = (1UL << LED_DATA_PIN);
    const uint32_t clr_mask = (1UL << (LED_DATA_PIN + 16U));

    for (uint8_t bit = 0x80U; bit != 0U; bit >>= 1) {
        uint32_t th   = ((byte & bit) != 0U) ? WS_T1H_TICKS   : WS_T0H_TICKS;
        uint32_t ttot = ((byte & bit) != 0U) ? WS_T1TOT_TICKS : WS_T0TOT_TICKS;
        uint32_t t0   = STK->CNT;
        LED_DATA_PORT->BSHR = set_mask;
        while ((uint32_t)(STK->CNT - t0) < th) {
        }
        LED_DATA_PORT->BSHR = clr_mask;
        while ((uint32_t)(STK->CNT - t0) < ttot) {
        }
    }
}

void ws2812_send(const rgb_t *leds, uint8_t count)
{
    for (uint8_t i = 0U; i < count; i++) {
        /* WS2812B expects GRB byte order, MSB first */
        ws2812_send_byte(leds[i].g);
        ws2812_send_byte(leds[i].r);
        ws2812_send_byte(leds[i].b);
    }
    gpio_clr(LED_DATA_PORT, LED_DATA_PIN);
    delay_us(320U);
}
