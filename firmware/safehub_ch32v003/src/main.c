/*
 * CK-LAB SafeHub Companion Firmware (CH32V003F4P6)
 *
 * Unified bare-metal state machine for all three KiCad 10 boards:
 *   1. SafeHub-5G        (-DBOARD_SAFEHUB_5G)        5Gbps protected USB 3.2 Hub
 *   2. SafeHub-Iso480    (-DBOARD_SAFEHUB_ISO480)    480M reinforced isolated Hub
 *   3. SafeHub-Iso480-CN (-DBOARD_SAFEHUB_ISO480_CN) 480M domestic low-cost Hub
 *
 * ============================================================================
 * IMPORTANT NOTICE:
 *   The author has NOT manufactured or tested this hardware or firmware on
 *   physical silicon. Follow the First Power-Up SOP with a current-limited
 *   bench supply before connecting any real PC!
 * ============================================================================
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <stdbool.h>
#include "ch32v003_regs.h"
#include "board_config.h"
#include "drivers.h"

typedef enum {
    PSTATE_ON_OK = 0,       /* VBUS enabled, normal operation (Green / dim green if Hub off) */
    PSTATE_SOFT_START,      /* Enabling VBUS, transient inrush blanking window */
    PSTATE_DATA_ONLY,       /* VBUS forced OFF by user, data remains active (Blue) */
    PSTATE_BACKFEED_WARN,   /* External voltage / reverse current detected (Yellow) */
    PSTATE_FAULT_LATCH,     /* Overcurrent / short / OVP latched OFF (Red; press button to reset) */
} port_state_t;

typedef struct {
    port_state_t     state;
    bool             user_en;         /* Logical desired VBUS state (true=allow/on, false=data-only) */
    bool             hw_en;           /* Currently driven PORTx_EN state */
    uint32_t         state_enter_ms;
    uint8_t          fault_cnt;
    uint8_t          fault_reason;    /* Bitmask: 1=HW_FLT, 2=SW_OC, 4=UV_SHORT */
    bool             flt_pin_low;
    ina3221_sample_t meas;

    /* Button debounce & hold tracker */
    bool             btn_raw_prev;
    bool             btn_stable;      /* true = pressed (pin LOW) */
    uint32_t         btn_edge_ms;
    uint32_t         btn_press_ms;
    bool             btn_long_fired;
} port_ctx_t;

#define FREASON_HW_FLT    (1U << 0)
#define FREASON_SW_OC     (1U << 1)
#define FREASON_UV_SHORT  (1U << 2)

static port_ctx_t       g_ports[NUM_PORTS];
static ina3221_info_t   g_u6_info;
static ina3221_info_t   g_u7_info;
static ina3221_sample_t g_main_meas;
static ina3221_sample_t g_aux_meas;   /* EXT_VIN_MON on Iso480/CN, +3V3 on 5G */
static bool             g_aux_mode = false;
static bool             g_all_off_fired = false;
static uint32_t         g_all_off_start_ms = 0U;

/* =========================================================================
 * Port GPIO helpers
 * ========================================================================= */
static void port_hw_set_en(uint8_t idx, bool enable)
{
    const port_hw_t *hw = &PORT_HW[idx];
    if (enable) {
        /* Open-Drain: release HIGH (Hi-Z, let Hub IC drive through 10k R101)
         * Push-Pull:  drive 3.3V HIGH to enable SY6280AAAC */
        gpio_set(hw->en_port, hw->en_pin);
    } else {
        /* Force LOW: cuts TPS25947 EN/UVLO or SY6280AAAC EN */
        gpio_clr(hw->en_port, hw->en_pin);
    }
    g_ports[idx].hw_en = enable;
}

static bool port_hw_btn_pressed(uint8_t idx)
{
    return (gpio_read(PORT_HW[idx].btn_port, PORT_HW[idx].btn_pin) == 0U);
}

