#include "user_main.h"

#include "stm32u575xx.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "gpdma_lli.hpp"

// ============================================================================
// Bare-metal clock, GPDMA1, and USART1 (ST-LINK VCP: PA9 TX / PA10 RX, 115200)
// ============================================================================

namespace selftest_hw
{
    inline void modify_register(
        volatile uint32_t& reg,
        uint32_t clear_mask,
        uint32_t set_mask
    )
    {
        reg = (reg & ~clear_mask) | set_mask;
    }

    inline void setup()
    {
        // Flash latency for 80 MHz (Range 2)
        FLASH->ACR = 0x0000'0102U;

        // PWR & MSIS 16 MHz -> PLL1 80 MHz
        RCC->AHB3ENR |= RCC_AHB3ENR_PWREN;
        while ((RCC->CR & RCC_CR_MSISRDY) == 0U) {}
        modify_register(RCC->ICSCR1, 0xF000'0000U, 0x2080'0000U);
        RCC->PLL1CFGR = 0x0004'1101U;

        modify_register(PWR->VOSR, 0x0001'0000U, 0x0006'0000U);
        while ((PWR->VOSR & 0x0000'C000U) != 0x0000'C000U) {}

        RCC->PLL1DIVR = 0x0100'0013U;
        RCC->CR |= RCC_CR_PLL1ON;
        while ((RCC->CR & RCC_CR_PLL1RDY) == 0U) {}

        RCC->CFGR1 |= 0x0000'0003U;
        while ((RCC->CFGR1 & 0x0000'000CU) != 0x0000'000CU) {}

        // ICACHE
        ICACHE->CR = 0x0000'0005U;

        // Clocks: GPDMA1, GPIOA, USART1
        RCC->AHB1ENR |= RCC_AHB1ENR_GPDMA1EN;
        RCC->AHB2ENR1 |= RCC_AHB2ENR1_GPIOAEN;
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

        // PA9 (TX) / PA10 (RX) -> AF7
        modify_register(
            GPIOA->MODER,
            GPIO_MODER_MODE9_Msk | GPIO_MODER_MODE10_Msk,
            (2U << GPIO_MODER_MODE9_Pos) | (2U << GPIO_MODER_MODE10_Pos)
        );
        modify_register(
            GPIOA->AFR[1],
            GPIO_AFRH_AFSEL9_Msk | GPIO_AFRH_AFSEL10_Msk,
            (7U << GPIO_AFRH_AFSEL9_Pos) | (7U << GPIO_AFRH_AFSEL10_Pos)
        );

        // USART1: 80 MHz / 115200 ~= 694, 8N1
        USART1->CR1 = 0U;
        USART1->BRR = 694U;
        USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;

        // GPDMA1 privileged access (Channel 12 is 2D-capable)
        GPDMA1->PRIVCFGR = 0x0000'FFFFU;
    }

    inline void uart_putc(char c)
    {
        if (c == '\n')
        {
            while ((USART1->ISR & USART_ISR_TXE_TXFNF) == 0U) {}
            USART1->TDR = '\r';
        }
        while ((USART1->ISR & USART_ISR_TXE_TXFNF) == 0U) {}
        USART1->TDR = static_cast<uint8_t>(c);
    }

    inline void uart_puts(const char* s)
    {
        while (*s != '\0')
        {
            uart_putc(*s++);
        }
    }

    inline void uart_put_hex32(uint32_t v)
    {
        static constexpr char kHex[] = "0123456789ABCDEF";
        uart_puts("0x");
        for (int i = 28; i >= 0; i -= 4)
        {
            uart_putc(kHex[(v >> i) & 0xFU]);
        }
    }

    inline void uart_put_dec(uint32_t v)
    {
        char buf[12];
        int n = 0;
        if (v == 0U)
        {
            uart_putc('0');
            return;
        }
        while (v > 0U)
        {
            buf[n++] = static_cast<char>('0' + (v % 10U));
            v /= 10U;
        }
        while (n > 0)
        {
            uart_putc(buf[--n]);
        }
    }

    inline char uart_getc()
    {
        while ((USART1->ISR & USART_ISR_RXNE_RXFNE) == 0U) {}
        return static_cast<char>(USART1->RDR & 0xFFU);
    }
}

// ============================================================================
// SRAM test buffers
// ============================================================================

namespace selftest_buf
{
    constexpr uint32_t kBranchMagic = 0xCAFE'BABEU;

    alignas(4) const uint32_t src0[2] = { 0x1011'1213U, 0x1415'1617U }; // 8 B
    alignas(4) const uint32_t src1[3] = { 0x2021'2223U, 0x2425'2627U, 0x2829'2A2BU }; // 12 B
    alignas(4) const uint32_t src2[1] = { 0x3031'3233U }; // 4 B
    alignas(4) const uint32_t src3[1] = { 0x4041'4243U }; // 4 B
    alignas(4) const uint32_t src4[4] = { 0x5051'5253U, 0x5455'5657U, 0x5859'5A5BU, 0x5C5D'5E5FU }; // 16 B
    alignas(4) const uint32_t src5[2] = { 0x6061'6263U, 0x6465'6667U }; // 8 B
    alignas(4) const uint32_t src6[1] = { 0x7071'7273U }; // 4 B
    alignas(4) const uint32_t branch_marker_src = kBranchMagic;

    alignas(4) volatile uint32_t dst0[2]{};
    alignas(4) volatile uint32_t dst1[3]{};
    alignas(4) volatile uint32_t dst2[1]{};
    alignas(4) volatile uint32_t dst3[1]{};
    alignas(4) volatile uint32_t dst4[4]{};
    alignas(4) volatile uint32_t dst5[2]{};
    alignas(4) volatile uint32_t dst6[1]{};
    alignas(4) volatile uint32_t branch_marker_dst = 0U;

    // 2D rectangle copy buffers:
    //   src2d: 16 cols x 8 rows (128 B)
    //   dst2d:  8 cols x 6 rows ( 48 B)
    //   Copy 4 cols x 4 rows from src2d(col=4, row=2) -> dst2d(col=2, row=1)
    constexpr uint32_t kSrcCols = 16U;
    constexpr uint32_t kSrcRows = 8U;
    constexpr uint32_t kDstCols = 8U;
    constexpr uint32_t kDstRows = 6U;
    constexpr uint32_t kRectCols = 4U;
    constexpr uint32_t kRectRows = 4U;
    constexpr uint32_t kSrcX = 4U;
    constexpr uint32_t kSrcY = 2U;
    constexpr uint32_t kDstX = 2U;
    constexpr uint32_t kDstY = 1U;

    constexpr auto make_src2d()
    {
        std::array<uint8_t, kSrcCols * kSrcRows> arr{};
        for (std::size_t i = 0; i < arr.size(); ++i)
        {
            arr[i] = static_cast<uint8_t>(i);
        }
        return arr;
    }

    alignas(4) const std::array<uint8_t, kSrcCols * kSrcRows> src2d = make_src2d();
    alignas(4) volatile uint8_t dst2d[kDstCols * kDstRows]{};

    inline void reset_mode_b_buffers()
    {
        for (auto& w : dst0) w = 0xCCCC'CCCCU;
        for (auto& w : dst1) w = 0xCCCC'CCCCU;
        for (auto& w : dst2) w = 0xCCCC'CCCCU;
        for (auto& w : dst3) w = 0xCCCC'CCCCU;
        for (auto& w : dst4) w = 0xCCCC'CCCCU;
        for (auto& w : dst5) w = 0xCCCC'CCCCU;
        for (auto& w : dst6) w = 0xCCCC'CCCCU;
        branch_marker_dst = 0xDEAD'BEEFU;
    }

    inline void reset_2d_buffer()
    {
        for (std::size_t i = 0; i < sizeof(dst2d); ++i)
        {
            dst2d[i] = 0xAAU;
        }
    }
}

// ============================================================================
// Combined finalized ROOT (Mode B Dispatcher + 2D Rectangle Copy)
// ============================================================================

namespace selftest_lli
{
    using namespace gpdma;

    // Word width (SDW=2, DDW=2), SINC=1, DINC=1
    constexpr uint32_t kWordIncCtr1 = 0x000A'400AU;
    // Software request (SWREQ=1)
    constexpr uint32_t kSwReqCtr2 = DMA_CTR2_SWREQ;
    // Byte width (SDW=0, DDW=0), SINC=1, DINC=1
    constexpr uint32_t kByteIncCtr1 = DMA_CTR1_SINC | DMA_CTR1_DINC;

    // Group 1: Mode B (variable-size packed 7-step chain, N=7 > 6)
    struct ModeBGroup;
    struct Dispatch;
    struct Branch;

    using DispatchSelector = list_entry<ModeBGroup, Dispatch>;
    using DispatchExecutor = list_tail<ModeBGroup, Dispatch>;
    using BranchEntry      = list_entry<ModeBGroup, Branch>;

    constexpr auto DISPATCH_PAIR = make_dispatch_pair<LLI_12BSD_t>(
        LLI_12BSD_t{
            .CTR1 = kWordIncCtr1,
            .CTR2 = kSwReqCtr2
        }
    );

    constexpr auto mode_b_group = make_group(
        make_list<ModeBGroup, Dispatch>(DISPATCH_PAIR),
        make_list<ModeBGroup, Branch>(
            make_chain(
                LLI_12BSD_t{
                    .CTR1 = kWordIncCtr1,
                    .CTR2 = kSwReqCtr2,
                    .CBR1 = sizeof(selftest_buf::branch_marker_src),
                    .CSAR_pointer = &selftest_buf::branch_marker_src,
                    .CDAR_pointer = &selftest_buf::branch_marker_dst
                }
            )
        ),
        jump<list_tail<ModeBGroup, Branch>, DispatchSelector>{}
    );

    // Group 2: 2D rectangle copy (4x4 bytes inside 16x8 -> 8x6)
    struct TwoDGroup;
    struct RectCopy;

    using TwoDEntry = list_entry<TwoDGroup, RectCopy>;

    constexpr auto two_d_group = make_group(
        make_list<TwoDGroup, RectCopy>(
            make_chain(
                LLI_12BSD_3B2_t{
                    .CTR1 = kByteIncCtr1,
                    .CTR2 = kSwReqCtr2,
                    .CBR1 = ((selftest_buf::kRectRows - 1U) << DMA_CBR1_BRC_Pos) |
                            selftest_buf::kRectCols,
                    .CSAR_pointer = &selftest_buf::src2d[
                        selftest_buf::kSrcY * selftest_buf::kSrcCols + selftest_buf::kSrcX
                    ],
                    .CDAR_pointer = &selftest_buf::dst2d[
                        selftest_buf::kDstY * selftest_buf::kDstCols + selftest_buf::kDstX
                    ],
                    .CTR3 = 0U,
                    .CBR2 = ((selftest_buf::kDstCols - selftest_buf::kRectCols) << DMA_CBR2_BRDAO_Pos) |
                            (selftest_buf::kSrcCols - selftest_buf::kRectCols)
                }
            )
        )
    );

    constexpr auto ROOT = finalize_group(
        make_group(mode_b_group, two_d_group)
    );

    using root_t = std::remove_cv_t<decltype(ROOT)>;
    using dispatch_t = descriptor_dispatch_layout<
        DispatchSelector,
        DispatchExecutor,
        root_t
    >;

    static_assert(check::group<TwoDEntry>(ROOT));
    static_assert(check::uses_2d(ROOT));
    static_assert(is_finalized_group_v<root_t>);

    constexpr uint32_t kSelectorCllr = start_cllr<DispatchSelector>(ROOT);
    constexpr uint32_t kBranchCllr   = start_cllr<BranchEntry>(ROOT);

    // 7 heterogeneous packed steps:
    //   Step 0: LLI_12BSD_t (24B) -> src0 (8B)  -> dst0, jump Selector
    //   Step 1: LLI_BSD_t   (16B) -> src1 (12B) -> dst1, jump Selector
    //   Step 2: LLI_BSD_t   (16B) -> src2 (4B)  -> dst2, dynamic branch to BranchEntry -> Selector
    //   Step 3: LLI_12BSD_t (24B) -> src3 (4B)  -> dst3, jump Selector
    //   Step 4: LLI_BSD_t   (16B) -> src4 (16B) -> dst4, jump Selector
    //   Step 5: LLI_BSD_t   (16B) -> src5 (8B)  -> dst5, jump Selector
    //   Step 6: LLI_12BSD_t (24B) -> src6 (4B)  -> dst6, terminate (CLLR=0)
    constexpr auto MODE_B_PLAN = dispatch_t::plan_steps(
        LLI_12BSD_t{
            .CTR1 = kWordIncCtr1,
            .CTR2 = kSwReqCtr2,
            .CBR1 = sizeof(selftest_buf::src0),
            .CSAR_pointer = selftest_buf::src0,
            .CDAR_pointer = selftest_buf::dst0,
            .CLLR = kSelectorCllr
        },
        LLI_BSD_t{
            .CBR1 = sizeof(selftest_buf::src1),
            .CSAR_pointer = selftest_buf::src1,
            .CDAR_pointer = selftest_buf::dst1,
            .CLLR = kSelectorCllr
        },
        LLI_BSD_t{
            .CBR1 = sizeof(selftest_buf::src2),
            .CSAR_pointer = selftest_buf::src2,
            .CDAR_pointer = selftest_buf::dst2,
            .CLLR = kBranchCllr
        },
        LLI_12BSD_t{
            .CTR1 = kWordIncCtr1,
            .CTR2 = kSwReqCtr2,
            .CBR1 = sizeof(selftest_buf::src3),
            .CSAR_pointer = selftest_buf::src3,
            .CDAR_pointer = selftest_buf::dst3,
            .CLLR = kSelectorCllr
        },
        LLI_BSD_t{
            .CBR1 = sizeof(selftest_buf::src4),
            .CSAR_pointer = selftest_buf::src4,
            .CDAR_pointer = selftest_buf::dst4,
            .CLLR = kSelectorCllr
        },
        LLI_BSD_t{
            .CBR1 = sizeof(selftest_buf::src5),
            .CSAR_pointer = selftest_buf::src5,
            .CDAR_pointer = selftest_buf::dst5,
            .CLLR = kSelectorCllr
        },
        LLI_12BSD_t{
            .CTR1 = kWordIncCtr1,
            .CTR2 = kSwReqCtr2,
            .CBR1 = sizeof(selftest_buf::src6),
            .CSAR_pointer = selftest_buf::src6,
            .CDAR_pointer = selftest_buf::dst6,
            .CLLR = 0U
        }
    );

    extern root_t EXEC_ROOT;
    constexpr decltype(MODE_B_PLAN)::type MODE_B_STEPS =
        MODE_B_PLAN.bind(MODE_B_STEPS, EXEC_ROOT);

    constexpr root_t make_exec_root_image()
    {
        auto root = ROOT;
        dispatch_t::initialize_selector(root, EXEC_ROOT, MODE_B_STEPS, start_at<0>{});
        return root;
    }

    // ROOT hosts two independent GroupTag entry points (ModeBGroup & TwoDGroup),
    // so run the full Mode B dispatcher check set except whole-ROOT reachability.
    static_assert(check::links<dispatch_t>(make_exec_root_image(), EXEC_ROOT, MODE_B_STEPS));
    static_assert(check::settings(make_exec_root_image()));
    static_assert(check::entry_init<DispatchSelector>(make_exec_root_image()));
    static_assert(check::settings(MODE_B_STEPS));
    static_assert(check::selector_preserved<DispatchSelector, dispatch_t>(make_exec_root_image(), MODE_B_STEPS));
    static_assert(check::no_empty_loops<DispatchSelector, dispatch_t>(make_exec_root_image(), MODE_B_STEPS));
    static_assert(check::steps_reachable<dispatch_t>(make_exec_root_image(), MODE_B_STEPS));
    static_assert(!check::uses_2d(MODE_B_STEPS));

    [[gnu::used]]
    [[gnu::section(".SRAM2")]]
    constinit root_t EXEC_ROOT = make_exec_root_image();
}

// ============================================================================
// Self-test runner
// ============================================================================

namespace selftest_run
{
    constexpr uint32_t kErrorMask = DMA_CSR_DTEF | DMA_CSR_ULEF | DMA_CSR_USEF;
    constexpr uint32_t kTimeoutCycles = 2'000'000U;

    struct DmaSnapshot
    {
        uint32_t csr  = 0U;
        uint32_t ctr1 = 0U;
        uint32_t ctr2 = 0U;
        uint32_t cbr1 = 0U;
        uint32_t csar = 0U;
        uint32_t cdar = 0U;
        uint32_t cllr = 0U;
    };

    inline void snapshot_channel(DMA_Channel_TypeDef& ch, uint32_t csr, DmaSnapshot& out)
    {
        out.csr  = csr;
        out.ctr1 = ch.CTR1;
        out.ctr2 = ch.CTR2;
        out.cbr1 = ch.CBR1;
        out.csar = ch.CSAR;
        out.cdar = ch.CDAR;
        out.cllr = ch.CLLR;
    }

    inline void print_snapshot(const DmaSnapshot& s)
    {
        selftest_hw::uart_puts("csr=");
        selftest_hw::uart_put_hex32(s.csr);
        selftest_hw::uart_puts(" CTR1=");
        selftest_hw::uart_put_hex32(s.ctr1);
        selftest_hw::uart_puts(" CTR2=");
        selftest_hw::uart_put_hex32(s.ctr2);
        selftest_hw::uart_puts(" CBR1=");
        selftest_hw::uart_put_hex32(s.cbr1);
        selftest_hw::uart_puts(" CSAR=");
        selftest_hw::uart_put_hex32(s.csar);
        selftest_hw::uart_puts(" CDAR=");
        selftest_hw::uart_put_hex32(s.cdar);
        selftest_hw::uart_puts(" CLLR=");
        selftest_hw::uart_put_hex32(s.cllr);
    }

    template<typename EntryPos>
    bool run_channel12(DmaSnapshot& out)
    {
        DMA_Channel_TypeDef& ch = *GPDMA1_Channel12;

        ch.CCR |= DMA_CCR_RESET;
        uint32_t rst_wait = kTimeoutCycles;
        while (((ch.CCR & DMA_CCR_RESET) != 0U) && (--rst_wait > 0U)) {}

        ch.CFCR = 0x0000'7F00U;
        ch.CBR1 = 0U;

        gpdma::load<EntryPos>(ch, selftest_lli::EXEC_ROOT);

        ch.CCR |= DMA_CCR_EN;

        uint32_t wait = kTimeoutCycles;
        while (wait > 0U)
        {
            const uint32_t csr = ch.CSR;
            if ((csr & kErrorMask) != 0U)
            {
                snapshot_channel(ch, csr, out);
                ch.CCR |= DMA_CCR_RESET;
                return false;
            }
            if (((csr & DMA_CSR_IDLEF) != 0U) && ((ch.CCR & DMA_CCR_EN) == 0U))
            {
                snapshot_channel(ch, csr, out);
                return true;
            }
            --wait;
        }
        snapshot_channel(ch, ch.CSR, out);
        ch.CCR |= DMA_CCR_RESET;
        return false;
    }

    template<std::size_t N>
    bool words_match(const volatile uint32_t (&dst)[N], const uint32_t (&src)[N])
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            if (dst[i] != src[i]) return false;
        }
        return true;
    }

    template<std::size_t N>
    bool words_untouched(const volatile uint32_t (&dst)[N])
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            if (dst[i] != 0xCCCC'CCCCU) return false;
        }
        return true;
    }

    bool verify_mode_b_from(std::size_t start_idx)
    {
        const bool ok0 = (start_idx <= 0U) ? words_match(selftest_buf::dst0, selftest_buf::src0)
                                           : words_untouched(selftest_buf::dst0);
        const bool ok1 = (start_idx <= 1U) ? words_match(selftest_buf::dst1, selftest_buf::src1)
                                           : words_untouched(selftest_buf::dst1);
        const bool ok2 = (start_idx <= 2U)
            ? (words_match(selftest_buf::dst2, selftest_buf::src2) &&
               selftest_buf::branch_marker_dst == selftest_buf::kBranchMagic)
            : (words_untouched(selftest_buf::dst2) &&
               selftest_buf::branch_marker_dst == 0xDEAD'BEEFU);
        const bool ok3 = (start_idx <= 3U) ? words_match(selftest_buf::dst3, selftest_buf::src3)
                                           : words_untouched(selftest_buf::dst3);
        const bool ok4 = (start_idx <= 4U) ? words_match(selftest_buf::dst4, selftest_buf::src4)
                                           : words_untouched(selftest_buf::dst4);
        const bool ok5 = (start_idx <= 5U) ? words_match(selftest_buf::dst5, selftest_buf::src5)
                                           : words_untouched(selftest_buf::dst5);
        const bool ok6 = (start_idx <= 6U) ? words_match(selftest_buf::dst6, selftest_buf::src6)
                                           : words_untouched(selftest_buf::dst6);
        return ok0 && ok1 && ok2 && ok3 && ok4 && ok5 && ok6;
    }

    bool run_mode_b_case(const char* label, std::size_t start_idx)
    {
        selftest_buf::reset_mode_b_buffers();
        DmaSnapshot snap{};
        const bool dma_ok = run_channel12<selftest_lli::DispatchSelector>(snap);
        const bool data_ok = dma_ok && verify_mode_b_from(start_idx);

        selftest_hw::uart_puts("  ");
        selftest_hw::uart_puts(label);
        selftest_hw::uart_puts(" [start=");
        selftest_hw::uart_put_dec(static_cast<uint32_t>(start_idx));
        selftest_hw::uart_puts("]: ");
        if (data_ok)
        {
            selftest_hw::uart_puts("PASS\n");
        }
        else
        {
            selftest_hw::uart_puts("FAIL (");
            print_snapshot(snap);
            selftest_hw::uart_puts(")\n");
        }
        return data_ok;
    }

    bool test_2d_rect_copy()
    {
        selftest_buf::reset_2d_buffer();
        DmaSnapshot snap{};
        const bool dma_ok = run_channel12<selftest_lli::TwoDEntry>(snap);
        bool data_ok = dma_ok;

        if (data_ok)
        {
            for (uint32_t r = 0; r < selftest_buf::kDstRows; ++r)
            {
                for (uint32_t c = 0; c < selftest_buf::kDstCols; ++c)
                {
                    const bool in_rect =
                        (r >= selftest_buf::kDstY) &&
                        (r < (selftest_buf::kDstY + selftest_buf::kRectRows)) &&
                        (c >= selftest_buf::kDstX) &&
                        (c < (selftest_buf::kDstX + selftest_buf::kRectCols));
                    const uint8_t actual = selftest_buf::dst2d[r * selftest_buf::kDstCols + c];
                    const uint8_t expected = in_rect
                        ? selftest_buf::src2d[
                              (selftest_buf::kSrcY + (r - selftest_buf::kDstY)) * selftest_buf::kSrcCols +
                              (selftest_buf::kSrcX + (c - selftest_buf::kDstX))
                          ]
                        : 0xAAU;
                    if (actual != expected)
                    {
                        data_ok = false;
                        break;
                    }
                }
                if (!data_ok) break;
            }
        }

        selftest_hw::uart_puts("  2D rect copy (4x4 in 16x8 -> 8x6): ");
        if (data_ok)
        {
            selftest_hw::uart_puts("PASS\n");
        }
        else
        {
            selftest_hw::uart_puts("FAIL (");
            print_snapshot(snap);
            selftest_hw::uart_puts(")\n");
        }
        return data_ok;
    }

    void run_all()
    {
        uint32_t pass_count = 0U;
        uint32_t total_count = 0U;

        selftest_hw::uart_puts("\n=== GPDMA v2.0.0 Mode B & 2D Hardware Self-Test (Ch12) ===\n");

        // Test 1: Mode B full execution (static start_at<0>)
        ++total_count;
        selftest_lli::dispatch_t::connect_selector(
            selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, gpdma::start_at<0>{}
        );
        if (run_mode_b_case("ModeB start_at<0>", 0U)) ++pass_count;

        // Test 2: literal_dispatch (idx = 0, 1, 3, 6 + out-of-range 7)
        for (std::size_t idx : { std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{6} })
        {
            ++total_count;
            const bool bound = selftest_lli::dispatch_t::connect_selector(
                selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, idx, gpdma::literal_dispatch{}
            );
            if (bound && run_mode_b_case("literal_dispatch", idx)) ++pass_count;
        }
        ++total_count;
        const bool lit_oob = !selftest_lli::dispatch_t::connect_selector(
            selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, 7U, gpdma::literal_dispatch{}
        );
        selftest_hw::uart_puts(lit_oob ? "  literal_dispatch OOB(7): PASS\n" : "  literal_dispatch OOB(7): FAIL\n");
        if (lit_oob) ++pass_count;

        // Test 3: table_dispatch (idx = 0, 1, 3, 6 + out-of-range 7)
        for (std::size_t idx : { std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{6} })
        {
            ++total_count;
            const bool bound = selftest_lli::dispatch_t::connect_selector(
                selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, idx, gpdma::table_dispatch{}
            );
            if (bound && run_mode_b_case("table_dispatch", idx)) ++pass_count;
        }
        ++total_count;
        const bool tbl_oob = !selftest_lli::dispatch_t::connect_selector(
            selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, 7U, gpdma::table_dispatch{}
        );
        selftest_hw::uart_puts(tbl_oob ? "  table_dispatch OOB(7): PASS\n" : "  table_dispatch OOB(7): FAIL\n");
        if (tbl_oob) ++pass_count;

        // Test 4: auto_dispatch (N=7 > 6 -> table_dispatch) at idx = 2 (LLI_BSD_t branch), 4 (LLI_BSD_t)
        for (std::size_t idx : { std::size_t{2}, std::size_t{4} })
        {
            ++total_count;
            const bool bound = selftest_lli::dispatch_t::connect_selector(
                selftest_lli::EXEC_ROOT, selftest_lli::MODE_B_STEPS, idx
            );
            if (bound && run_mode_b_case("auto_dispatch", idx)) ++pass_count;
        }

        // Test 5: 2D rectangle copy (LLI_12BSD_3B2_t)
        ++total_count;
        if (test_2d_rect_copy()) ++pass_count;

        selftest_hw::uart_puts("=== SUMMARY: ");
        selftest_hw::uart_put_dec(pass_count);
        selftest_hw::uart_puts(" / ");
        selftest_hw::uart_put_dec(total_count);
        selftest_hw::uart_puts((pass_count == total_count) ? " ALL PASS ===\n" : " FAILED ===\n");
    }
}

extern "C" void runUserMain()
{
    selftest_hw::setup();

    selftest_hw::uart_puts("\nGPDMA v2.0.0 Mode B & 2D Self-Test Ready.\n");
    selftest_hw::uart_puts("Press '1' to run all tests.\n> ");

    while (true)
    {
        const char ch = selftest_hw::uart_getc();
        selftest_hw::uart_putc(ch);
        selftest_hw::uart_putc('\n');
        if (ch == '1')
        {
            selftest_run::run_all();
        }
        else
        {
            selftest_hw::uart_puts("Unknown command. Press '1' to run all tests.\n");
        }
        selftest_hw::uart_puts("> ");
    }
}
