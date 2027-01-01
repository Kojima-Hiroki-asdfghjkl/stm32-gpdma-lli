// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Hiroki Kojima

#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "gpdma/detail/group_meta.hpp"

namespace gpdma::detail
{

// 平衡二分木チェーン内を再帰し、次のLLIへのCLLRを設定する（深さ O(log N)）。
// current_offsetはROOT先頭からのバイトオフセット。
template<typename NODE>
constexpr void fixup_chain(
    NODE& node,
    uint32_t current_offset
)
{
    if constexpr (node_traits<NODE>::last)
    {
        node.current.CLLR = 0;
    }
    else
    {
        constexpr uint32_t left_delta =
            static_cast<uint32_t>(offsetof(NODE, left));
        constexpr uint32_t right_delta =
            static_cast<uint32_t>(offsetof(NODE, right));

        fixup_chain(
            node.left,
            current_offset + left_delta
        );
        fixup_chain(
            node.right,
            current_offset + right_delta
        );

        using right_t = typename NODE::right_type;
        using right_head_lli_t = typename node_traits<right_t>::current_type;

        const uint32_t right_head_offset =
            current_offset +
            right_delta +
            static_cast<uint32_t>(chain_node_offset<0, right_t>());

        chain_node_at<NODE::left_count - 1>(node.left).current.CLLR =
            start_cllr<right_head_lli_t>(right_head_offset);
    }
}

template<typename RULE, typename GROUP>
struct valid_wiring_rule : std::false_type
{
};

template<typename FROM, typename TO, typename GROUP>
struct valid_wiring_rule<jump<FROM, TO>, GROUP>
    : std::bool_constant<
        valid_node_position_v<FROM, std::remove_cvref_t<GROUP>> &&
        valid_node_position_v<TO, std::remove_cvref_t<GROUP>>
    >
{
};

template<typename POSITION, typename GROUP>
struct valid_wiring_rule<end_node<POSITION>, GROUP>
    : std::bool_constant<
        valid_node_position_v<POSITION, std::remove_cvref_t<GROUP>>
    >
{
};

template<typename RULES, typename GROUP>
struct valid_wiring_rules : std::false_type
{
};

template<WiringRule... RULES, typename GROUP>
struct valid_wiring_rules<wiring_rules<RULES...>, GROUP>
    : std::bool_constant<(valid_wiring_rule<RULES, GROUP>::value && ...)>
{
};

template<typename RULES, typename GROUP>
inline constexpr bool valid_wiring_rules_v =
    valid_wiring_rules<RULES, GROUP>::value;

template<typename RULE>
struct rule_source_position;

template<typename FROM, typename TO>
struct rule_source_position<jump<FROM, TO>>
{
    using type = FROM;
};

template<typename POSITION>
struct rule_source_position<end_node<POSITION>>
{
    using type = POSITION;
};

template<typename RULE>
using rule_source_position_t = typename rule_source_position<RULE>::type;

template<typename RuleA, typename RuleB, typename GROUP>
inline constexpr bool same_wiring_rule_source_v =
    (node_position_traits_impl<
        std::remove_cvref_t<rule_source_position_t<RuleA>>,
        std::remove_cvref_t<GROUP>
     >::chain_index ==
     node_position_traits_impl<
        std::remove_cvref_t<rule_source_position_t<RuleB>>,
        std::remove_cvref_t<GROUP>
     >::chain_index) &&
    (node_position_traits_impl<
        std::remove_cvref_t<rule_source_position_t<RuleA>>,
        std::remove_cvref_t<GROUP>
     >::node_index ==
     node_position_traits_impl<
        std::remove_cvref_t<rule_source_position_t<RuleB>>,
        std::remove_cvref_t<GROUP>
     >::node_index);

template<typename RULES, typename GROUP>
struct unique_wiring_rule_sources : std::true_type
{
};

template<typename HEAD, typename... TAIL, typename GROUP>
struct unique_wiring_rule_sources<wiring_rules<HEAD, TAIL...>, GROUP>
    : std::bool_constant<
        ((!same_wiring_rule_source_v<HEAD, TAIL, GROUP>) && ...) &&
        unique_wiring_rule_sources<wiring_rules<TAIL...>, GROUP>::value
    >
{
};

template<typename RULES, typename GROUP>
inline constexpr bool unique_wiring_rule_sources_v =
    unique_wiring_rule_sources<RULES, std::remove_cvref_t<GROUP>>::value;

// 宣言されたノード間ジャンプをROOT内オフセットへ解決する。
template<typename FROM, typename TO, WiringRule... RULES, typename... CHAINS>
    requires
        valid_node_position_v<FROM, group<wiring_rules<RULES...>, CHAINS...>> &&
        valid_node_position_v<TO, group<wiring_rules<RULES...>, CHAINS...>>
constexpr void apply_wiring_rule(
    group<wiring_rules<RULES...>, CHAINS...>& root,
    jump<FROM, TO>
)
{
    using root_t = group<wiring_rules<RULES...>, CHAINS...>;
    using from_t = node_position_traits_impl<std::remove_cvref_t<FROM>, root_t>;
    using to_t = node_position_traits_impl<std::remove_cvref_t<TO>, root_t>;

    using target_chain_t =
        typename group_chain_type<
            to_t::chain_index,
            root_t
        >::type;

    using target_node_t =
        typename chain_node_type<
            to_t::node_index,
            target_chain_t
        >::type;

    using target_lli_t =
        typename node_traits<target_node_t>::current_type;

    constexpr std::size_t target_offset =
        group_chain_offset<to_t::chain_index, root_t>() +
        chain_node_offset<to_t::node_index, target_chain_t>();

    static_assert(
        (target_offset & 0x3U) == 0,
        "LLI jump target must be 4-byte aligned"
    );
    static_assert(
        target_offset <= 0xFFFCU,
        "LLI jump target exceeds the 16-bit CLLR.LA offset range"
    );

    auto& from_node = chain_node_at<from_t::node_index>(
        group_chain_at<from_t::chain_index>(root)
    );
    const uint32_t target_cllr =
        start_cllr<target_lli_t>(
            static_cast<uint32_t>(target_offset)
        );
    from_node.current.CLLR = target_cllr;
}

// 宣言されたノード終端指定を適用する。
template<typename POSITION, WiringRule... RULES, typename... CHAINS>
    requires valid_node_position_v<POSITION, group<wiring_rules<RULES...>, CHAINS...>>
constexpr void apply_wiring_rule(
    group<wiring_rules<RULES...>, CHAINS...>& root,
    end_node<POSITION>
)
{
    using root_t = group<wiring_rules<RULES...>, CHAINS...>;
    using position_t = node_position_traits_impl<std::remove_cvref_t<POSITION>, root_t>;

    auto& node = chain_node_at<position_t::node_index>(
        group_chain_at<position_t::chain_index>(root)
    );
    node.current.CLLR = 0;
}

template<typename Group, WiringRule... RULES>
constexpr void apply_wiring_rules(
    Group& root,
    wiring_rules<RULES...>
)
{
    (apply_wiring_rule(root, RULES{}), ...);
}

// チェーンがなくなったら再帰を終了する
template<WiringRule... RULES>
constexpr void fixup_group(
    group<wiring_rules<RULES...>>&,
    uint32_t
)
{
}

template<WiringRule... RULES, typename HEAD>
constexpr void connect_group_lists(
    group<wiring_rules<RULES...>, HEAD>&,
    uint32_t
)
{
}

template<WiringRule... RULES, typename HEAD, typename NEXT, typename... TAIL>
constexpr void connect_group_lists(
    group<wiring_rules<RULES...>, HEAD, NEXT, TAIL...>& grp,
    uint32_t base_offset
)
{
    using group_t = group<wiring_rules<RULES...>, HEAD, NEXT, TAIL...>;
    using tail_group_t = group<wiring_rules<>, NEXT, TAIL...>;

    if constexpr (
        std::is_same_v<
            typename list_traits<HEAD>::group_tag,
            typename list_traits<NEXT>::group_tag
        > &&
        !list_traits<HEAD>::explicit_end
    )
    {
        using next_chain_t = typename list_traits<NEXT>::chain_type;
        using next_lli_t = typename node_traits<next_chain_t>::current_type;

        constexpr std::size_t tail_index =
            node_traits<typename list_traits<HEAD>::chain_type>::size - 1;
        const uint32_t next_chain_offset =
            base_offset +
            offsetof(group_t, tail) +
            offsetof(tail_group_t, head) +
            offsetof(NEXT, chain);

        chain_node_at<tail_index>(grp.head.chain).current.CLLR =
            start_cllr<next_lli_t>(next_chain_offset);
    }

    connect_group_lists(
        grp.tail,
        base_offset + offsetof(group_t, tail)
    );
}

template<
    WiringRule... RULES,
    typename HEAD,
    typename... TAIL
>
constexpr void fixup_group(
    group<
        wiring_rules<RULES...>,
        HEAD,
        TAIL...
    >& grp,
    uint32_t base_offset
)
{
    using group_t =
        group<
            wiring_rules<RULES...>,
            HEAD,
            TAIL...
        >;

    // このチェーンの開始位置を、入れ子グループのオフセットに加算する。
    fixup_chain(
        grp.head.chain,
        base_offset +
        offsetof(group_t, head) +
        offsetof(HEAD, chain)
    );

    // tailの実オフセットを次の再帰に渡し、ROOT基準の位置を保つ。
    const uint32_t next_group_offset =
        base_offset +
        offsetof(
            group_t,
            tail
        );

    fixup_group(
        grp.tail,
        next_group_offset
    );
}

template<
    typename InstanceTag,
    typename GroupTag,
    typename ListTag,
    typename Chain,
    bool ExplicitEnd
>
consteval auto instantiate_list(
    const list<GroupTag, ListTag, Chain, ExplicitEnd>& value
)
{
    using instanced_list_t = list<
        instanced_tag<InstanceTag, GroupTag>,
        ListTag,
        Chain,
        ExplicitEnd
    >;

    return instanced_list_t{value.chain};
}

template<typename InstanceTag, typename List>
struct instantiate_list_type;

template<
    typename InstanceTag,
    typename GroupTag,
    typename ListTag,
    typename Chain,
    bool ExplicitEnd
>
struct instantiate_list_type<InstanceTag, list<GroupTag, ListTag, Chain, ExplicitEnd>>
{
    using type = list<
        instanced_tag<InstanceTag, GroupTag>,
        ListTag,
        Chain,
        ExplicitEnd
    >;
};

template<typename InstanceTag, typename List>
using instantiate_list_type_t =
    typename instantiate_list_type<InstanceTag, std::remove_cvref_t<List>>::type;

template<typename InstanceTag, typename Position>
struct instantiate_position_impl;

template<typename InstanceTag, typename GroupTag, typename ListTag, std::size_t NodeIndex>
struct instantiate_position_impl<InstanceTag, node_at<GroupTag, ListTag, NodeIndex>>
{
    using type = node_at<instanced_tag<InstanceTag, GroupTag>, ListTag, NodeIndex>;
};

template<typename InstanceTag, typename GroupTag, typename ListTag>
struct instantiate_position_impl<InstanceTag, list_entry<GroupTag, ListTag>>
{
    using type = list_entry<instanced_tag<InstanceTag, GroupTag>, ListTag>;
};

template<typename InstanceTag, typename GroupTag, typename ListTag>
struct instantiate_position_impl<InstanceTag, list_tail<GroupTag, ListTag>>
{
    using type = list_tail<instanced_tag<InstanceTag, GroupTag>, ListTag>;
};

template<typename InstanceTag, typename Position>
using instantiate_position_t =
    typename instantiate_position_impl<InstanceTag, std::remove_cvref_t<Position>>::type;

template<typename InstanceTag, typename Rule>
struct instantiate_rule;

template<typename InstanceTag, typename From, typename To>
struct instantiate_rule<InstanceTag, jump<From, To>>
{
    using type = jump<
        instantiate_position_t<InstanceTag, From>,
        instantiate_position_t<InstanceTag, To>
    >;
};

template<typename InstanceTag, typename Position>
struct instantiate_rule<InstanceTag, end_node<Position>>
{
    using type = end_node<
        instantiate_position_t<InstanceTag, Position>
    >;
};

template<typename InstanceTag, typename Rule>
using instantiate_rule_t =
    typename instantiate_rule<InstanceTag, Rule>::type;

template<typename InstanceTag, typename Rules>
struct instantiate_rules;

template<typename InstanceTag, WiringRule... RULES>
struct instantiate_rules<InstanceTag, wiring_rules<RULES...>>
{
    using type = wiring_rules<instantiate_rule_t<InstanceTag, RULES>...>;
};

template<typename InstanceTag, typename Rules>
using instantiate_rules_t =
    typename instantiate_rules<InstanceTag, Rules>::type;

template<typename T>
concept GroupBuildPart =
    is_lli_list_v<T> ||
    is_mutable_lli_group_v<T>;

template<typename T>
struct item_inner_rules
{
    using type = wiring_rules<>;
};

template<WiringRule... RULES, typename HEAD, typename... TAIL>
struct item_inner_rules<group<wiring_rules<RULES...>, HEAD, TAIL...>>
{
    using type = wiring_rules<RULES...>;
};

template<typename T>
using item_inner_rules_t =
    typename item_inner_rules<std::remove_cvref_t<T>>::type;

template<typename T>
struct item_outer_rules
{
    using type = wiring_rules<>;
};

template<WiringRule RULE>
struct item_outer_rules<RULE>
{
    using type = wiring_rules<RULE>;
};

template<typename T>
using item_outer_rules_t =
    typename item_outer_rules<std::remove_cvref_t<T>>::type;

template<typename Rule, typename ShapePack>
struct first_invalid_rule_position
{
    using type = void;
};

template<typename From, typename To, typename ShapePack>
struct first_invalid_rule_position<jump<From, To>, ShapePack>
{
private:
    using from_err = typename shape_position_check<From, ShapePack>::error_type;
    using to_err = typename shape_position_check<To, ShapePack>::error_type;

public:
    using type = std::conditional_t<
        !std::is_void_v<from_err>,
        invalid_wiring_position_error<jump<From, To>, From>,
        std::conditional_t<
            !std::is_void_v<to_err>,
            invalid_wiring_position_error<jump<From, To>, To>,
            void
        >
    >;
};

template<typename Position, typename ShapePack>
struct first_invalid_rule_position<end_node<Position>, ShapePack>
{
private:
    using pos_err = typename shape_position_check<Position, ShapePack>::error_type;

public:
    using type = std::conditional_t<
        !std::is_void_v<pos_err>,
        invalid_wiring_position_error<end_node<Position>, Position>,
        void
    >;
};

template<typename Rules, typename ShapePack>
struct first_invalid_wiring_error
{
    using type = void;
};

template<WiringRule HEAD, WiringRule... TAIL, typename ShapePack>
struct first_invalid_wiring_error<wiring_rules<HEAD, TAIL...>, ShapePack>
{
private:
    using head_err = typename first_invalid_rule_position<HEAD, ShapePack>::type;

public:
    using type = std::conditional_t<
        !std::is_void_v<head_err>,
        head_err,
        typename first_invalid_wiring_error<wiring_rules<TAIL...>, ShapePack>::type
    >;
};

template<typename Rules, typename ShapePack>
using first_invalid_wiring_error_t =
    typename first_invalid_wiring_error<Rules, ShapePack>::type;

template<typename RuleA, typename RuleB, typename ShapePack>
inline constexpr bool same_shape_rule_source_v =
    (shape_position_check<rule_source_position_t<RuleA>, ShapePack>::chain_index ==
     shape_position_check<rule_source_position_t<RuleB>, ShapePack>::chain_index) &&
    (shape_position_check<rule_source_position_t<RuleA>, ShapePack>::node_index ==
     shape_position_check<rule_source_position_t<RuleB>, ShapePack>::node_index);

template<typename HeadRule, typename TailRules, typename ShapePack>
struct find_conflicting_rule_pair
{
    using type = void;
};

template<typename HeadRule, typename NextRule, typename... RestRules, typename ShapePack>
struct find_conflicting_rule_pair<HeadRule, wiring_rules<NextRule, RestRules...>, ShapePack>
{
    using type = std::conditional_t<
        same_shape_rule_source_v<HeadRule, NextRule, ShapePack>,
        conflicting_wiring_rules_error<HeadRule, NextRule>,
        typename find_conflicting_rule_pair<HeadRule, wiring_rules<RestRules...>, ShapePack>::type
    >;
};

template<typename Rules, typename ShapePack>
struct first_conflicting_wiring_error
{
    using type = void;
};

template<WiringRule HEAD, WiringRule... TAIL, typename ShapePack>
struct first_conflicting_wiring_error<wiring_rules<HEAD, TAIL...>, ShapePack>
{
private:
    using pair_err = typename find_conflicting_rule_pair<
        HEAD,
        wiring_rules<TAIL...>,
        ShapePack
    >::type;

public:
    using type = std::conditional_t<
        !std::is_void_v<pair_err>,
        pair_err,
        typename first_conflicting_wiring_error<wiring_rules<TAIL...>, ShapePack>::type
    >;
};

template<typename Rules, typename ShapePack>
using first_conflicting_wiring_error_t =
    typename first_conflicting_wiring_error<Rules, ShapePack>::type;

template<typename... ITEMS>
struct first_bad_build_item_error
{
    using type = void;
};

template<typename HEAD, typename... TAIL>
struct first_bad_build_item_error<HEAD, TAIL...>
{
    using head_t = std::remove_cvref_t<HEAD>;
    using type = std::conditional_t<
        is_finalized_lli_group_impl_v<head_t>,
        finalized_group_immutable_error<>,
        std::conditional_t<
            !(GroupBuildPart<head_t> || WiringRule<head_t>),
            invalid_group_build_item_error<head_t>,
            typename first_bad_build_item_error<TAIL...>::type
        >
    >;
};

template<typename... ITEMS>
using first_bad_build_item_error_t =
    typename first_bad_build_item_error<ITEMS...>::type;

template<typename HEAD, typename... TAIL>
constexpr auto prepend_raw_list(
    const HEAD& head,
    const group<wiring_rules<>, TAIL...>& tail
)
{
    return group<wiring_rules<>, HEAD, TAIL...>{head, tail};
}

template<WiringRule... RULES, typename TAIL_GROUP>
constexpr auto prepend_raw_group(
    const group<wiring_rules<RULES...>>&,
    const TAIL_GROUP& tail
)
{
    return tail;
}

template<WiringRule... RULES, typename HEAD, typename... TAIL, typename TAIL_GROUP>
constexpr auto prepend_raw_group(
    const group<wiring_rules<RULES...>, HEAD, TAIL...>& group,
    const TAIL_GROUP& tail
)
{
    return prepend_raw_list(group.head, prepend_raw_group(group.tail, tail));
}

constexpr auto concat_items_to_raw_group()
{
    return group<wiring_rules<>>{};
}

template<typename HEAD, typename... TAIL>
constexpr auto concat_items_to_raw_group(const HEAD& head, const TAIL&... tail)
{
    if constexpr (is_lli_list_v<HEAD>)
    {
        return prepend_raw_list(head, concat_items_to_raw_group(tail...));
    }
    else if constexpr (is_mutable_lli_group_v<HEAD>)
    {
        return prepend_raw_group(head, concat_items_to_raw_group(tail...));
    }
    else
    {
        return concat_items_to_raw_group(tail...);
    }
}

template<typename CombinedRules, typename... LISTS>
constexpr auto retag_group_rules(
    const group<wiring_rules<>, LISTS...>& raw
)
{
    if constexpr (sizeof...(LISTS) == 0)
    {
        return group<CombinedRules>{};
    }
    else
    {
        return group<CombinedRules, LISTS...>{raw.head, raw.tail};
    }
}

template<typename InstanceTag, WiringRule... RULES>
consteval auto instantiate_group_raw(
    const group<wiring_rules<RULES...>>&
)
{
    using instanced_rules_t =
        instantiate_rules_t<InstanceTag, wiring_rules<RULES...>>;
    return group<instanced_rules_t>{};
}

template<typename InstanceTag, WiringRule... RULES, typename HEAD, typename... TAIL>
consteval auto instantiate_group_raw(
    const group<wiring_rules<RULES...>, HEAD, TAIL...>& grp
)
{
    using instanced_rules_t =
        instantiate_rules_t<InstanceTag, wiring_rules<RULES...>>;

    return group<
        instanced_rules_t,
        instantiate_list_type_t<InstanceTag, HEAD>,
        instantiate_list_type_t<InstanceTag, TAIL>...
    >{
        instantiate_list<InstanceTag>(grp.head),
        instantiate_group_raw<InstanceTag>(grp.tail)
    };
}

void consteval_root_validation_failed();

template<typename CombinedRules, typename... LISTS>
consteval void wire_and_validate_group(
    group<CombinedRules, LISTS...>& root
)
{
    fixup_group(root, 0);
    connect_group_lists(root, 0);
    apply_wiring_rules(root, CombinedRules{});

    // consteval専用のため、不整合があれば定数評価を失敗させてコンパイルエラーにする。
    if (!validate_root_impl(root))
    {
        consteval_root_validation_failed();
    }
}

template<WiringRule... RULES, typename HEAD, typename... TAIL>
consteval auto finalize_validated_mutable_group(
    const group<wiring_rules<RULES...>, HEAD, TAIL...>& root
)
{
    using raw_group_t = group<wiring_rules<>, HEAD, TAIL...>;
    using finalized_t = finalized_group<HEAD, TAIL...>;

    static_assert(
        sizeof(finalized_t) == sizeof(group<wiring_rules<RULES...>, HEAD, TAIL...>),
        "finalized_group must match group size"
    );
    static_assert(
        offsetof(finalized_t, root) == 0,
        "finalized_group root member must start at offset 0"
    );

    if (!validate_root_impl(root))
    {
        consteval_root_validation_failed();
    }

    return finalized_t{raw_group_t{root.head, root.tail}};
}

} // namespace gpdma::detail
