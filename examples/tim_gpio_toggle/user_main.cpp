// v2.0.0

#include "user_main.hpp"
#include "user_main.h"

#include "stm32u575xx.h"

#include <cstddef>
#include <cstdint>

#include "gpdma_lli.hpp"

// =============================================================================
// System initialize
// =============================================================================
namespace init
{
    inline void modify_register(
        volatile uint32_t& reg,
        uint32_t clear_mask,
        uint32_t set_mask)
    {
        reg = (reg & ~clear_mask) | set_mask;
    }

    void setup()
    {
        // Flash latency
        FLASH->ACR = 0x0000'0102; // Fclk<=90MHz -> 2 WS, prefetch enabled

        // RCC
        RCC->AHB3ENR |= 0x0000'0004; // PWR
        while ((RCC->CR & 0x0000'0004) == 0); // Wait for MSISRDY
        modify_register(RCC->ICSCR1, 0xF000'0000, 0x2080'0000); // MSIS: 16MHz, MSIRGSEL: 1
        RCC->PLL1CFGR = 0x0004'1101;

        // PWR Range: 2
        modify_register(PWR->VOSR, 0x0001'0000, 0x0006'0000);
        while ((PWR->VOSR & 0x0000'C000) != 0x0000'C000);

        // 80MHz
        RCC->PLL1DIVR = 0x0100'0013;
        RCC->CR |= 0x0100'0000;
        while ((RCC->CR & 0x0200'0000) == 0);

        RCC->CFGR1 |= 0x0000'0003;
        while ((RCC->CFGR1 & 0x0000'000C) != 0x0000'000C);

        // CACHE
        ICACHE->CR = 0x0000'0005;

        // HSI-16
        RCC->CR |= 0x0000'0100;
        while ((RCC->CR & 0x0000'0400) == 0);

        // RCC
        RCC->AHB1ENR  |= 0x0000'0001; // GPDMA1
        RCC->AHB2ENR1 |= 0x0000'0001; // GPIOA
        RCC->APB1ENR2 |= 0x0000'0020; // LPTIM2

        RCC->CCIPR1   |= 0x0008'0000; // LPTIM2: HSI16

        // GPIOA (PA4 output)
        modify_register(GPIOA->MODER, 0x0000'0200, 0x0000'0100);

        // LPTIM2
        LPTIM2->CFGR = 0x0000'0800; // PRELOAD: DISABLE, 1/16 (HSI16 -> 1MHz)
        LPTIM2->CR = 0x0000'0001;
        LPTIM2->CCR1 = 0x0000; // ARR must be > CCR
        LPTIM2->CCR2 = 0x0000;
        LPTIM2->ARR = 0xFFFF;
        LPTIM2->CNT = 0;
        LPTIM2->CCMR1 |= 0x0000'0002; // CH1: Active_Hi, OUTPUT: EN, PWM (debug)

        // GPDMA
        GPDMA1->PRIVCFGR = 0x0000'FFFF;
        GPDMA1_Channel0_S->CCR = 0x00C0'0000;
    }
}

// =============================================================================
// LLI node definitions
// =============================================================================
namespace tim_gpio_example
{
    // wait_1ms -> T_START -> GPIO_HI -> wait_3ms -> T_START -> GPIO_LO -> loop
    struct example;

    namespace TIM
    {
        constexpr uint32_t ARR_1mS = 999;
        constexpr uint32_t ARR_3mS = 2999;
        constexpr uint32_t START_CR = 0x0000'0007; // CNTSTRT | SNGSTRT | ENABLE

        constexpr gpdma::LLI_12BSD_t SET_WAIT_1 = {
            .CTR1 = 0x0002'4002, // D: Port0, 1 beat, fixed, 32b / S: Port1, 1 beat, fixed, 32b
            .CTR2 = 0x0000'0200, // software request
            .CBR1 = 4,
            .CSAR_pointer = &ARR_1mS,
            .CDAR = LPTIM2_BASE + offsetof(LPTIM_TypeDef, ARR)
        };

        constexpr gpdma::LLI_12BSD_t SET_WAIT_3 = {
            .CTR1 = 0x0002'4002,
            .CTR2 = 0x0000'0200,
            .CBR1 = 4,
            .CSAR_pointer = &ARR_3mS,
            .CDAR = LPTIM2_BASE + offsetof(LPTIM_TypeDef, ARR)
        };

        constexpr gpdma::LLI_12BSD_t START = {
            .CTR1 = 0x0002'4002,
            .CTR2 = 0x0000'0200,
            .CBR1 = 4,
            .CSAR_pointer = &START_CR,
            .CDAR = LPTIM2_BASE + offsetof(LPTIM_TypeDef, CR)
        };

        struct wait_1_t;
        constexpr auto wait_1mS_list = gpdma::make_list<example, wait_1_t>(
            gpdma::make_chain(SET_WAIT_1, START)
        );

        struct wait_3_t;
        constexpr auto wait_3mS_list = gpdma::make_list<example, wait_3_t>(
            gpdma::make_chain(SET_WAIT_3, START)
        );
    }

    namespace GPIO
    {
        constexpr uint32_t SS_HI = 0x0000'0010; // PA4
        constexpr uint32_t SS_LO = 0x0010'0000;

        constexpr gpdma::LLI_12BSD_t SS_HI_NODE = {
            .CTR1 = 0x0002'4002,
            .CTR2 = 0x010D'0200, // lptim2_trg
            .CBR1 = 4,
            .CSAR_pointer = &SS_HI,
            .CDAR = GPIOA_BASE + offsetof(GPIO_TypeDef, BSRR)
        };

        constexpr gpdma::LLI_12BSD_t SS_LO_NODE = {
            .CTR1 = 0x0002'4002,
            .CTR2 = 0x010D'0200, // lptim2_trg
            .CBR1 = 4,
            .CSAR_pointer = &SS_LO,
            .CDAR = GPIOA_BASE + offsetof(GPIO_TypeDef, BSRR)
        };

        struct ss_hi_t;
        constexpr auto ss_hi_list = gpdma::make_list<example, ss_hi_t>(
            gpdma::make_chain(SS_HI_NODE)
        );

        struct ss_lo_t;
        constexpr auto ss_lo_list = gpdma::make_list<example, ss_lo_t>(
            gpdma::make_chain(SS_LO_NODE)
        );
    }

    [[gnu::used]]
    [[gnu::section(".lli_data_0")]]
    constexpr auto EXAMPLE_ROOT = gpdma::finalize_group(
        gpdma::make_group(
            TIM::wait_1mS_list,
            GPIO::ss_hi_list,
            TIM::wait_3mS_list,
            GPIO::ss_lo_list,
            gpdma::jump<
                gpdma::list_tail<example, GPIO::ss_lo_t>,
                gpdma::list_entry<example, TIM::wait_1_t>
            >{}
        )
    );

    using Entry = gpdma::list_entry<example, TIM::wait_1_t>;

    static_assert(gpdma::check::group<Entry>(EXAMPLE_ROOT));
    static_assert(gpdma::check::settings(EXAMPLE_ROOT));
    static_assert(gpdma::check::nodes_reachable<Entry>(EXAMPLE_ROOT));
    static_assert(!gpdma::check::uses_2d(EXAMPLE_ROOT));
    static_assert(gpdma::is_finalized_group_v<decltype(EXAMPLE_ROOT)>);
}

// =============================================================================
// userMain
// =============================================================================
namespace user_main
{
    void userMain()
    {
        init::setup();

        GPDMA1_Channel0->CCR |= 0x0000'0002;
        GPDMA1_Channel0->CBR1 = 0;

        gpdma::load<tim_gpio_example::Entry>(
            *GPDMA1_Channel0,
            tim_gpio_example::EXAMPLE_ROOT
        );

        GPDMA1_Channel0->CCR |= 0x0000'0001;

        while (1);
    }
}
