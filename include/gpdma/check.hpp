// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Hiroki Kojima

#pragma once

#include <type_traits>

#include "gpdma/group.hpp"
#include "gpdma/detail/check_impl.hpp"

namespace gpdma::check
{

// ROOT内の全LLIのCLLRが終端か、有効なROOT内ノードを指すことを検証する。
template<typename ROOT>
constexpr bool links(
    const ROOT& root
)
{
    return detail::validate_root_impl(root);
}

template<typename ROOT>
    requires (!detail::is_descriptor_steps<std::remove_cvref_t<ROOT>>::value)
constexpr bool uses_2d(const ROOT& root)
{
    return detail::uses_2d_registers_root_impl(root);
}

template<typename ROOT>
    requires (!detail::is_descriptor_steps<std::remove_cvref_t<ROOT>>::value)
constexpr bool settings(const ROOT& root)
{
    return detail::validate_node_settings_impl(root);
}

template<typename EntryPosition, typename ROOT>
constexpr bool entry_init(const ROOT& root)
{
    return detail::validate_entry_init_impl<EntryPosition>(root);
}

template<typename EntryPosition, typename ROOT>
constexpr bool no_empty_loops(const ROOT& root)
{
    return detail::validate_no_empty_loops_entry_impl<EntryPosition>(root);
}

template<typename ROOT>
constexpr bool no_empty_loops(const ROOT& root)
{
    return detail::validate_no_empty_loops_all_impl(root);
}

template<typename EntryPosition, typename ROOT>
constexpr bool nodes_reachable(const ROOT& root)
{
    return detail::all_nodes_reachable_impl<EntryPosition>(root);
}

template<typename EntryPosition, typename ROOT>
constexpr bool acyclic(const ROOT& root)
{
    return detail::is_acyclic_impl<EntryPosition>(root);
}

// ============================================================================
// 推奨複合静的検証エントリポイント
// ============================================================================

template<typename EntryPosition, typename ROOT>
    requires NodePosition<EntryPosition>
constexpr bool group(const ROOT& root)
{
    return
        links(root) &&
        settings(root) &&
        entry_init<EntryPosition>(root) &&
        no_empty_loops<EntryPosition>(root);
}

} // namespace gpdma::check