static bool port_hw_flt_low(uint8_t idx)
{
    return (gpio_read(PORT_HW[idx].flt_port, PORT_HW[idx].flt_pin) == 0U);
}

static void ports_gpio_init(void)
{
    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        const port_hw_t *hw = &PORT_HW[i];

        /* Start with VBUS OFF safely during boot, then stagger soft-start */
        gpio_clr(hw->en_port, hw->en_pin);
#if PORT_EN_OPEN_DRAIN
        gpio_cfg_pin(hw->en_port, hw->en_pin, GPIO_MODE_OUT_OD_50M);
#else
        gpio_cfg_pin(hw->en_port, hw->en_pin, GPIO_MODE_OUT_PP_50M);
#endif

        /* Buttons & FLT_N: input with internal pull-up complementing external 10k */
        gpio_set(hw->btn_port, hw->btn_pin);
        gpio_cfg_pin(hw->btn_port, hw->btn_pin, GPIO_MODE_IN_PUPD);

        gpio_set(hw->flt_port, hw->flt_pin);
        gpio_cfg_pin(hw->flt_port, hw->flt_pin, GPIO_MODE_IN_PUPD);

        g_ports[i].state          = PSTATE_DATA_ONLY;
        g_ports[i].user_en        = true;
        g_ports[i].hw_en          = false;
        g_ports[i].state_enter_ms = 0U;
        g_ports[i].fault_cnt      = 0U;
        g_ports[i].fault_reason   = 0U;
        g_ports[i].flt_pin_low    = false;
        g_ports[i].btn_raw_prev   = false;
        g_ports[i].btn_stable     = false;
        g_ports[i].btn_edge_ms    = 0U;
        g_ports[i].btn_press_ms   = 0U;
        g_ports[i].btn_long_fired = false;
    }
}

/* =========================================================================
 * Telemetry logging (UART1 TX, PD5 -> J3.Pin4, 115200 8N1)
 * ========================================================================= */
static const char *state_tag(port_state_t st)
{
    switch (st) {
        case PSTATE_ON_OK:         return "ON";
        case PSTATE_SOFT_START:    return "SS";
        case PSTATE_DATA_ONLY:     return "DATA";
        case PSTATE_BACKFEED_WARN: return "WARN";
        case PSTATE_FAULT_LATCH:   return "FLT";
        default:                   return "UNK";
    }
}

static void log_event(uint8_t port_idx, const char *evt, uint8_t extra)
{
    uart_puts("#EVT,ms=");
    uart_put_u32(millis());
    uart_puts(",p=");
    uart_put_u32((uint32_t)(port_idx + 1U));
    uart_puts(",evt=");
    uart_puts(evt);
    if (extra != 0U) {
        uart_puts(",code=");
        uart_put_u32(extra);
    }
    uart_puts("\r\n");
}

static void log_boot_banner(void)
{
    uart_puts("\r\n==================================================\r\n");
    uart_puts("CK-LAB SafeHub Firmware v" FW_VERSION_STR "\r\n");
    uart_puts("Target : " BOARD_NAME_STR "\r\n");
    uart_puts("Drive  : PORTx_EN=");
#if PORT_EN_OPEN_DRAIN
    uart_puts("OPEN_DRAIN");
#else
    uart_puts("PUSH_PULL");
#endif
    uart_puts(", FLT_MODE=");
#if PORT_FLT_IS_LM66100_ST
    uart_puts("LM66100_ST\r\n");
#else
    uart_puts("EFUSE_OVP_WIRED_AND\r\n");
#endif
    uart_puts("WARNING: AUTHOR HAS NOT TESTED ON REAL HARDWARE!\r\n");

    uart_puts("INA U6 (0x40): ");
    if (g_u6_info.present) {
        uart_puts("OK mfr=");
        uart_put_hex16(g_u6_info.mfr_id);
        uart_puts(" die=");
        uart_put_hex16(g_u6_info.die_id);
        uart_puts(((g_u6_info.mfr_id == 0x5449U) && (g_u6_info.die_id == 0x3220U))
                  ? " [TI]" : " [COMPAT]");
    } else {
        uart_puts("NOT_FOUND (DNP/degraded mode)");
    }
    uart_puts("\r\n");

    uart_puts("INA U7 (0x41): ");
    if (g_u7_info.present) {
        uart_puts("OK mfr=");
        uart_put_hex16(g_u7_info.mfr_id);
        uart_puts(" die=");
        uart_put_hex16(g_u7_info.die_id);
        uart_puts(((g_u7_info.mfr_id == 0x5449U) && (g_u7_info.die_id == 0x3220U))
                  ? " [TI]" : " [COMPAT]");
    } else {
        uart_puts("NOT_FOUND (DNP/degraded mode)");
    }
    uart_puts("\r\n==================================================\r\n");
}

