#include "gpdma_lli.hpp"

#include <cstdint>

namespace
{
struct AppGroup;
struct SpiList;
struct GpioList;

constexpr uint32_t GPIO_BSRR_ADDR = 0x4202'0818UL; // e.g. GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR)
constexpr uint32_t gpio_high_val = 0x0000'0040UL;
constexpr uint32_t gpio_low_val  = 0x0040'0000UL;

constexpr gpdma::LLI_12BSD_t gpio_hi_node = {
    .CTR1 = 0x0002'4002UL,
    .CTR2 = 0x0000'0200UL,
    .CBR1 = 4UL,
    .CSAR_pointer = &gpio_high_val,
    .CDAR = GPIO_BSRR_ADDR
};

constexpr gpdma::LLI_12BSD_t gpio_lo_node = {
    .CTR1 = 0x0002'4002UL,
    .CTR2 = 0x0000'0200UL,
    .CBR1 = 4UL,
    .CSAR_pointer = &gpio_low_val,
    .CDAR = GPIO_BSRR_ADDR
};

constexpr auto SPI = gpdma::make_list<AppGroup, SpiList>(
    gpdma::make_chain(
        gpdma::LLI_12BSD_t{
            .CTR1 = 0x0002'4002UL,
            .CTR2 = 0x0000'0200UL,
            .CBR1 = 4UL,
            .CSAR_pointer = &gpio_high_val,
            .CDAR = GPIO_BSRR_ADDR
        },
        gpdma::LLI_1BSD_t{
            .CTR1 = 0x0002'4002UL,
            .CBR1 = 4UL,
            .CSAR_pointer = &gpio_low_val,
            .CDAR = GPIO_BSRR_ADDR
        },
        gpdma::LLI_SD_t{
            .CSAR_pointer = &gpio_high_val,
            .CDAR = GPIO_BSRR_ADDR
        }
    )
);

constexpr auto GPIO = gpdma::make_list<AppGroup, GpioList>(
    gpdma::make_chain(gpio_hi_node, gpio_lo_node)
);

constexpr auto ROOT = gpdma::finalize_group(
    gpdma::make_group(
        SPI,
        GPIO,
        gpdma::jump<gpdma::list_tail<AppGroup, SpiList>, gpdma::list_entry<AppGroup, GpioList>>{},
        gpdma::jump<gpdma::list_tail<AppGroup, GpioList>, gpdma::list_entry<AppGroup, SpiList>>{}
    )
);

using Entry = gpdma::list_entry<AppGroup, SpiList>;

static_assert(gpdma::is_finalized_group_v<decltype(ROOT)>);
static_assert(gpdma::check::group<Entry>(ROOT));
static_assert(gpdma::check::settings(ROOT));
static_assert(gpdma::check::nodes_reachable<Entry>(ROOT));
static_assert(!gpdma::check::uses_2d(ROOT));
static_assert(
    gpdma::start_cllr<Entry>(ROOT) ==
    gpdma::start_cllr<gpdma::LLI_12BSD_t>(0)
);
} // namespace
