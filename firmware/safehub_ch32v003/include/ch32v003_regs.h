/*
 * Minimal register definitions for WCH CH32V003F4P6 (QingKe V2A, RV32EC).
 * Verified against WCH CH32V003 Reference Manual (CH32V003RM).
 *
 * NOTE: Companion firmware has NOT been verified on physical hardware yet.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef CH32V003_REGS_H
#define CH32V003_REGS_H

#include <stdint.h>

#define __IO volatile

/* Core system clock after system_init(): HSI 24 MHz * PLL x2 = 48 MHz */
#define SYSCLK_HZ        48000000UL
#define TICKS_PER_US     (SYSCLK_HZ / 1000000UL)  /* 48 ticks/us */
#define TICKS_PER_MS     (SYSCLK_HZ / 1000UL)     /* 48000 ticks/ms */

/* Peripheral base addresses */
#define IWDG_BASE        0x40003000UL
#define AFIO_BASE        0x40010000UL
#define GPIOA_BASE       0x40010800UL
#define GPIOC_BASE       0x40011000UL
#define GPIOD_BASE       0x40011400UL
#define USART1_BASE      0x40013800UL
#define RCC_BASE         0x40021000UL
#define FLASH_R_BASE     0x40022000UL
#define STK_BASE         0xE000F000UL

/* FLASH Access Control */
typedef struct {
    __IO uint32_t ACTLR;  /* 0x00 */
} FLASH_TypeDef;

#define FLASH            ((FLASH_TypeDef *)FLASH_R_BASE)
#define FLASH_LATENCY_0  0x00UL
#define FLASH_LATENCY_1  0x01UL

/* Reset and Clock Control (RCC) */
typedef struct {
    __IO uint32_t CTLR;       /* 0x00 */
    __IO uint32_t CFGR0;      /* 0x04 */
    __IO uint32_t INTR;       /* 0x08 */
    __IO uint32_t APB2PRSTR;  /* 0x0C */
    __IO uint32_t APB1PRSTR;  /* 0x10 */
    __IO uint32_t AHBPCENR;   /* 0x14 */
    __IO uint32_t APB2PCENR;  /* 0x18 */
    __IO uint32_t APB1PCENR;  /* 0x1C */
         uint32_t RESERVED0;  /* 0x20 */
    __IO uint32_t RSTSCKR;    /* 0x24 */
} RCC_TypeDef;

#define RCC              ((RCC_TypeDef *)RCC_BASE)

/* RCC->CTLR bits */
#define RCC_HSION        (1UL << 0)
#define RCC_HSIRDY       (1UL << 1)
#define RCC_HSEON        (1UL << 16)
#define RCC_PLLON        (1UL << 24)
#define RCC_PLLRDY       (1UL << 25)

/* RCC->CFGR0 bits */
#define RCC_SW_MASK      (0x3UL << 0)
#define RCC_SW_HSI       (0x0UL << 0)
#define RCC_SW_PLL       (0x2UL << 0)
#define RCC_SWS_MASK     (0x3UL << 2)
#define RCC_SWS_PLL      (0x2UL << 2)
#define RCC_HPRE_MASK    (0xFUL << 4)
#define RCC_HPRE_DIV1    (0x0UL << 4)
#define RCC_PLLSRC_HSE   (1UL << 16)

/* RCC->APB2PCENR bits */
#define RCC_APB2_AFIO    (1UL << 0)
#define RCC_APB2_IOPA    (1UL << 2)
#define RCC_APB2_IOPC    (1UL << 4)
#define RCC_APB2_IOPD    (1UL << 5)
#define RCC_APB2_USART1  (1UL << 14)

/* RCC->RSTSCKR bits */
#define RCC_LSION        (1UL << 0)
#define RCC_LSIRDY       (1UL << 1)

/* GPIO (pins 0..7 controlled via CFGLR) */
typedef struct {
    __IO uint32_t CFGLR;  /* 0x00 */
         uint32_t CFGHR;  /* 0x04 */
    __IO uint32_t INDR;   /* 0x08 */
    __IO uint32_t OUTDR;  /* 0x0C */
    __IO uint32_t BSHR;   /* 0x10: [15:0]=set, [31:16]=reset */
    __IO uint32_t BCR;    /* 0x14: [15:0]=reset */
    __IO uint32_t LCKR;   /* 0x18 */
} GPIO_TypeDef;