static void log_telemetry(uint32_t now_ms)
{
    uart_puts("$SH,ms=");
    uart_put_u32(now_ms);
    uart_puts(",board=" BOARD_NAME_STR ",mode=");
#if HAS_AUX_2W_MODE
    uart_puts(g_aux_mode ? "AUX2W" : "LAB5V");
#else
    uart_puts("LAB5V");
#endif
    uart_puts(",vmain=");
    uart_put_i32(g_main_meas.valid ? g_main_meas.bus_mv : -1);
    uart_puts(",imain=");
    uart_put_i32(g_main_meas.valid ? g_main_meas.current_ma : 0);
#if HAS_AUX_2W_MODE
    uart_puts(",vext=");
#else
    uart_puts(",v3v3=");
#endif
    uart_put_i32(g_aux_meas.valid ? g_aux_meas.bus_mv : -1);

    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        uart_puts(",p");
        uart_put_u32((uint32_t)(i + 1U));
        uart_putc('=');
        uart_puts(state_tag(g_ports[i].state));
        uart_putc(':');
        uart_put_i32(g_ports[i].meas.valid ? g_ports[i].meas.bus_mv : -1);
        uart_putc(':');
        uart_put_i32(g_ports[i].meas.valid ? g_ports[i].meas.current_ma : 0);
        uart_putc(':');
        uart_putc(g_ports[i].flt_pin_low ? 'L' : 'H');
    }
    uart_puts("\r\n");
}

/* =========================================================================
 * Port state transitions
 * ========================================================================= */
static void port_enter_soft_start(uint8_t idx, uint32_t now_ms)
{
    g_ports[idx].user_en        = true;
    g_ports[idx].fault_cnt      = 0U;
    g_ports[idx].fault_reason   = 0U;
    g_ports[idx].state          = PSTATE_SOFT_START;
    g_ports[idx].state_enter_ms = now_ms;
    port_hw_set_en(idx, true);
    log_event(idx, "ENABLE", 0U);
}

static void port_enter_data_only(uint8_t idx, uint32_t now_ms)
{
    g_ports[idx].user_en        = false;
    g_ports[idx].fault_cnt      = 0U;
    g_ports[idx].fault_reason   = 0U;
    g_ports[idx].state          = PSTATE_DATA_ONLY;
    g_ports[idx].state_enter_ms = now_ms;
    port_hw_set_en(idx, false);
    log_event(idx, "DATA_ONLY", 0U);
}

static void port_enter_fault_latch(uint8_t idx, uint32_t now_ms, uint8_t reason)
{
    g_ports[idx].fault_reason   = reason;
    g_ports[idx].state          = PSTATE_FAULT_LATCH;
    g_ports[idx].state_enter_ms = now_ms;
    port_hw_set_en(idx, false);
    log_event(idx, "FAULT_LATCH", reason);
}

/* =========================================================================
 * Sensor sampling
 * ========================================================================= */
