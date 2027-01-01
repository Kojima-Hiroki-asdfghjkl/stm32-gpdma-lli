#include "gpdma_lli.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

extern "C"
{
    extern const uint32_t g_test_src_words[4];
    extern uint32_t g_test_dst_words[4];
}

[[gnu::used]] constexpr uint32_t g_test_src_words[4] = {
    0x1111'1111U,
    0x2222'2222U,
    0x3333'3333U,
    0x4444'4444U
};

[[gnu::used]] uint32_t g_test_dst_words[4] = {};

namespace binary_layout_test
{
    using namespace gpdma;

    constexpr uint32_t SEL_CTR1 = 0x000A'400AU;
    constexpr uint32_t SEL_CTR2 = 0x0000'0200U;
    constexpr uint32_t TX_CTR1  = 0x0002'4002U;
    constexpr uint32_t TX_CTR2  = 0x0000'0200U;

    // =========================================================================
    // Mode A ROOT (.sram1_root @ 0x20020000) & Fixed-Slot Ring (.test_mode_a)
    // =========================================================================

    struct GroupA;
    struct InitA;
    struct DispatchA;

    using EntryA       = list_entry<GroupA, InitA>;
    using DispatchSelA = list_entry<GroupA, DispatchA>;
    using DispatchExeA = list_tail<GroupA, DispatchA>;

    constexpr auto ROOT_A = finalize_group(
        make_group(
            make_list<GroupA, InitA>(
                make_chain(
                    LLI_12BSD_t{
                        .CTR1 = TX_CTR1,
                        .CTR2 = TX_CTR2,
                        .CBR1 = 4U,
                        .CSAR_pointer = &g_test_src_words[0],
                        .CDAR_pointer = &g_test_dst_words[0]
                    },
                    LLI_2S_t{
                        .CTR2 = TX_CTR2,
                        .CSAR_pointer = &g_test_src_words[1]
                    }
                )
            ),
            make_list<GroupA, DispatchA>(
                make_dispatch_pair<LLI_12BSD_t>(
                    LLI_12BSD_t{
                        .CTR1 = SEL_CTR1,
                        .CTR2 = SEL_CTR2
                    }
                )
            ),
            jump<DispatchExeA, DispatchSelA>{}
        )
    );

    using root_a_t   = std::remove_cv_t<decltype(ROOT_A)>;
    using layout_a_t = descriptor_dispatch_layout<DispatchSelA, DispatchExeA, root_a_t>;

    static_assert(sizeof(root_a_t) == 88U);

    // =========================================================================
    // Mode B ROOT (.sram2_root @ 0x20030000) & Packed Chain (.test_mode_b)
    // =========================================================================

    struct GroupB;
    struct DispatchB;

    using DispatchSelB = list_entry<GroupB, DispatchB>;
    using DispatchExeB = list_tail<GroupB, DispatchB>;

    constexpr auto ROOT_B = finalize_group(
        make_group(
            end_list(make_list<GroupB, DispatchB>(
                make_dispatch_pair<LLI_12BSD_t>(
                    LLI_12BSD_t{
                        .CTR1 = SEL_CTR1,
                        .CTR2 = SEL_CTR2
                    }
                )
            )),
            jump<DispatchExeB, DispatchSelB>{}
        )
    );

    using root_b_t   = std::remove_cv_t<decltype(ROOT_B)>;
    using layout_b_t = descriptor_dispatch_layout<DispatchSelB, DispatchExeB, root_b_t>;

    static_assert(sizeof(root_b_t) == 52U);

    constexpr auto PLAN_B = layout_b_t::plan_step_ring(
        LLI_12BSD_t{
            .CTR1 = TX_CTR1,
            .CTR2 = TX_CTR2,
            .CBR1 = 8U,
            .CSAR_pointer = &g_test_src_words[2],
            .CDAR_pointer = &g_test_dst_words[2],
            .CLLR = start_cllr<DispatchSelB>(ROOT_B)
        },
        DESC_12BSD_t{
            .CTR1 = TX_CTR1,
            .CTR2 = TX_CTR2,
            .CBR1 = 12U,
            .CSAR_pointer = &g_test_src_words[3],
            .CDAR_pointer = &g_test_dst_words[3]
        },
        // Binary-layout test only: CBR1 = 0U exercises minimal LLI_B_t offsets.
        // On real hardware, RM0456 requires BNDT > 0 for LLIn+1 (UB1 = 1) to avoid USEF.
        LLI_B_t{
            .CBR1 = 0U,
            .CLLR = start_cllr<DispatchSelB>(ROOT_B)
        }
    );