#define GPIOA            ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOC            ((GPIO_TypeDef *)GPIOC_BASE)
#define GPIOD            ((GPIO_TypeDef *)GPIOD_BASE)

/* GPIO CFGLR 4-bit mode+cnf values */
#define GPIO_MODE_IN_FLOAT    0x4UL  /* Input floating */
#define GPIO_MODE_IN_PUPD     0x8UL  /* Input with pull-up/down (select via OUTDR) */
#define GPIO_MODE_OUT_PP_50M  0x3UL  /* General-purpose push-pull 50 MHz */
#define GPIO_MODE_OUT_OD_50M  0x7UL  /* General-purpose open-drain 50 MHz */
#define GPIO_MODE_AF_PP_50M   0xBUL  /* Alternate-function push-pull 50 MHz */

/* USART1 */
typedef struct {
    __IO uint32_t STATR;  /* 0x00 */
    __IO uint32_t DATAR;  /* 0x04 */
    __IO uint32_t BRR;    /* 0x08 */
    __IO uint32_t CTLR1;  /* 0x0C */
    __IO uint32_t CTLR2;  /* 0x10 */
    __IO uint32_t CTLR3;  /* 0x14 */
    __IO uint32_t GPR;    /* 0x18 */
} USART_TypeDef;

#define USART1           ((USART_TypeDef *)USART1_BASE)
#define USART_STATR_TC   (1UL << 6)
#define USART_STATR_TXE  (1UL << 7)
#define USART_CTLR1_TE   (1UL << 3)
#define USART_CTLR1_UE   (1UL << 13)

/* Independent Watchdog (IWDG, clocked by ~128 kHz LSI on CH32V003) */
typedef struct {
    __IO uint32_t CTLR;   /* 0x00 (Key register) */
    __IO uint32_t PSCR;   /* 0x04 (Prescaler) */
    __IO uint32_t RLDR;   /* 0x08 (Reload, 12-bit) */
    __IO uint32_t STATR;  /* 0x0C (Status) */
} IWDG_TypeDef;

#define IWDG             ((IWDG_TypeDef *)IWDG_BASE)
#define IWDG_KEY_UNLOCK  0x5555UL
#define IWDG_KEY_FEED    0xAAAAUL
#define IWDG_KEY_START   0xCCCCUL

/* QingKe V2 SysTick (32-bit counter at 0xE000F000; note 0x0C gap!) */
typedef struct {
    __IO uint32_t CTLR;       /* 0x00 */
    __IO uint32_t SR;         /* 0x04 */
    __IO uint32_t CNT;        /* 0x08 */
         uint32_t RESERVED0;  /* 0x0C */
    __IO uint32_t CMP;        /* 0x10 */
         uint32_t RESERVED1;  /* 0x14 */
} STK_TypeDef;

#define STK              ((STK_TypeDef *)STK_BASE)
#define STK_CTLR_STE     (1UL << 0)  /* Counter enable */
#define STK_CTLR_STIE    (1UL << 1)  /* Interrupt enable */
#define STK_CTLR_STCLK   (1UL << 2)  /* 1 = HCLK, 0 = HCLK/8 */
#define STK_CTLR_STRE    (1UL << 3)  /* Auto-reload enable */

static inline void gpio_cfg_pin(GPIO_TypeDef *port, uint8_t pin, uint32_t mode4)
{
    uint32_t shift = (uint32_t)pin * 4U;
    port->CFGLR = (port->CFGLR & ~(0xFUL << shift)) | ((mode4 & 0xFUL) << shift);
}

static inline void gpio_set(GPIO_TypeDef *port, uint8_t pin)
{
    port->BSHR = (1UL << pin);
}

static inline void gpio_clr(GPIO_TypeDef *port, uint8_t pin)
{
    port->BSHR = (1UL << (pin + 16U));
}

static inline uint8_t gpio_read(const GPIO_TypeDef *port, uint8_t pin)
{
    return (uint8_t)((port->INDR >> pin) & 1UL);
}

#endif /* CH32V003_REGS_H */