static void sample_sensors(void)
{
    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        g_ports[i].flt_pin_low = port_hw_flt_low(i);
        const port_hw_t *hw = &PORT_HW[i];
        bool chip_ok = (hw->ina_addr == INA_U6_ADDR) ? g_u6_info.present : g_u7_info.present;
        if (chip_ok) {
            (void)ina3221_read_channel(hw->ina_addr, hw->ina_ch, SHUNT_PORT_MOHM, &g_ports[i].meas);
        } else {
            g_ports[i].meas.valid = false;
        }
    }

    if (g_u7_info.present) {
        (void)ina3221_read_channel(INA_U7_ADDR, 2U, SHUNT_MAIN_MOHM, &g_main_meas);
        (void)ina3221_read_channel(INA_U7_ADDR, 3U, 0, &g_aux_meas);
    } else {
        g_main_meas.valid = false;
        g_aux_meas.valid  = false;
    }

#if HAS_AUX_2W_MODE
    if (g_aux_meas.valid) {
        if (!g_aux_mode && (g_aux_meas.bus_mv < EXT_VIN_LAB_OFF_MV)) {
            g_aux_mode = true;
            log_event(0U, "MODE_AUX2W", 0U);
        } else if (g_aux_mode && (g_aux_meas.bus_mv > EXT_VIN_LAB_ON_MV)) {
            g_aux_mode = false;
            log_event(0U, "MODE_LAB5V", 0U);
        }
    }
#endif
}

/* =========================================================================
 * Button scanning (short toggle/reset, long force-off, B1+B4 all-off)
 * ========================================================================= */
static void poll_buttons(uint32_t now_ms)
{
    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        port_ctx_t *p = &g_ports[i];
        bool raw = port_hw_btn_pressed(i);

        if (raw != p->btn_raw_prev) {
            p->btn_raw_prev = raw;
            p->btn_edge_ms  = now_ms;
        }

        if ((raw != p->btn_stable) && ((uint32_t)(now_ms - p->btn_edge_ms) >= BTN_DEBOUNCE_MS)) {
            p->btn_stable = raw;
            if (raw) {
                /* Pressed */
                p->btn_press_ms   = now_ms;
                p->btn_long_fired = false;
            } else {
                /* Released -> handle short press if neither long nor combo fired */
                if (!p->btn_long_fired && !g_all_off_fired) {
                    if (p->state == PSTATE_FAULT_LATCH) {
                        /* Hold EN low >= EFUSE_RESET_LOW_MS to clear latched eFuse */
                        port_hw_set_en(i, false);
                        delay_ms(EFUSE_RESET_LOW_MS);
                        iwdg_feed();
                        port_enter_soft_start(i, millis());
                    } else if (p->user_en) {
                        port_enter_data_only(i, now_ms);
                    } else {
                        port_enter_soft_start(i, now_ms);
                    }
                }
            }
        }

        /* Long press >= 1.5 s forces VBUS OFF (Data-Only) immediately */
        if (p->btn_stable && !p->btn_long_fired && !g_all_off_fired &&
            ((uint32_t)(now_ms - p->btn_press_ms) >= BTN_LONG_PRESS_MS)) {
            /* Do not fire single-port long press if B1+B4 combo is being held */
            if (!((i == 0U || i == 3U) && g_ports[0].btn_stable && g_ports[3].btn_stable)) {
                p->btn_long_fired = true;
                port_enter_data_only(i, now_ms);
            }
        }
    }

    /* Emergency combo: hold B1 + B4 >= 2.0 s -> cut VBUS on ALL 4 ports */
    if (g_ports[0].btn_stable && g_ports[3].btn_stable) {
        if (g_all_off_start_ms == 0U) {
            g_all_off_start_ms = now_ms;
        } else if (!g_all_off_fired && ((uint32_t)(now_ms - g_all_off_start_ms) >= BTN_ALL_OFF_HOLD_MS)) {
            g_all_off_fired = true;
            g_ports[0].btn_long_fired = true;
            g_ports[3].btn_long_fired = true;
            for (uint8_t i = 0U; i < NUM_PORTS; i++) {
                port_enter_data_only(i, now_ms);
            }
            uart_puts("#EVT,ms=");
            uart_put_u32(now_ms);
            uart_puts(",evt=ALL_PORTS_OFF\r\n");
        }
    } else {
        g_all_off_start_ms = 0U;
        if (!g_ports[0].btn_stable && !g_ports[3].btn_stable) {
            g_all_off_fired = false;
        }
    }
}

