/*
 * CK-LAB SafeHub Series - Board Configuration & Netlist-Verified Pin Map
 *
 * All three KiCad 10 boards share an identical CH32V003F4P6 (TSSOP-20) pinout,
 * dual INA3221 (0x40 / 0x41) mapping, and 5-LED WS2812B-2020 chain, while
 * differing in PORTx_EN drive mode, PORTx_FLT_N semantics, and U7.CH3 input.
 *
 * Select target via compiler flag:
 *   -DBOARD_SAFEHUB_5G
 *   -DBOARD_SAFEHUB_ISO480
 *   -DBOARD_SAFEHUB_ISO480_CN   (default if none specified)
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "ch32v003_regs.h"

#define FW_VERSION_STR   "1.0.0-untested"
#define NUM_PORTS        4U
#define NUM_LEDS         5U   /* [0]=D5(SYS), [1..4]=D103..D403(P1..P4) */

/* Default target if omitted */
#if !defined(BOARD_SAFEHUB_5G) && !defined(BOARD_SAFEHUB_ISO480) && !defined(BOARD_SAFEHUB_ISO480_CN)
#define BOARD_SAFEHUB_ISO480_CN 1
#endif

/* =========================================================================
 * Target-specific electrical parameters (verified from KiCad netlists)
 * ========================================================================= */
#if defined(BOARD_SAFEHUB_5G)
  #define BOARD_NAME_STR            "SafeHub-5G"
  /* TUSB8041A drives PWRCTLx through 10k R101 -> MCU MUST use Open-Drain */
  #define PORT_EN_OPEN_DRAIN        1
  /* FLT_N = wired-AND TPS25947 + TPD2S703-Q1 (active low on OC/OV/RCB/DPDM-OV) */
  #define PORT_FLT_IS_LM66100_ST    0
  /* No 2W auxiliary isolated supply; U7.CH3 monitors +3V3 rail */
  #define HAS_AUX_2W_MODE           0
  #define PORT_OC_LATCH_MA          1460
  #define MAIN_OC_LAB_MA            4800
  #define MAIN_OC_AUX_MA            4800
  #define PORT_UV_FAULT_MV          3900

#elif defined(BOARD_SAFEHUB_ISO480)
  #define BOARD_NAME_STR            "SafeHub-Iso480"
  /* USB2514B drives PWRCTLx through 10k R101 -> MCU MUST use Open-Drain */
  #define PORT_EN_OPEN_DRAIN        1
  /* FLT_N = wired-AND TPS25947 + TPD2S703-Q1 (active low) */
  #define PORT_FLT_IS_LM66100_ST    0
  /* U7.CH3 monitors /EXT_VIN_MON (DC 5V jack before U1) */
  #define HAS_AUX_2W_MODE           1
  #define PORT_OC_LATCH_MA          1460
  #define MAIN_OC_LAB_MA            4800
  #define MAIN_OC_AUX_MA            300   /* U10 hardware limit ~303 mA */
  #define PORT_UV_FAULT_MV          3900

#elif defined(BOARD_SAFEHUB_ISO480_CN)
  #define BOARD_NAME_STR            "SafeHub-Iso480-CN"
  /* FE1.1S has no per-port EN; SY6280AAAC.EN has 100k pull-down -> Push-Pull */
  #define PORT_EN_OPEN_DRAIN        0
  /* FLT_N = LM66100DCKR.ST (LOW whenever diode is OFF or blocking backfeed!) */
  #define PORT_FLT_IS_LM66100_ST    1
  /* U7.CH3 monitors /EXT_VIN_MON (DC 5V jack before AO4407A) */
  #define HAS_AUX_2W_MODE           1
  #define PORT_OC_LATCH_MA          1420  /* SY6280 hardware limit ~1.45 A */
  #define MAIN_OC_LAB_MA            4800
  #define MAIN_OC_AUX_MA            360   /* U5 hardware limit ~378 mA */
  #define PORT_UV_FAULT_MV          3800
#else
  #error "Multiple or unknown BOARD_* macros defined."
#endif

/* Optional bench-test override: forces push-pull EN even on 5G/Iso480 (through 10k R101) */
#ifdef FORCE_BENCH_PUSH_PULL
  #undef PORT_EN_OPEN_DRAIN
  #define PORT_EN_OPEN_DRAIN 0
#endif

/* =========================================================================
 * Common thresholds & timing constants
 * ========================================================================= */
#define EXT_VIN_LAB_ON_MV         4200   /* Hysteresis high: enter LAB 5V/5A mode */
#define EXT_VIN_LAB_OFF_MV        2000   /* Hysteresis low:  enter AUX 2W mode */
#define MAIN_UV_WARN_MV           4350   /* +5V bus sag warning threshold */
#define MAIN_OV_WARN_MV           5550   /* +5V bus overvoltage warning */

