#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "gpdma/step.hpp"
#include "gpdma/group.hpp"
#include "gpdma/check.hpp"
#include "gpdma/detail/dispatch_meta.hpp"
#include "gpdma/detail/dispatch_impl.hpp"

namespace gpdma::check
{

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool uses_2d(const descriptor_step<ExecutorImage> (&steps)[StepCount])
{
    if constexpr (has_ctr3<ExecutorImage>::value || has_cbr2<ExecutorImage>::value)
    {
        return true;
    }
    else if constexpr (has_cbr1<ExecutorImage>::value)
    {
        for (std::size_t i = 0; i < StepCount; ++i)
        {
            if ((steps[i].executor.CBR1 & detail::CBR1_2D_MASK) != 0)
            {
                return true;
            }
        }
    }
    return false;
}

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool uses_2d(const std::array<descriptor_step<ExecutorImage>, StepCount>& steps)
{
    if constexpr (has_ctr3<ExecutorImage>::value || has_cbr2<ExecutorImage>::value)
    {
        return true;
    }
    else if constexpr (has_cbr1<ExecutorImage>::value)
    {
        for (std::size_t i = 0; i < StepCount; ++i)
        {
            if ((steps[i].executor.CBR1 & detail::CBR1_2D_MASK) != 0)
            {
                return true;
            }
        }
    }
    return false;
}

template<typename... StepImages>
constexpr bool uses_2d(const descriptor_step_chain<StepImages...>& steps)
{
    return detail::step_chain_uses_2d_impl<0>(steps);
}

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool uses_2d(
    const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
)
{
    return uses_2d(steps.steps);
}

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool settings(
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    for (std::size_t i = 0; i < StepCount; ++i)
    {
        if (!detail::valid_gpdma_register_settings(steps[i].executor))
        {
            return false;
        }
        if constexpr (!has_ctr1<ExecutorImage>::value && has_cbr1<ExecutorImage>::value)
        {
            // SelectorはWord幅(4バイト)で動作するため、CTR1を更新しないExecutorは4バイト境界が必須
            if (((steps[i].executor.CBR1 & 0xFFFFUL) % sizeof(uint32_t)) != 0)
            {
                return false;
            }
        }
    }
    return true;
}

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool settings(
    const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
)
{
    for (std::size_t i = 0; i < StepCount; ++i)
    {
        if (!detail::valid_gpdma_register_settings(steps[i].executor))
        {
            return false;
        }
        if constexpr (!has_ctr1<ExecutorImage>::value && has_cbr1<ExecutorImage>::value)
        {
            if (((steps[i].executor.CBR1 & 0xFFFFUL) % sizeof(uint32_t)) != 0)
            {
                return false;
            }
        }
    }
    return true;
}

template<typename... StepImages>
constexpr bool settings(const descriptor_step_chain<StepImages...>& steps)
{
    return detail::validate_step_chain_settings_impl<0>(steps);
}

template<typename ExecutorImage, std::size_t StepCount>
constexpr bool settings(
    const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
)
{
    return settings(steps.steps);
}

} // namespace gpdma::check