/* =========================================================================
 * Port protection state machine
 * ========================================================================= */
static void update_port_states(uint32_t now_ms)
{
    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        port_ctx_t *p = &g_ports[i];
        bool has_ina  = p->meas.valid;
        int32_t vbus  = p->meas.bus_mv;
        int32_t curr  = p->meas.current_ma;

        switch (p->state) {
            case PSTATE_FAULT_LATCH:
                /* Remain latched OFF until user presses port button */
                port_hw_set_en(i, false);
                break;

            case PSTATE_DATA_ONLY:
                port_hw_set_en(i, false);
                if (has_ina && (vbus > BACKFEED_OFF_VBUS_MV)) {
                    p->state          = PSTATE_BACKFEED_WARN;
                    p->state_enter_ms = now_ms;
                    log_event(i, "EXT_VOLT_DETECT", 0U);
                }
                break;

            case PSTATE_SOFT_START:
                if ((uint32_t)(now_ms - p->state_enter_ms) >= SOFT_START_BLANK_MS) {
                    p->state          = PSTATE_ON_OK;
                    p->state_enter_ms = now_ms;
                }
                break;

            case PSTATE_ON_OK:
            case PSTATE_BACKFEED_WARN: {
                /* If user disabled VBUS, we are only in WARN due to external voltage */
                if (!p->user_en) {
                    port_hw_set_en(i, false);
                    if (!has_ina || (vbus < (BACKFEED_OFF_VBUS_MV - 150))) {
                        p->state          = PSTATE_DATA_ONLY;
                        p->state_enter_ms = now_ms;
                        log_event(i, "EXT_VOLT_CLEAR", 0U);
                    }
                    break;
                }

                /* Port is logically enabled (ON) -> evaluate fault & backfeed */
                uint8_t reason = 0U;
                bool backfeed  = false;

                if (has_ina) {
                    if (curr >= PORT_OC_LATCH_MA) {
                        reason |= FREASON_SW_OC;
                    }
                    if (curr <= BACKFEED_ON_CURRENT_MA) {
                        backfeed = true;
                    }
                }

#if PORT_FLT_IS_LM66100_ST
                /* SafeHub-Iso480-CN:
                 *   LM66100.ST is LOW when blocking reverse backfeed OR when
                 *   SY6280AAAC output collapses under hard short.
                 */
                if (p->flt_pin_low) {
                    if (has_ina) {
                        if (vbus >= BACKFEED_ST_VBUS_MV) {
                            backfeed = true;  /* External 5V holding VOUT > VIN */
                        } else {
                            reason |= (FREASON_HW_FLT | FREASON_UV_SHORT);
                        }
                    } else {
                        /* INA3221 DNP fallback: warn without latching hard short blindly */
                        backfeed = true;
                    }
                } else if (has_ina && (vbus < PORT_UV_FAULT_MV) && (curr > 300)) {
                    /* SY6280AAAC constant-current foldback under overload */
                    reason |= FREASON_UV_SHORT;
                }
#else
                /* SafeHub-5G & SafeHub-Iso480:
                 *   /PORTx_FLT_N = wired-AND of TPS25947 (eFuse) + TPD2S703-Q1 (D+/D- OVP).
                 *   Distinguish pure reverse-current blocking (VBUS >= 4.7V & I <= 5mA)
                 *   from hard overcurrent/short/DPDM-OVP fault.
                 */
                if (p->flt_pin_low) {
                    if (has_ina && (vbus >= 4700) && (curr <= 5)) {
                        backfeed = true;
                    } else {
                        reason |= FREASON_HW_FLT;
                    }
                }
                if (has_ina && (vbus < PORT_UV_FAULT_MV) && (curr > 500)) {
                    reason |= FREASON_UV_SHORT;
                }
#endif

                if (reason != 0U) {
                    if (++p->fault_cnt >= FAULT_DEBOUNCE_TICKS) {
                        port_enter_fault_latch(i, now_ms, reason);
                    }
                } else {
                    p->fault_cnt = 0U;
                    if (backfeed) {
                        if (p->state != PSTATE_BACKFEED_WARN) {
                            p->state          = PSTATE_BACKFEED_WARN;
                            p->state_enter_ms = now_ms;
                            log_event(i, "BACKFEED_WARN", 0U);
                        }
                    } else {
                        if (p->state == PSTATE_BACKFEED_WARN) {
                            p->state          = PSTATE_ON_OK;
                            p->state_enter_ms = now_ms;
                            log_event(i, "BACKFEED_CLEAR", 0U);
                        }
                    }
                }
                break;
            }
        }
    }
}

