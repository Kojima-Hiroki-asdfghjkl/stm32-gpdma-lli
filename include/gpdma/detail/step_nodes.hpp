// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Hiroki Kojima

#pragma once

#include <cstddef>
#include <type_traits>

namespace gpdma::detail
{

template<template<typename> class StepWrapper, typename... StepImages>
struct step_chain_nodes;

template<template<typename> class StepWrapper, typename HeadImage>
struct step_chain_nodes<StepWrapper, HeadImage>
{
    StepWrapper<HeadImage> current;

    template<std::size_t Index>
    constexpr auto& at() noexcept
    {
        static_assert(Index == 0);
        return current;
    }

    template<std::size_t Index>
    constexpr const auto& at() const noexcept
    {
        static_assert(Index == 0);
        return current;
    }
};

template<
    template<typename> class StepWrapper,
    typename HeadImage,
    typename NextImage,
    typename... TailImages
>
struct step_chain_nodes<StepWrapper, HeadImage, NextImage, TailImages...>
{
    StepWrapper<HeadImage> current;
    step_chain_nodes<StepWrapper, NextImage, TailImages...> next;

    template<std::size_t Index>
    constexpr auto& at() noexcept
    {
        if constexpr (Index == 0)
        {
            return current;
        }
        else
        {
            return next.template at<Index - 1>();
        }
    }

    template<std::size_t Index>
    constexpr const auto& at() const noexcept
    {
        if constexpr (Index == 0)
        {
            return current;
        }
        else
        {
            return next.template at<Index - 1>();
        }
    }
};

template<typename... StepImages>
struct step_image_pack;

template<typename HeadImage>
struct step_image_pack<HeadImage>
{
    HeadImage head;

    template<std::size_t Index>
    constexpr const auto& at() const noexcept
    {
        static_assert(Index == 0);
        return head;
    }
};

template<typename HeadImage, typename NextImage, typename... TailImages>
struct step_image_pack<HeadImage, NextImage, TailImages...>
{
    HeadImage head;
    step_image_pack<NextImage, TailImages...> tail;

    template<std::size_t Index>
    constexpr const auto& at() const noexcept
    {
        if constexpr (Index == 0)
        {
            return head;
        }
        else
        {
            return tail.template at<Index - 1>();
        }
    }
};

template<std::size_t Index, typename Nodes>
constexpr auto& step_node_ref(Nodes& nodes) noexcept
{
    if constexpr (Index == 0)
    {
        return nodes.current;
    }
    else
    {
        return step_node_ref<Index - 1>(nodes.next);
    }
}

template<typename HeadImage>
constexpr step_image_pack<std::remove_cvref_t<HeadImage>>
make_step_image_pack(const HeadImage& head)
{
    return { head };
}

template<typename HeadImage, typename NextImage, typename... TailImages>
constexpr step_image_pack<
    std::remove_cvref_t<HeadImage>,
    std::remove_cvref_t<NextImage>,
    std::remove_cvref_t<TailImages>...
>
make_step_image_pack(
    const HeadImage& head,
    const NextImage& next,
    const TailImages&... tail
)
{
    return { head, make_step_image_pack(next, tail...) };
}

} // namespace gpdma::detail