    constexpr auto PLAN_B_LARGE7 = layout_b_t::plan_step_ring(
        LLI_12BSD_t{
            .CTR1 = TX_CTR1,
            .CTR2 = TX_CTR2,
            .CBR1 = 4U,
            .CSAR_pointer = &g_test_src_words[0],
            .CDAR_pointer = &g_test_dst_words[0],
            .CLLR = start_cllr<DispatchSelB>(ROOT_B)
        },
        DESC_12B_t{ .CTR1 = TX_CTR1, .CTR2 = TX_CTR2, .CBR1 = 8U },
        DESC_12BS_t{ .CTR1 = TX_CTR1, .CTR2 = TX_CTR2, .CBR1 = 12U, .CSAR_pointer = &g_test_src_words[1] },
        // Binary-layout test only (on real hardware, LLIn+1 with UB1 = 1 requires BNDT > 0).
        LLI_B_t{ .CBR1 = 0U, .CLLR = start_cllr<DispatchSelB>(ROOT_B) },
        DESC_B_t{ .CBR1 = 16U },
        LLI_12BSD_t{
            .CTR1 = TX_CTR1,
            .CTR2 = TX_CTR2,
            .CBR1 = 20U,
            .CSAR_pointer = &g_test_src_words[2],
            .CDAR_pointer = &g_test_dst_words[2],
            .CLLR = start_cllr<DispatchSelB>(ROOT_B)
        },
        DESC_12BSD_t{
            .CTR1 = TX_CTR1,
            .CTR2 = TX_CTR2,
            .CBR1 = 24U,
            .CSAR_pointer = &g_test_src_words[3],
            .CDAR_pointer = &g_test_dst_words[3]
        }
    );
} // namespace binary_layout_test

extern "C"
{
    extern binary_layout_test::root_a_t EXEC_ROOT_A;
    extern binary_layout_test::root_b_t EXEC_ROOT_B;
}
extern const binary_layout_test::layout_a_t::step_for<gpdma::DESC_12BSD_t> g_mode_a_ring[3];
extern const decltype(binary_layout_test::PLAN_B)::type g_mode_b_chain;

[[gnu::used]]
[[gnu::section(".test_mode_a")]]
constexpr binary_layout_test::layout_a_t::step_for<gpdma::DESC_12BSD_t> g_mode_a_ring[3] = {
    binary_layout_test::layout_a_t::make_step(
        &g_mode_a_ring[1],
        EXEC_ROOT_A,
        gpdma::DESC_12BSD_t{
            .CTR1 = binary_layout_test::TX_CTR1,
            .CTR2 = binary_layout_test::TX_CTR2,
            .CBR1 = 4U,
            .CSAR_pointer = &g_test_src_words[0],
            .CDAR_pointer = &g_test_dst_words[0]
        }
    ),
    binary_layout_test::layout_a_t::make_step(
        &g_mode_a_ring[2],
        EXEC_ROOT_A,
        gpdma::DESC_12BSD_t{
            .CTR1 = binary_layout_test::TX_CTR1,
            .CTR2 = binary_layout_test::TX_CTR2,
            .CBR1 = 8U,
            .CSAR_pointer = &g_test_src_words[1],
            .CDAR_pointer = &g_test_dst_words[1]
        }
    ),
    binary_layout_test::layout_a_t::make_step(
        &g_mode_a_ring[0],
        EXEC_ROOT_A,
        gpdma::DESC_12BSD_t{
            .CTR1 = binary_layout_test::TX_CTR1,
            .CTR2 = binary_layout_test::TX_CTR2,
            .CBR1 = 12U,
            .CSAR_pointer = &g_test_src_words[2],
            .CDAR_pointer = &g_test_dst_words[2]
        }
    )
};

constexpr auto make_exec_root_a_image()
{
    auto r = binary_layout_test::ROOT_A;
    binary_layout_test::layout_a_t::initialize_selector(
        r, EXEC_ROOT_A, g_mode_a_ring, gpdma::start_at<0>{}
    );
    return r;
}

[[gnu::used]]
[[gnu::section(".sram1_root")]]
constinit binary_layout_test::root_a_t EXEC_ROOT_A = make_exec_root_a_image();

static_assert(gpdma::check::dispatcher<binary_layout_test::EntryA, binary_layout_test::layout_a_t>(
    make_exec_root_a_image(),
    EXEC_ROOT_A,
    g_mode_a_ring
));

[[gnu::used]]
[[gnu::section(".test_mode_b")]]
constexpr decltype(binary_layout_test::PLAN_B)::type g_mode_b_chain =
    binary_layout_test::PLAN_B.bind(g_mode_b_chain, EXEC_ROOT_B);

static_assert(sizeof(g_mode_b_chain) == 100U);

constexpr auto make_exec_root_b_image()
{
    auto r = binary_layout_test::ROOT_B;
    binary_layout_test::layout_b_t::initialize_selector(
        r, EXEC_ROOT_B, g_mode_b_chain, gpdma::start_at<0>{}
    );
    return r;
}

[[gnu::used]]
[[gnu::section(".sram2_root")]]
constinit binary_layout_test::root_b_t EXEC_ROOT_B = make_exec_root_b_image();