/* =========================================================================
 * WS2812B-2020 Status LED rendering
 *   Index 0 = D5 (SYS_LED)
 *   Index 1..4 = D103..D403 (PORT 1..4)
 * ========================================================================= */
static uint8_t breath_scale(uint32_t now_ms, uint8_t max_val)
{
    /* Smooth ~2.0 s triangle wave between 35% and 100% of max_val */
    uint32_t phase = (now_ms >> 3) & 0xFFU;  /* 0..255 over ~2.048 s */
    uint32_t tri   = (phase < 128U) ? phase : (255U - phase);  /* 0..127 */
    uint32_t base  = (uint32_t)max_val >> 2;
    uint32_t span  = (uint32_t)max_val - base;
    /* Approximate (span * tri) / 128 without multiply libcall using loop */
    uint32_t prod = 0U;
    for (uint8_t b = 0U; b < 7U; b++) {
        if ((tri & (1UL << b)) != 0U) {
            prod += (span << b);
        }
    }
    uint8_t out = (uint8_t)(base + (prod >> 7));
    return (out == 0U) ? 1U : out;
}

static void render_leds(uint32_t now_ms)
{
    rgb_t leds[NUM_LEDS];
    uint8_t br = g_aux_mode ? LED_BRIGHTNESS_AUX : LED_BRIGHTNESS_LAB;
    bool fast_blink = ((now_ms & 0x100U) != 0U);  /* ~2 Hz */
    bool slow_blink = ((now_ms & 0x200U) != 0U);  /* ~1 Hz */

    bool any_fault = false;
    bool any_warn  = false;

    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        const port_ctx_t *p = &g_ports[i];
        rgb_t c = { 0U, 0U, 0U };

        switch (p->state) {
            case PSTATE_ON_OK:
#if PORT_EN_OPEN_DRAIN
                /* On 5G/Iso480 without PC connected, Hub IC holds VBUS off -> dim green */
                if (p->meas.valid && (p->meas.bus_mv < 1000)) {
                    c.g = (uint8_t)(br >> 2);
                    if (c.g == 0U) {
                        c.g = 2U;
                    }
                } else {
                    c.g = br;
                }
#else
                c.g = br;
#endif
                break;

            case PSTATE_SOFT_START:
                c.g = (uint8_t)(br >> 1);
                c.b = (uint8_t)(br >> 2);
                break;

            case PSTATE_DATA_ONLY:
                c.b = br;
                break;

            case PSTATE_BACKFEED_WARN:
                any_warn = true;
                if (!p->user_en || slow_blink) {
                    /* Solid yellow in Data-Only + external voltage; slow blink when ON */
                    c.r = br;
                    c.g = (uint8_t)((br * 3U) >> 2);
                } else {
                    c.r = (uint8_t)(br >> 2);
                    c.g = (uint8_t)(br >> 3);
                }
                break;

            case PSTATE_FAULT_LATCH:
                any_fault = true;
                c.r = fast_blink ? br : (uint8_t)(br >> 3);
                break;
        }
        leds[i + 1U] = c;
    }

    /* Main rail health check */
    bool main_bad = false;
    if (g_main_meas.valid) {
        int32_t oc_lim = g_aux_mode ? MAIN_OC_AUX_MA : MAIN_OC_LAB_MA;
        if ((g_main_meas.bus_mv < MAIN_UV_WARN_MV) ||
            (g_main_meas.bus_mv > MAIN_OV_WARN_MV) ||
            (g_main_meas.current_ma >= oc_lim)) {
            main_bad = true;
        }
    }

    /* System LED (D5, index 0) */
    rgb_t sys = { 0U, 0U, 0U };
    uint8_t b_br = breath_scale(now_ms, br);
    if (main_bad) {
        sys.r = fast_blink ? br : 0U;
        sys.g = fast_blink ? (uint8_t)(br >> 2) : 0U;  /* Flashing orange-red */
    } else if (any_fault) {
        sys.r = slow_blink ? br : (uint8_t)(br >> 2);
    } else if (any_warn) {
        sys.r = b_br;
        sys.g = (uint8_t)((b_br * 3U) >> 2);           /* Breathing yellow */
    } else if (g_aux_mode) {
        sys.g = b_br;
        sys.b = b_br;                                  /* Breathing cyan (Aux 2W mode) */
    } else {
        sys.g = b_br;                                  /* Breathing green (Lab 5V mode) */
    }
    leds[0] = sys;

    ws2812_send(leds, NUM_LEDS);
}