#define BACKFEED_OFF_VBUS_MV       800   /* VBUS > 0.8V while port OFF => external voltage */
#define BACKFEED_ON_CURRENT_MA     -20   /* Shunt current < -20mA while ON => reverse backfeed */
#define BACKFEED_ST_VBUS_MV       4000   /* On -CN: ST=LOW + VBUS>4.0V => reverse blocking */

#define SOFT_START_BLANK_MS         80U  /* Ignore inrush/ST glitch after enabling port */
#define FAULT_DEBOUNCE_TICKS         3U  /* Consecutive 20ms polls (=60ms) before latch */
#define EFUSE_RESET_LOW_MS          80U  /* Hold PORTx_EN low to reset latched eFuse */
#define BTN_DEBOUNCE_MS             30U
#define BTN_LONG_PRESS_MS         1500U
#define BTN_ALL_OFF_HOLD_MS       2000U

#define LOOP_POLL_MS                20U  /* 50 Hz control loop */
#define TELEMETRY_PERIOD_MS        500U  /* 2 Hz UART telemetry line */
#define BOOT_SWIO_GRACE_MS         200U  /* Delay before enabling IWDG/peripherals */
#define UART_BAUD               115200UL

/* Conservative WS2812B brightness (0..255) to avoid glare & limit Aux 2W draw */
#define LED_BRIGHTNESS_LAB          36U
#define LED_BRIGHTNESS_AUX          18U

/* =========================================================================
 * INA3221 7-bit I2C addresses & shunt resistances (R107..R407=50mR, R6=20mR)
 * ========================================================================= */
#define INA_U6_ADDR               0x40U  /* A0 = GND:  CH1=P1, CH2=P2, CH3=P3 */
#define INA_U7_ADDR               0x41U  /* A0 = +3V3: CH1=P4, CH2=MAIN, CH3=EXT/3V3 */
#define SHUNT_PORT_MOHM             50   /* 40 uV / 50 mOhm = 0.8 mA/LSB */
#define SHUNT_MAIN_MOHM             20   /* 40 uV / 20 mOhm = 2.0 mA/LSB */

/* =========================================================================
 * CH32V003F4P6 (U8, TSSOP-20) pin mapping (identical across all 3 boards)
 *   NOTE: NEVER reconfigure PD1 (Pin 18, SWIO) or PD7 (Pin 4, NRST)!
 * ========================================================================= */
/* UART1_TX -> J3.Pin4 */
#define UART_TX_PORT              GPIOD
#define UART_TX_PIN               5U     /* Pin 2: PD5 */

/* WS2812B Data -> U9 (74AHCT1G125, non-inverting 3.3V->5V) -> D5 -> D103..D403 */
#define LED_DATA_PORT             GPIOC
#define LED_DATA_PIN              0U     /* Pin 10: PC0 */

/* I2C Bus -> U6 (0x40) & U7 (0x41), external 4.7k pull-ups */
#define I2C_SDA_PORT              GPIOC
#define I2C_SDA_PIN               1U     /* Pin 11: PC1 */
#define I2C_SCL_PORT              GPIOC
#define I2C_SCL_PIN               2U     /* Pin 12: PC2 */

typedef struct {
    GPIO_TypeDef *en_port;
    uint8_t       en_pin;
    GPIO_TypeDef *btn_port;
    uint8_t       btn_pin;
    GPIO_TypeDef *flt_port;
    uint8_t       flt_pin;
    uint8_t       ina_addr;
    uint8_t       ina_ch;   /* 1..3 */
} port_hw_t;

static const port_hw_t PORT_HW[NUM_PORTS] = {
    /* Port 1: EN=PC3(13), BTN=PC7(17), FLT_N=PD4(1),  U6 CH1 */
    { GPIOC, 3U, GPIOC, 7U, GPIOD, 4U, INA_U6_ADDR, 1U },
    /* Port 2: EN=PC4(14), BTN=PD2(19), FLT_N=PD6(3),  U6 CH2 */
    { GPIOC, 4U, GPIOD, 2U, GPIOD, 6U, INA_U6_ADDR, 2U },
    /* Port 3: EN=PC5(15), BTN=PD3(20), FLT_N=PA1(5),  U6 CH3 */
    { GPIOC, 5U, GPIOD, 3U, GPIOA, 1U, INA_U6_ADDR, 3U },
    /* Port 4: EN=PC6(16), BTN=PD0(8),  FLT_N=PA2(6),  U7 CH1 */
    { GPIOC, 6U, GPIOD, 0U, GPIOA, 2U, INA_U7_ADDR, 1U },
};

#endif /* BOARD_CONFIG_H */