static_assert(gpdma::check::dispatcher<binary_layout_test::DispatchSelB, binary_layout_test::layout_b_t>(
    make_exec_root_b_image(),
    EXEC_ROOT_B,
    g_mode_b_chain
));

constexpr decltype(binary_layout_test::PLAN_B_LARGE7)::type g_mode_b_large7 =
    binary_layout_test::PLAN_B_LARGE7.bind(g_mode_b_large7, EXEC_ROOT_B);

constexpr auto g_mode_a_fixed_plan = binary_layout_test::layout_a_t::plan_fixed_step_ring(
    gpdma::DESC_12BSD_t{
        .CTR1 = binary_layout_test::TX_CTR1,
        .CTR2 = binary_layout_test::TX_CTR2,
        .CBR1 = 4U,
        .CSAR_pointer = &g_test_src_words[0],
        .CDAR_pointer = &g_test_dst_words[0]
    },
    gpdma::DESC_12BSD_t{
        .CTR1 = binary_layout_test::TX_CTR1,
        .CTR2 = binary_layout_test::TX_CTR2,
        .CBR1 = 8U,
        .CSAR_pointer = &g_test_src_words[1],
        .CDAR_pointer = &g_test_dst_words[1]
    }
);
extern const decltype(g_mode_a_fixed_plan)::type g_mode_a_fixed_chain;
[[gnu::used]]
constexpr decltype(g_mode_a_fixed_plan)::type g_mode_a_fixed_chain =
    g_mode_a_fixed_plan.bind(g_mode_a_fixed_chain, EXEC_ROOT_A);

namespace
{
    struct DummyChannel
    {
        volatile uint32_t CLBAR;
        volatile uint32_t CLLR;
    };

    volatile std::size_t g_runtime_idx = 1U;
    volatile uint32_t g_dummy_regs[2]{};
} // namespace

extern "C" [[gnu::used]] void* memcpy(void* dst, const void* src, std::size_t count)
{
    auto* d = static_cast<uint8_t*>(dst);
    const auto* s = static_cast<const uint8_t*>(src);
    for (std::size_t i = 0; i < count; ++i)
    {
        d[i] = s[i];
    }
    return dst;
}

extern "C" [[gnu::used]] void* memset(void* dst, int value, std::size_t count)
{
    auto* d = static_cast<uint8_t*>(dst);
    for (std::size_t i = 0; i < count; ++i)
    {
        d[i] = static_cast<uint8_t>(value);
    }
    return dst;
}

extern "C" [[gnu::used]] [[gnu::section(".text._test_entry")]] void _test_entry()
{
    const std::size_t idx = g_runtime_idx;

    // Exercise runtime connect_selector across all policies and modes
    (void)binary_layout_test::layout_a_t::connect_selector(
        EXEC_ROOT_A, g_mode_a_ring, idx
    );
    (void)binary_layout_test::layout_a_t::connect_selector(
        EXEC_ROOT_A, g_mode_a_fixed_chain, idx
    );
    (void)binary_layout_test::layout_a_t::template connect_selector<gpdma::literal_dispatch>(
        EXEC_ROOT_A, g_mode_a_fixed_chain, idx
    );
    (void)binary_layout_test::layout_b_t::connect_selector(
        EXEC_ROOT_B, g_mode_b_chain, idx, gpdma::literal_dispatch{}
    );
    (void)binary_layout_test::layout_b_t::connect_selector(
        EXEC_ROOT_B, g_mode_b_chain, idx, gpdma::table_dispatch{}
    );
    (void)binary_layout_test::layout_b_t::connect_selector(
        EXEC_ROOT_B, g_mode_b_large7, idx
    );

    auto local_fixed_a = g_mode_a_fixed_chain;
    binary_layout_test::layout_a_t::set_next<0, 1>(local_fixed_a, EXEC_ROOT_A);
    binary_layout_test::layout_a_t::set_end<1>(local_fixed_a);
    (void)binary_layout_test::layout_a_t::set_next(local_fixed_a, idx, 0U, EXEC_ROOT_A);
    (void)binary_layout_test::layout_a_t::set_end(local_fixed_a, idx);

    auto local_chain = g_mode_b_chain;
    binary_layout_test::layout_b_t::set_next<0, 2>(local_chain, EXEC_ROOT_B);
    binary_layout_test::layout_b_t::set_end<1>(local_chain);
    (void)binary_layout_test::layout_b_t::set_next(local_chain, idx, 0U, EXEC_ROOT_B);
    (void)binary_layout_test::layout_b_t::set_end(local_chain, idx);

    DummyChannel ch{ g_dummy_regs[0], g_dummy_regs[1] };
    gpdma::load<binary_layout_test::EntryA>(ch, EXEC_ROOT_A);
    g_dummy_regs[0] = ch.CLBAR;
    g_dummy_regs[1] = ch.CLLR;
}
