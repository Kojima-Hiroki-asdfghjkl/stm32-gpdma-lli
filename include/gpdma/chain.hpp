// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Hiroki Kojima

#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "gpdma/registers.hpp"
#include "gpdma/detail/layout_traits.hpp"

namespace gpdma
{

// LLIのメンバーがGPDMAのレジスタ順と32ビット幅に並んでいるか検査する。
template<typename T>
consteval bool valid_lli_layout()
{
    return detail::valid_lli_layout_impl<T>();
}

// LLI型に含まれるレジスタに対応する更新フラグを生成する
template<typename T>
constexpr uint32_t lli_flags()
{
    return
        detail::_calcCLLR<T>()
        & 0xFFFF0000UL;
}

// CLLRを持つ標準レイアウト型だけをLLIとして受け付ける
template<typename T>
concept LLIType =
    std::same_as<T, std::remove_cvref_t<T>> &&
    valid_lli_layout<T>();

// DESCのメンバーがGPDMAのレジスタ順（CLLRなし）と32ビット幅に並んでいるか検査する。
template<typename T>
consteval bool valid_desc_layout()
{
    return detail::valid_desc_layout_impl<T>();
}

template<typename T>
concept DESCType =
    std::same_as<T, std::remove_cvref_t<T>> &&
    valid_desc_layout<T>();

// 異なるLLI型をそのまま保持する平衡二分木チェーン（標準レイアウト・連続配置）
template<LLIType... Ts>
struct chain;

namespace detail
{

template<std::size_t I, typename T>
struct indexed_type
{
    using type = T;
};

template<typename Seq, typename... Ts>
struct type_map_impl;

template<std::size_t... Is, typename... Ts>
struct type_map_impl<std::index_sequence<Is...>, Ts...>
    : indexed_type<Is, Ts>...
{
};

template<std::size_t I, typename T>
indexed_type<I, T> select_indexed_type(const indexed_type<I, T>&);

template<std::size_t I, typename Map>
using map_element_t = typename decltype(select_indexed_type<I>(Map{}))::type;

template<std::size_t I, typename... Ts>
using pack_element_t = map_element_t<I, type_map_impl<std::index_sequence_for<Ts...>, Ts...>>;

template<std::size_t Offset, typename Seq, typename Map>
struct slice_chain_impl;

template<std::size_t Offset, std::size_t... Is, typename Map>
struct slice_chain_impl<Offset, std::index_sequence<Is...>, Map>
{
    using type = chain<map_element_t<Offset + Is, Map>...>;
};

template<std::size_t I, typename T>
struct indexed_ref
{
    const T& ref;
};

template<typename Seq, typename... Ts>
struct ref_pack_impl;

template<std::size_t... Is, typename... Ts>
struct ref_pack_impl<std::index_sequence<Is...>, Ts...>
    : indexed_ref<Is, Ts>...
{
};

template<std::size_t I, typename T>
constexpr const T& get_ref(const indexed_ref<I, T>& r) noexcept
{
    return r.ref;
}

template<typename Chain, std::size_t BaseIndex, typename Refs>
consteval Chain build_chain_from_refs(const Refs& refs)
{
    if constexpr (Chain::node_count == 1)
    {
        auto copy = get_ref<BaseIndex>(refs);
        copy.CLLR = 0;
        return Chain{ copy };
    }
    else
    {
        return Chain{
            build_chain_from_refs<typename Chain::left_type, BaseIndex>(refs),
            build_chain_from_refs<typename Chain::right_type, BaseIndex + Chain::left_count>(refs)
        };
    }
}

template<std::size_t... Is, typename... Ts>
consteval auto make_chain_impl(std::index_sequence<Is...>, const Ts&... nodes)
{
    const ref_pack_impl<std::index_sequence<Is...>, Ts...> refs{
        indexed_ref<Is, Ts>{ nodes }...
    };
    return build_chain_from_refs<chain<Ts...>, 0>(refs);
}

} // namespace detail

template<LLIType Head>
struct chain<Head>
{
    static constexpr std::size_t node_count = 1;
    Head current;
};

template<
    LLIType First,
    LLIType Second,
    LLIType... Rest
>
struct chain<First, Second, Rest...>
{
    static constexpr std::size_t node_count = 2 + sizeof...(Rest);
    static constexpr std::size_t left_count = node_count / 2;
    static constexpr std::size_t right_count = node_count - left_count;