namespace gpdma
{

template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT
>
concept ValidDescriptorDispatchLayout =
    detail::valid_descriptor_dispatch_layout_args_v<
        SelectorPosition,
        ExecutorPosition,
        ROOT
    >;

// SelectorとExecutorのペアをボイラープレートなしで構築する。
template<LLIType ExecutorLLI, LLIType SelectorLLI>
[[nodiscard]]
consteval auto make_dispatch_pair(SelectorLLI selector)
{
    if constexpr (!detail::valid_descriptor_selector_lli<SelectorLLI>())
    {
        (void)sizeof(detail::trigger_diagnostic<
            detail::invalid_selector_lli_error<SelectorLLI>,
            detail::dependent_true_v<SelectorLLI, ExecutorLLI>
        >);
        return make_chain(LLI_12BSD_t{}, ExecutorLLI{});
    }
    else
    {
        selector.CLLR = 0;
        return make_chain(selector, ExecutorLLI{});
    }
}

template<LLIType SelectorLLI, LLIType ExecutorLLI>
[[nodiscard]]
consteval auto make_dispatch_pair(SelectorLLI selector, ExecutorLLI initial_executor)
{
    if constexpr (!detail::valid_descriptor_selector_lli<SelectorLLI>())
    {
        (void)sizeof(detail::trigger_diagnostic<
            detail::invalid_selector_lli_error<SelectorLLI>,
            detail::dependent_true_v<SelectorLLI, ExecutorLLI>
        >);
        return make_chain(LLI_12BSD_t{}, initial_executor);
    }
    else
    {
        selector.CLLR = 0;
        return make_chain(selector, initial_executor);
    }
}

// 3引数版: Selector/Executorの位置とROOTからレイアウトを構築し、ExecutorImageは各呼び出しで推論する。
template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT
>
struct descriptor_dispatch_layout
{
private:
    using core_t = detail::dispatch_core<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >;

public:
    using root_type = typename core_t::root_type;
    using selector_lli_type = typename core_t::selector_lli_type;
    using executor_lli_type = typename core_t::executor_lli_type;

    template<typename ExecutorImage>
    using step_for = typename core_t::template step_for<ExecutorImage>;

    template<typename ExecutorImage, std::size_t StepCount>
        requires (StepCount > 0)
    using fixed_step_chain_for =
        typename core_t::template fixed_step_chain_for<ExecutorImage, StepCount>;

    static constexpr uint32_t selector_to_executor_cllr =
        core_t::selector_to_executor_cllr;

    template<typename ExecutorImage>
    static constexpr uint32_t selector_cllr_for =
        core_t::template selector_cllr_for<ExecutorImage>;