static void boot_led_sweep(void)
{
    rgb_t leds[NUM_LEDS];
    for (uint8_t step = 0U; step < NUM_LEDS; step++) {
        for (uint8_t i = 0U; i < NUM_LEDS; i++) {
            leds[i].r = 0U;
            leds[i].g = (i == step) ? 16U : 0U;
            leds[i].b = (i == step) ? 16U : 0U;
        }
        ws2812_send(leds, NUM_LEDS);
        delay_ms(55U);
    }
}

/* =========================================================================
 * Entry point
 * ========================================================================= */
int main(void)
{
    /* Grace period so WCH-LinkE SWIO always attaches cleanly after reset */
    delay_ms(BOOT_SWIO_GRACE_MS);

    ports_gpio_init();
    uart_init(UART_BAUD);
    i2c_init();
    ws2812_init();

    (void)ina3221_probe_and_init(INA_U6_ADDR, &g_u6_info);
    (void)ina3221_probe_and_init(INA_U7_ADDR, &g_u7_info);
    log_boot_banner();

    boot_led_sweep();

    /* Initial power-mode sample before enabling ports */
    delay_ms(20U);
    sample_sensors();

    /* Stagger port enable by 25 ms each to reduce inrush current spike */
    for (uint8_t i = 0U; i < NUM_PORTS; i++) {
        port_enter_soft_start(i, millis());
        delay_ms(25U);
    }

    iwdg_init_2s();

    uint32_t last_poll_ms = millis();
    uint32_t last_tel_ms  = last_poll_ms;

    while (1) {
        uint32_t now = millis();

        if ((uint32_t)(now - last_poll_ms) >= LOOP_POLL_MS) {
            last_poll_ms = now;
            iwdg_feed();
            poll_buttons(now);
            sample_sensors();
            update_port_states(now);
            render_leds(now);
        }

        if ((uint32_t)(now - last_tel_ms) >= TELEMETRY_PERIOD_MS) {
            last_tel_ms = now;
            log_telemetry(now);
        }
    }
}