    using map_type = detail::type_map_impl<
        std::index_sequence_for<First, Second, Rest...>,
        First, Second, Rest...
    >;
    using left_type = typename detail::slice_chain_impl<
        0, std::make_index_sequence<left_count>, map_type
    >::type;
    using right_type = typename detail::slice_chain_impl<
        left_count, std::make_index_sequence<right_count>, map_type
    >::type;

    left_type left;
    right_type right;
};

// LLI値からチェーンを組み立てる。CLLRはグループ生成時に設定する
template<LLIType... Ts>
    requires (sizeof...(Ts) > 0)
consteval auto make_chain(const Ts&... nodes)
{
    return detail::make_chain_impl(std::index_sequence_for<Ts...>{}, nodes...);
}

// CLLBAR基準のオフセットとLLI型の更新フラグから次のCLLR値を作る
template<typename Entry>
constexpr uint32_t start_cllr(
    uint32_t offset
)
{
    return
        lli_flags<Entry>()
        |
        (offset & 0xFFFCU);
}

// チェーンの現在ノード型と、末尾かどうかを取得する
template<typename NODE>
struct node_traits;

template<LLIType HEAD>
struct node_traits<
    chain<HEAD>
>
{
    static constexpr bool last = true;
    static constexpr std::size_t size = 1;

    using current_type = HEAD;
};

template<
    LLIType FIRST,
    LLIType SECOND,
    LLIType... REST
>
struct node_traits<
    chain<
        FIRST,
        SECOND,
        REST...
    >
>
{
    static constexpr bool last = false;
    static constexpr std::size_t size = 2 + sizeof...(REST);

    using current_type = FIRST;
};

template<typename T>
concept ChainType =
    requires {
        typename node_traits<T>::current_type;
    };

// チェーン内の指定したノードを取得する（O(log N)）。
template<std::size_t Index, typename NODE>
constexpr decltype(auto) chain_node_at(
    NODE& node
)
{
    using node_t = std::remove_cvref_t<NODE>;
    if constexpr (node_traits<node_t>::last)
    {
        static_assert(Index == 0, "chain_node_at index out of range");
        return (node);
    }
    else if constexpr (Index < node_t::left_count)
    {
        return chain_node_at<Index>(node.left);
    }
    else
    {
        return chain_node_at<Index - node_t::left_count>(node.right);
    }
}

template<std::size_t Index, typename NODE>
constexpr decltype(auto) chain_node_at(
    const NODE& node
)
{
    using node_t = std::remove_cvref_t<NODE>;
    if constexpr (node_traits<node_t>::last)
    {
        static_assert(Index == 0, "chain_node_at index out of range");
        return (node);
    }
    else if constexpr (Index < node_t::left_count)
    {
        return chain_node_at<Index>(node.left);
    }
    else
    {
        return chain_node_at<Index - node_t::left_count>(node.right);
    }
}

// チェーン内の指定ノード位置をチェーン先頭からのオフセットで求める（O(log N)）。
template<std::size_t Index, typename NODE>
constexpr std::size_t chain_node_offset()
{
    if constexpr (node_traits<NODE>::last)
    {
        static_assert(Index == 0, "chain_node_offset index out of range");
        return offsetof(NODE, current);
    }
    else if constexpr (Index < NODE::left_count)
    {
        return
            offsetof(NODE, left) +
            chain_node_offset<Index, typename NODE::left_type>();
    }
    else
    {
        return
            offsetof(NODE, right) +
            chain_node_offset<Index - NODE::left_count, typename NODE::right_type>();
    }
}

// チェーン内の指定ノード型を取得する（O(1)）。
template<std::size_t Index, typename NODE>
struct chain_node_type;

template<std::size_t Index, LLIType... Ts>
    requires (Index < sizeof...(Ts))
struct chain_node_type<Index, chain<Ts...>>
{
    using type = chain<detail::pack_element_t<Index, Ts...>>;
};

} // namespace gpdma