    template<typename ExecutorImage>
    static constexpr detail::safe_descriptor_step_t<ExecutorImage> make_step(
        std::type_identity_t<const detail::safe_descriptor_step_t<ExecutorImage>*> next,
        root_type& root,
        const ExecutorImage& executor
    )
    {
        return core_t::template make_step<ExecutorImage>(next, root, executor);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::convertible_to<ExecutorImage>... Args>
        requires (sizeof...(Args) == StepCount && StepCount > 0)
    static constexpr std::array<descriptor_step<ExecutorImage>, StepCount> make_step_ring(
        const std::array<descriptor_step<ExecutorImage>, StepCount>& self,
        root_type& execution_root,
        const Args&... executors
    )
    {
        return core_t::template make_step_ring<ExecutorImage, StepCount>(self, execution_root, executors...);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::convertible_to<ExecutorImage>... Args>
        requires (sizeof...(Args) == StepCount && StepCount > 0)
    static constexpr std::array<descriptor_step<ExecutorImage>, StepCount> make_steps(
        const std::array<descriptor_step<ExecutorImage>, StepCount>& self,
        root_type& execution_root,
        const Args&... executors
    )
    {
        return core_t::template make_steps<ExecutorImage, StepCount>(self, execution_root, executors...);
    }

    template<typename FirstImage, typename... RestImages>
        requires (std::convertible_to<const RestImages&, std::remove_cvref_t<FirstImage>> && ...)
    static consteval auto plan_fixed_step_ring(
        const FirstImage& first,
        const RestImages&... rest
    )
    {
        return core_t::plan_fixed_step_ring(first, rest...);
    }

    template<typename FirstImage, typename... RestImages>
        requires (std::convertible_to<const RestImages&, std::remove_cvref_t<FirstImage>> && ...)
    static consteval auto plan_fixed_steps(
        const FirstImage& first,
        const RestImages&... rest
    )
    {
        return core_t::plan_fixed_steps(first, rest...);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::convertible_to<ExecutorImage>... Args>
        requires (sizeof...(Args) == StepCount && StepCount > 0)
    static constexpr fixed_descriptor_step_chain<ExecutorImage, StepCount> make_step_ring(
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& self,
        root_type& execution_root,
        const Args&... executors
    )
    {
        return core_t::template make_step_ring<ExecutorImage, StepCount>(self, execution_root, executors...);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::convertible_to<ExecutorImage>... Args>
        requires (sizeof...(Args) == StepCount && StepCount > 0)
    static constexpr fixed_descriptor_step_chain<ExecutorImage, StepCount> make_steps(
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& self,
        root_type& execution_root,
        const Args&... executors
    )
    {
        return core_t::template make_steps<ExecutorImage, StepCount>(self, execution_root, executors...);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void initialize_selector(
        root_type& image,
        root_type& execution_root,
        const descriptor_step<ExecutorImage> (&steps)[StepCount],
        start_at<StartIndex> start = {}
    )
    {
        core_t::initialize_selector(image, execution_root, steps, start);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void initialize_selector(
        root_type& image,
        root_type& execution_root,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::initialize_selector(image, execution_root, steps, start);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void initialize_selector(
        root_type& image,
        root_type& execution_root,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::initialize_selector(image, execution_root, steps, start);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void connect_selector(
        root_type& root,
        const descriptor_step<ExecutorImage> (&steps)[StepCount],
        start_at<StartIndex> start = {}
    )
    {
        core_t::connect_selector(root, steps, start);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void connect_selector(
        root_type& root,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::connect_selector(root, steps, start);
    }

    template<typename ExecutorImage, std::size_t StepCount, std::size_t StartIndex = 0>
    static constexpr void connect_selector(
        root_type& root,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::connect_selector(root, steps, start);
    }

    template<RuntimeDispatchPolicy Policy = auto_dispatch, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool connect_selector(
        root_type& root,
        const descriptor_step<ExecutorImage> (&steps)[StepCount],
        std::size_t start_index,
        Policy policy = {}
    )
    {
        return core_t::template connect_selector<Policy>(root, steps, start_index, policy);
    }

    template<RuntimeDispatchPolicy Policy = auto_dispatch, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool connect_selector(
        root_type& root,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        std::size_t start_index,
        Policy policy = {}
    )
    {
        return core_t::template connect_selector<Policy>(root, steps, start_index, policy);
    }

    template<RuntimeDispatchPolicy Policy = auto_dispatch, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool connect_selector(
        root_type& root,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        std::size_t start_index,
        Policy policy = {}
    )
    {
        return core_t::template connect_selector<Policy>(root, steps, start_index, policy);
    }

    template<std::size_t FromIndex, std::size_t ToIndex, typename ExecutorImage, std::size_t StepCount>
        requires (FromIndex < StepCount && ToIndex < StepCount)
    static constexpr void set_next(
        descriptor_step<ExecutorImage> (&steps)[StepCount],
        root_type& execution_root
    )
    {
        core_t::template set_next<FromIndex, ToIndex>(steps, execution_root);
    }

    template<std::size_t Index, typename ExecutorImage, std::size_t StepCount>
        requires (Index < StepCount)
    static constexpr void set_end(descriptor_step<ExecutorImage> (&steps)[StepCount])
    {
        core_t::template set_end<Index>(steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_next(
        descriptor_step<ExecutorImage> (&steps)[StepCount],
        std::size_t from_index,
        std::size_t to_index,
        root_type& execution_root
    )
    {
        return core_t::set_next(steps, from_index, to_index, execution_root);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_end(
        descriptor_step<ExecutorImage> (&steps)[StepCount],
        std::size_t index
    )
    {
        return core_t::set_end(steps, index);
    }

    template<std::size_t FromIndex, std::size_t ToIndex, typename ExecutorImage, std::size_t StepCount>
        requires (FromIndex < StepCount && ToIndex < StepCount)
    static constexpr void set_next(
        std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        root_type& execution_root
    )
    {
        core_t::template set_next<FromIndex, ToIndex>(steps, execution_root);
    }

    template<std::size_t Index, typename ExecutorImage, std::size_t StepCount>
        requires (Index < StepCount)
    static constexpr void set_end(std::array<descriptor_step<ExecutorImage>, StepCount>& steps)
    {
        core_t::template set_end<Index>(steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_next(
        std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        std::size_t from_index,
        std::size_t to_index,
        root_type& execution_root
    )
    {
        return core_t::set_next(steps, from_index, to_index, execution_root);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_end(
        std::array<descriptor_step<ExecutorImage>, StepCount>& steps,
        std::size_t index
    )
    {
        return core_t::set_end(steps, index);
    }

    template<std::size_t FromIndex, std::size_t ToIndex, typename ExecutorImage, std::size_t StepCount>
        requires (FromIndex < StepCount && ToIndex < StepCount)
    static constexpr void set_next(
        fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        root_type& execution_root
    )
    {
        core_t::template set_next<FromIndex, ToIndex>(steps, execution_root);
    }

    template<std::size_t Index, typename ExecutorImage, std::size_t StepCount>
        requires (Index < StepCount)
    static constexpr void set_end(fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps)
    {
        core_t::template set_end<Index>(steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_next(
        fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        std::size_t from_index,
        std::size_t to_index,
        root_type& execution_root
    )
    {
        return core_t::set_next(steps, from_index, to_index, execution_root);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool set_end(
        fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps,
        std::size_t index
    )
    {
        return core_t::set_end(steps, index);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& image,
        const root_type& execution_root,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::validate(image, execution_root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& root,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::validate(root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::validate_selector_preserved(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved_from_entry(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_steps_reachable(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::all_steps_reachable(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_dispatch_reachable(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::template all_dispatch_reachable<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool is_acyclic(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::template is_acyclic<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_no_empty_loops(
        const root_type& image,
        const descriptor_step<ExecutorImage> (&steps)[StepCount]
    )
    {
        return core_t::template validate_no_empty_loops<EntryPosition>(image, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& image,
        const root_type& execution_root,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::validate(image, execution_root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& root,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::validate(root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::validate_selector_preserved(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved_from_entry(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_steps_reachable(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::all_steps_reachable(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_dispatch_reachable(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::template all_dispatch_reachable<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool is_acyclic(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::template is_acyclic<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_no_empty_loops(
        const root_type& image,
        const std::array<descriptor_step<ExecutorImage>, StepCount>& steps
    )
    {
        return core_t::template validate_no_empty_loops<EntryPosition>(image, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& image,
        const root_type& execution_root,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::validate(image, execution_root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate(
        const root_type& root,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::validate(root, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::validate_selector_preserved(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_selector_preserved_from_entry(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
    }

    template<typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_steps_reachable(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::all_steps_reachable(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool all_dispatch_reachable(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::template all_dispatch_reachable<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool is_acyclic(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::template is_acyclic<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename ExecutorImage, std::size_t StepCount>
    static constexpr bool validate_no_empty_loops(
        const root_type& image,
        const fixed_descriptor_step_chain<ExecutorImage, StepCount>& steps
    )
    {
        return core_t::template validate_no_empty_loops<EntryPosition>(image, steps);
    }

    // Mode B: 可変サイズパックチェーン (16Bヘッダ: CBR1/CSAR/CDAR/CLLR)
    template<typename... StepImages>
    using step_chain_for = typename core_t::template step_chain_for<StepImages...>;

    template<typename... StepImages>
        requires (sizeof...(StepImages) > 0)
    static consteval auto plan_step_ring(const StepImages&... images)
    {
        return core_t::plan_step_ring(images...);
    }

    template<typename... StepImages>
        requires (sizeof...(StepImages) > 0)
    static consteval auto plan_steps(const StepImages&... images)
    {
        return core_t::plan_steps(images...);
    }

    template<typename... StepImages>
        requires (sizeof...(StepImages) > 0)
    static constexpr descriptor_step_chain<std::remove_cvref_t<StepImages>...> make_step_ring(
        const descriptor_step_chain<std::remove_cvref_t<StepImages>...>& self,
        root_type& execution_root,
        const StepImages&... images
    )
    {
        return core_t::make_step_ring(self, execution_root, images...);
    }

    template<typename... StepImages>
        requires (sizeof...(StepImages) > 0)
    static constexpr descriptor_step_chain<std::remove_cvref_t<StepImages>...> make_steps(
        const descriptor_step_chain<std::remove_cvref_t<StepImages>...>& self,
        root_type& execution_root,
        const StepImages&... images
    )
    {
        return core_t::make_steps(self, execution_root, images...);
    }

    template<std::size_t StartIndex = 0, typename... StepImages>
    static constexpr void initialize_selector(
        root_type& image,
        root_type& execution_root,
        const descriptor_step_chain<StepImages...>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::initialize_selector(image, execution_root, steps, start);
    }

    template<std::size_t StartIndex = 0, typename... StepImages>
    static constexpr void connect_selector(
        root_type& root,
        const descriptor_step_chain<StepImages...>& steps,
        start_at<StartIndex> start = {}
    )
    {
        core_t::connect_selector(root, steps, start);
    }

    template<RuntimeDispatchPolicy Policy = auto_dispatch, typename... StepImages>
    static constexpr bool connect_selector(
        root_type& root,
        const descriptor_step_chain<StepImages...>& steps,
        std::size_t start_index,
        Policy policy = {}
    )
    {
        return core_t::template connect_selector<Policy>(root, steps, start_index, policy);
    }

    template<std::size_t FromIndex, std::size_t ToIndex, typename... StepImages>
        requires (FromIndex < sizeof...(StepImages) && ToIndex < sizeof...(StepImages))
    static constexpr void set_next(
        descriptor_step_chain<StepImages...>& steps,
        root_type& execution_root
    )
    {
        core_t::template set_next<FromIndex, ToIndex>(steps, execution_root);
    }

    template<std::size_t Index, typename... StepImages>
        requires (Index < sizeof...(StepImages))
    static constexpr void set_end(descriptor_step_chain<StepImages...>& steps)
    {
        core_t::template set_end<Index>(steps);
    }

    template<typename... StepImages>
    static constexpr bool set_next(
        descriptor_step_chain<StepImages...>& steps,
        std::size_t from_index,
        std::size_t to_index,
        root_type& execution_root
    )
    {
        return core_t::set_next(steps, from_index, to_index, execution_root);
    }

    template<typename... StepImages>
    static constexpr bool set_end(
        descriptor_step_chain<StepImages...>& steps,
        std::size_t index
    )
    {
        return core_t::set_end(steps, index);
    }

    template<typename... StepImages>
    static constexpr bool validate(
        const root_type& image,
        const root_type& execution_root,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::validate(image, execution_root, steps);
    }

    template<typename... StepImages>
    static constexpr bool validate(
        const root_type& root,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::validate(root, steps);
    }

    template<typename... StepImages>
    static constexpr bool validate_selector_preserved(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::validate_selector_preserved(image, steps);
    }

    template<typename EntryPosition, typename... StepImages>
    static constexpr bool validate_selector_preserved_from_entry(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
    }

    template<typename... StepImages>
    static constexpr bool all_steps_reachable(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::all_steps_reachable(image, steps);
    }

    template<typename EntryPosition, typename... StepImages>
    static constexpr bool all_dispatch_reachable(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::template all_dispatch_reachable<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename... StepImages>
    static constexpr bool is_acyclic(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::template is_acyclic<EntryPosition>(image, steps);
    }

    template<typename EntryPosition, typename... StepImages>
    static constexpr bool validate_no_empty_loops(
        const root_type& image,
        const descriptor_step_chain<StepImages...>& steps
    )
    {
        return core_t::template validate_no_empty_loops<EntryPosition>(image, steps);
    }
};

} // namespace gpdma

namespace gpdma::check
{

template<typename DispatchLayout, typename ROOT, typename ExecutorImage, std::size_t StepCount>
    requires detail::DispatchLayoutType<DispatchLayout>
constexpr bool links(
    const ROOT& image,
    const ROOT& execution_root,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::validate(image, execution_root, steps);
}

template<typename DispatchLayout, typename ROOT, typename ExecutorImage, std::size_t StepCount>
    requires detail::DispatchLayoutType<DispatchLayout>
constexpr bool links(
    const ROOT& root,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::validate(root, steps);
}

template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition>)
constexpr bool links(
    const ROOT& image,
    const ROOT& execution_root,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate(image, execution_root, steps);
}

template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition>)
constexpr bool links(
    const ROOT& root,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate(root, steps);
}

// SelectorがCTR1/CTR2を持たない型（BSD/1BSD/2BSD）の場合に、周回経路や初回経路で
// Selector用のCTR1/CTR2条件が壊されないことを検証する。
template<typename DispatchLayout, typename ROOT, typename ExecutorImage, std::size_t StepCount>
    requires detail::DispatchLayoutType<DispatchLayout>
constexpr bool selector_preserved(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::validate_selector_preserved(image, steps);
}

template<
    typename EntryPosition,
    typename DispatchLayout,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout>)
constexpr bool selector_preserved(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::template validate_selector_preserved_from_entry<EntryPosition>(
        image,
        steps
    );
}

template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition>)
constexpr bool selector_preserved(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate_selector_preserved(image, steps);
}

template<
    typename EntryPosition,
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (
        NodePosition<EntryPosition> &&
        NodePosition<SelectorPosition> &&
        NodePosition<ExecutorPosition>
    )
constexpr bool selector_preserved(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
}

// Descriptorステップの未使用検出および動的分岐込みの全ノード到達性検査
template<typename DispatchLayout, typename ROOT, typename ExecutorImage, std::size_t StepCount>
    requires detail::DispatchLayoutType<DispatchLayout>
constexpr bool steps_reachable(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::all_steps_reachable(image, steps);
}

template<
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition>)
constexpr bool steps_reachable(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::all_steps_reachable(image, steps);
}

template<
    typename EntryPosition,
    typename DispatchLayout,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout>)
constexpr bool all_reachable(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::template all_dispatch_reachable<EntryPosition>(image, steps);
}

template<
    typename EntryPosition,
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (
        NodePosition<EntryPosition> &&
        NodePosition<SelectorPosition> &&
        NodePosition<ExecutorPosition>
    )
constexpr bool all_reachable(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template all_dispatch_reachable<EntryPosition>(image, steps);
}

template<
    typename EntryPosition,
    typename DispatchLayout,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout>)
constexpr bool acyclic(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::template is_acyclic<EntryPosition>(image, steps);
}

template<
    typename EntryPosition,
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (
        NodePosition<EntryPosition> &&
        NodePosition<SelectorPosition> &&
        NodePosition<ExecutorPosition>
    )
constexpr bool acyclic(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template is_acyclic<EntryPosition>(image, steps);
}

template<
    typename EntryPosition,
    typename DispatchLayout,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout>)
constexpr bool no_empty_loops(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return DispatchLayout::template validate_no_empty_loops<EntryPosition>(image, steps);
}

template<
    typename EntryPosition,
    typename SelectorPosition,
    typename ExecutorPosition,
    typename ROOT,
    typename ExecutorImage,
    std::size_t StepCount
>
    requires (
        NodePosition<EntryPosition> &&
        NodePosition<SelectorPosition> &&
        NodePosition<ExecutorPosition>
    )
constexpr bool no_empty_loops(
    const ROOT& image,
    const descriptor_step<ExecutorImage> (&steps)[StepCount]
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template validate_no_empty_loops<EntryPosition>(image, steps);
}

// ============================================================================
// std::array / descriptor_step_chain 向けフリー関数オーバーロード
// ============================================================================

template<typename DispatchLayout, typename ROOT, typename Steps>
    requires (detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool links(
    const ROOT& image,
    const ROOT& execution_root,
    const Steps& steps
)
{
    return DispatchLayout::validate(image, execution_root, steps);
}

template<typename DispatchLayout, typename ROOT, typename Steps>
    requires (detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool links(
    const ROOT& root,
    const Steps& steps
)
{
    return DispatchLayout::validate(root, steps);
}

template<typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool links(
    const ROOT& image,
    const ROOT& execution_root,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate(image, execution_root, steps);
}

template<typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool links(
    const ROOT& root,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate(root, steps);
}

template<typename DispatchLayout, typename ROOT, typename Steps>
    requires (detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool selector_preserved(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::validate_selector_preserved(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool selector_preserved(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
}

template<typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool selector_preserved(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::validate_selector_preserved(image, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool selector_preserved(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template validate_selector_preserved_from_entry<EntryPosition>(image, steps);
}

template<typename DispatchLayout, typename ROOT, typename Steps>
    requires (detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool steps_reachable(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::all_steps_reachable(image, steps);
}

template<typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool steps_reachable(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::all_steps_reachable(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool all_reachable(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::template all_dispatch_reachable<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool all_reachable(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template all_dispatch_reachable<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool acyclic(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::template is_acyclic<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool acyclic(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template is_acyclic<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool no_empty_loops(
    const ROOT& image,
    const Steps& steps
)
{
    return DispatchLayout::template validate_no_empty_loops<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps> && !std::is_array_v<Steps>)
constexpr bool no_empty_loops(
    const ROOT& image,
    const Steps& steps
)
{
    return descriptor_dispatch_layout<
        SelectorPosition,
        ExecutorPosition,
        std::remove_cvref_t<ROOT>
    >::template validate_no_empty_loops<EntryPosition>(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps>)
constexpr bool dispatcher(
    const ROOT& image,
    const ROOT& execution_root,
    const Steps& steps
)
{
    return
        links<DispatchLayout>(image, execution_root, steps) &&
        settings(image) &&
        entry_init<EntryPosition>(image) &&
        settings(steps) &&
        selector_preserved<EntryPosition, DispatchLayout>(image, steps) &&
        no_empty_loops<EntryPosition, DispatchLayout>(image, steps) &&
        all_reachable<EntryPosition, DispatchLayout>(image, steps);
}

template<typename EntryPosition, typename DispatchLayout, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && detail::DispatchLayoutType<DispatchLayout> && detail::is_descriptor_steps_v<Steps>)
constexpr bool dispatcher(
    const ROOT& root,
    const Steps& steps
)
{
    return dispatcher<EntryPosition, DispatchLayout>(root, root, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps>)
constexpr bool dispatcher(
    const ROOT& image,
    const ROOT& execution_root,
    const Steps& steps
)
{
    return dispatcher<
        EntryPosition,
        descriptor_dispatch_layout<SelectorPosition, ExecutorPosition, std::remove_cvref_t<ROOT>>
    >(image, execution_root, steps);
}

template<typename EntryPosition, typename SelectorPosition, typename ExecutorPosition, typename ROOT, typename Steps>
    requires (NodePosition<EntryPosition> && NodePosition<SelectorPosition> && NodePosition<ExecutorPosition> && detail::is_descriptor_steps_v<Steps>)
constexpr bool dispatcher(
    const ROOT& root,
    const Steps& steps
)
{
    return dispatcher<EntryPosition, SelectorPosition, ExecutorPosition>(root, root, steps);
}

} // namespace gpdma::check
