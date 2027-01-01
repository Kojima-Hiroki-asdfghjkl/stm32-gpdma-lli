#include "gpdma_lli.hpp"

namespace
{
    using namespace gpdma;

    struct GroupA;
    struct GroupB;
    struct ListA;
    struct ListB;
    struct ListC;
    struct ListD;
    struct InstanceA;
    struct InstanceB;

    [[maybe_unused]] constexpr auto node()
    {
        return make_chain(LLI__t{});
    }

#if defined(UNIQUE_TAGS)
    [[maybe_unused]] constexpr auto root = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupA, ListB>(node()),
        make_list<GroupB, ListA>(node())
    );
    static_assert(std::is_same_v<LLI_12BSD_t, ::gpdma::LLI_12BSD_t>);
    static_assert(::gpdma::check::links(root));
#elif defined(SUBGROUP_COMPOSITION)
    constexpr auto group_a = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupA, ListB>(node())
    );
    constexpr auto group_b = make_group(
        make_list<GroupB, ListC>(node()),
        make_list<GroupB, ListD>(node())
    );
    [[maybe_unused]] constexpr auto root = make_group(
        group_a,
        group_b
    );
#elif defined(REUSE_GROUP)
    constexpr auto group = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupA, ListB>(node())
    );
    constexpr auto instance_a = instantiate<InstanceA>(group);
    constexpr auto instance_b = instantiate<InstanceB>(instance_a);
    [[maybe_unused]] constexpr auto root_b = make_group(instance_b);

    using first_list = decltype(root_b.head);
    static_assert(std::is_same_v<
        typename list_traits<first_list>::group_tag,
        instanced_tag<
            InstanceB,
            instanced_tag<InstanceA, GroupA>
        >
    >);
#elif defined(NODE_INDEX_RANGE)
    constexpr auto root = make_group(
        make_list<GroupA, ListA>(
            make_chain(LLI__t{}, LLI__t{})
        )
    );

    using root_type = decltype(root);

    static_assert(ValidNodePosition<
        node_at<GroupA, ListA, 0>,
        root_type
    >);
    static_assert(ValidNodePosition<
        node_at<GroupA, ListA, 1>,
        root_type
    >);
    static_assert(!ValidNodePosition<
        node_at<GroupA, ListA, 2>,
        root_type
    >);
    static_assert(!ValidNodePosition<
        node_at<GroupB, ListA, 0>,
        root_type
    >);
    static_assert(!ValidNodePosition<
        node_at<GroupA, ListB, 0>,
        root_type
    >);
#elif defined(AUTO_CONNECT_LISTS)
    constexpr auto root = make_group(
        make_list<GroupA, ListA>(
            make_chain(LLI__t{})
        ),
        make_list<GroupA, ListB>(
            make_chain(LLI__t{}, LLI__t{})
        ),
        make_list<GroupB, ListC>(
            make_chain(LLI__t{})
        ),
        make_list<GroupB, ListD>(
            make_chain(LLI__t{}, LLI__t{})
        )
    );

    static_assert(
        chain_node_at<0>(root.head.chain).current.CLLR ==
        start_cllr<node_at<GroupA, ListB, 0>>(root)
    );
    static_assert(
        chain_node_at<1>(root.tail.head.chain).current.CLLR == 0
    );
    static_assert(
        chain_node_at<0>(root.tail.tail.head.chain).current.CLLR ==
        start_cllr<node_at<GroupB, ListD, 0>>(root)
    );
    static_assert(
        chain_node_at<1>(root.tail.tail.tail.head.chain).current.CLLR == 0
    );
#elif defined(EXPLICIT_LIST_END)
    constexpr auto root = make_group(
        make_list<GroupA, ListA>(
            make_chain(LLI__t{}, LLI__t{})
        ),
        end_list(make_list<GroupA, ListB>(
            make_chain(LLI__t{}, LLI__t{})
        )),
        make_list<GroupA, ListC>(
            make_chain(LLI__t{}, LLI__t{})
        )
    );

    static_assert(
        !list_traits<decltype(root.head)>::explicit_end
    );
    static_assert(
        list_traits<decltype(root.tail.head)>::explicit_end
    );
    static_assert(
        chain_node_at<1>(root.head.chain).current.CLLR ==
        start_cllr<node_at<GroupA, ListB, 0>>(root)
    );
    static_assert(
        chain_node_at<0>(root.tail.head.chain).current.CLLR != 0
    );
    static_assert(
        chain_node_at<1>(root.tail.head.chain).current.CLLR == 0
    );
    static_assert(
        chain_node_at<1>(root.tail.tail.head.chain).current.CLLR == 0
    );

    constexpr auto group_template = make_group(
        end_list(make_list<GroupA, ListA>(
            make_chain(LLI__t{}, LLI__t{})
        )),
        make_list<GroupA, ListB>(node())
    );
    constexpr auto instanced_root = instantiate<InstanceA>(group_template);

    using GroupInstance = instanced_tag<InstanceA, GroupA>;

    static_assert(
        list_traits<decltype(instanced_root.head)>::explicit_end
    );
    static_assert(
        chain_node_at<1>(instanced_root.head.chain).current.CLLR == 0
    );
    static_assert(ValidNodePosition<
        node_at<GroupInstance, ListB, 0>,
        decltype(instanced_root)
    >);
#elif defined(MULTIPLE_GROUP_INSTANCES)
    constexpr auto group_template = make_group(
        make_list<GroupA, ListA>(
            make_chain(LLI__t{}, LLI__t{})
        ),
        make_list<GroupA, ListB>(
            make_chain(LLI__t{}, LLI__t{})
        )
    );
    constexpr auto instance_a = instantiate<InstanceA>(group_template);
    constexpr auto instance_b = instantiate<InstanceB>(group_template);
    constexpr auto root = make_group(instance_a, instance_b);

    using GroupInstanceA = instanced_tag<InstanceA, GroupA>;
    using GroupInstanceB = instanced_tag<InstanceB, GroupA>;
    using root_type = decltype(root);

    static_assert(ValidNodePosition<
        node_at<GroupInstanceA, ListA, 1>,
        root_type
    >);
    static_assert(ValidNodePosition<
        node_at<GroupInstanceA, ListB, 1>,
        root_type
    >);
    static_assert(ValidNodePosition<
        node_at<GroupInstanceB, ListA, 1>,
        root_type
    >);
    static_assert(ValidNodePosition<
        node_at<GroupInstanceB, ListB, 1>,
        root_type
    >);

    static_assert(
        start_cllr<node_at<GroupInstanceA, ListA, 0>>(root) !=
        start_cllr<node_at<GroupInstanceB, ListA, 0>>(root)
    );
    static_assert(
        start_cllr<node_at<GroupInstanceA, ListB, 0>>(root) !=
        start_cllr<node_at<GroupInstanceB, ListB, 0>>(root)
    );

    static_assert(
        chain_node_at<1>(root.head.chain).current.CLLR ==
        start_cllr<node_at<GroupInstanceA, ListB, 0>>(root)
    );
    static_assert(
        chain_node_at<1>(root.tail.head.chain).current.CLLR == 0
    );
    static_assert(
        chain_node_at<1>(root.tail.tail.head.chain).current.CLLR ==
        start_cllr<node_at<GroupInstanceB, ListB, 0>>(root)
    );
    static_assert(
        chain_node_at<1>(
            root.tail.tail.tail.head.chain
        ).current.CLLR == 0
    );
#elif defined(LIST_TAG_ONLY)
    constexpr auto root = make_group(
        make_list<ListA>(make_chain(LLI__t{}, LLI__t{}))
    );

    using root_type = decltype(root);

    static_assert(ValidNodePosition<
        node_at<default_group_tag, ListA, 1>,
        root_type
    >);
#elif defined(TAGLESS_LISTS)
    constexpr auto root = make_group(
        make_list(node()),
        make_list(node())
    );

    using root_type = decltype(root);

    static_assert(
        group_traits<std::remove_cvref_t<root_type>>::chain_count == 2
    );
    static_assert(!ValidNodePosition<
        node_at<default_group_tag, ListA, 0>,
        root_type
    >);
#elif defined(FINALIZED_INSTANTIATE_REJECTED)
    constexpr auto finalized_root = finalize_group(
        make_group(make_list<GroupA, ListA>(node()))
    );
    [[maybe_unused]] constexpr auto invalid =
        instantiate<InstanceA>(finalized_root);
#elif defined(FINALIZED_GROUP)
    constexpr auto mutable_root = make_group(
        make_list<GroupA, ListA>(node())
    );
    constexpr auto root = finalize_group(mutable_root);

    using mutable_root_t = std::remove_cv_t<decltype(mutable_root)>;
    using finalized_root_t = std::remove_cv_t<decltype(root)>;

    static_assert(!std::is_same_v<mutable_root_t, finalized_root_t>);
    static_assert(!is_finalized_group_v<mutable_root_t>);
    static_assert(is_finalized_group_v<finalized_root_t>);
    static_assert(sizeof(finalized_root_t) == sizeof(mutable_root_t));
    static_assert(check::links(root));
    static_assert(ValidNodePosition<
        list_entry<GroupA, ListA>,
        finalized_root_t
    >);
    static_assert(
        start_cllr<list_entry<GroupA, ListA>>(root) ==
        start_cllr<list_entry<GroupA, ListA>>(mutable_root)
    );
    static_assert(
        chain_node_at<0>(group_chain_at<0>(root)).current.CLLR == 0
    );

    constexpr auto mutable_dispatch_root = make_group(
        make_list<GroupA, ListA>(
            make_chain(LLI_12BSD_t{}, LLI_12BSD_t{})
        )
    );
    constexpr auto finalized_dispatch_root =
        finalize_group(mutable_dispatch_root);

    using mutable_dispatch_t =
        std::remove_cv_t<decltype(mutable_dispatch_root)>;
    using finalized_dispatch_t =
        std::remove_cv_t<decltype(finalized_dispatch_root)>;
    using dispatch_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        finalized_dispatch_t
    >;

    template<typename Root>
    concept CanConstructDispatchLayout = ValidDescriptorDispatchLayout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        Root
    >;

    template<typename Root>
    concept CanLoadLli =
        FinalizedGroup<Root> &&
        ValidNodePosition<list_entry<GroupA, ListA>, Root>;

    template<typename Root>
    concept CanWireJump = GroupBuildItem<Root>;

    template<typename Root>
    concept CanWireEnd = GroupBuildItem<Root>;

    template<typename Root>
    concept CanInstantiate = MutableGroup<Root>;

    template<typename Root>
    concept CanFinalize = MutableGroup<Root>;

    constexpr auto wired_mutable_root = make_group(
        mutable_root,
        jump<
            list_tail<GroupA, ListA>,
            list_entry<GroupA, ListA>
        >{}
    );
    constexpr auto wired_finalized_root =
        finalize_group(wired_mutable_root);

    static_assert(sizeof(wired_mutable_root) == sizeof(mutable_root));
    static_assert(std::is_same_v<
        std::remove_cv_t<decltype(wired_finalized_root)>,
        finalized_root_t
    >);

    static_assert(
        dispatch_layout_t::selector_to_executor_cllr ==
        start_cllr<list_tail<GroupA, ListA>>(finalized_dispatch_root)
    );
    static_assert(CanConstructDispatchLayout<finalized_dispatch_t>);
    static_assert(!CanConstructDispatchLayout<mutable_dispatch_t>);

    static_assert(CanLoadLli<finalized_root_t>);
    static_assert(!CanLoadLli<mutable_root_t>);
    static_assert(&root.data() == &root.root);

    static_assert(CanWireJump<mutable_root_t>);
    static_assert(!CanWireJump<finalized_root_t>);
    static_assert(CanWireEnd<mutable_root_t>);
    static_assert(!CanWireEnd<finalized_root_t>);
    static_assert(CanInstantiate<mutable_root_t>);
    static_assert(!CanInstantiate<finalized_root_t>);
    static_assert(CanFinalize<mutable_root_t>);
    static_assert(!CanFinalize<finalized_root_t>);
#elif defined(FINALIZED_WIRING_REJECTED)
    constexpr auto finalized_root = finalize_group(
        make_group(make_list<GroupA, ListA>(node()))
    );
    [[maybe_unused]] constexpr auto invalid = make_group(
        finalized_root,
        jump<
            list_tail<GroupA, ListA>,
            list_entry<GroupA, ListA>
        >{}
    );
#elif defined(DECLARATIVE_WIRING_COMPOSITION)
    struct Outer;

    constexpr auto group_a = make_group(
        make_list<GroupA, ListA>(make_chain(LLI__t{}, LLI__t{})),
        make_list<GroupA, ListB>(make_chain(LLI__t{}, LLI__t{})),
        jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListA>>{},
        end_node<list_tail<GroupA, ListA>>{}
    );

    using GroupInstA = instanced_tag<InstanceA, GroupA>;
    using GroupInstB = instanced_tag<InstanceB, GroupA>;

    constexpr auto sub_group = make_group(
        instantiate<InstanceA>(group_a),
        instantiate<InstanceB>(group_a),
        jump<
            list_tail<GroupInstA, ListB>,
            list_entry<GroupInstB, ListA>
        >{},
        end_node<list_tail<GroupInstB, ListB>>{}
    );

    constexpr auto outer_group = make_group(
        make_list<GroupB, ListC>(make_chain(LLI__t{})),
        end_node<list_entry<GroupB, ListC>>{}
    );

    constexpr auto combined_group = make_group(
        sub_group,
        outer_group,
        jump<
            list_tail<GroupInstB, ListB>,
            list_entry<GroupB, ListC>
        >{}
    );

    constexpr auto finalized_combined = finalize_group(combined_group);
    static_assert(check::links(finalized_combined));
    static_assert(sizeof(combined_group) == sizeof(finalized_combined));

    // Inner GroupA(InstanceA) ListA tail overridden by end_node -> 0
    static_assert(
        chain_node_at<1>(group_chain_at<0>(finalized_combined)).current.CLLR == 0
    );
    // Outer sub_group jump overrides inner jump on GroupInstA ListB tail -> GroupInstB ListA entry
    static_assert(
        chain_node_at<1>(group_chain_at<1>(finalized_combined)).current.CLLR ==
        start_cllr<list_entry<GroupInstB, ListA>>(finalized_combined)
    );
    // Outer make_group jump overrides sub_group end_node on GroupInstB ListB tail -> GroupB ListC entry
    static_assert(
        chain_node_at<1>(group_chain_at<3>(finalized_combined)).current.CLLR ==
        start_cllr<list_entry<GroupB, ListC>>(finalized_combined)
    );
    // outer_group end_node preserved -> 0
    static_assert(
        chain_node_at<0>(group_chain_at<4>(finalized_combined)).current.CLLR == 0
    );

    // Nested sub-group instantiation returns a valid group directly
    constexpr auto nested_inst = instantiate<Outer>(sub_group);
    constexpr auto nested_finalized = finalize_group(nested_inst);
    static_assert(check::links(nested_finalized));

    using NestedInstA = instanced_tag<Outer, GroupInstA>;
    using NestedInstB = instanced_tag<Outer, GroupInstB>;
    static_assert(
        chain_node_at<1>(group_chain_at<1>(nested_finalized)).current.CLLR ==
        start_cllr<list_entry<NestedInstB, ListA>>(nested_finalized)
    );
#elif defined(INVALID_JUMP_WIRING)
    [[maybe_unused]] constexpr auto invalid = make_group(
        make_list<GroupA, ListA>(node()),
        jump<list_entry<GroupA, ListA>, list_entry<GroupA, ListB>>{}
    );
#elif defined(INVALID_GROUP_WIRING)
    [[maybe_unused]] constexpr auto invalid = make_group(
        make_list<GroupA, ListA>(node()),
        end_node<node_at<GroupA, ListA, 99>>{}
    );
#elif defined(DUPLICATE_HEAD)
    [[maybe_unused]] constexpr auto root = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupA, ListA>(node()),
        make_list<GroupB, ListB>(node())
    );
#elif defined(DUPLICATE_TAIL)
    [[maybe_unused]] constexpr auto root = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupB, ListB>(node()),
        make_list<GroupB, ListB>(node())
    );
#elif defined(DESCRIPTOR_DISPATCH_EXTENDED)
    constexpr uint32_t valid_ctr1 = 0x000A'400AUL;
    constexpr uint32_t valid_ctr2 = 0x0000'0200UL;

    template<typename SelectorLLI, typename ExecutorLLI, typename ExecutorImage>
    concept CanConstruct4ArgDispatch =
        ValidDescriptorDispatchLayout<
            list_entry<GroupA, ListA>,
            list_tail<GroupA, ListA>,
            std::remove_cv_t<decltype(finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(SelectorLLI{}, ExecutorLLI{})
                    )
                )
            ))>
        > &&
        detail::valid_descriptor_executor_match_v<
            list_tail<GroupA, ListA>,
            ExecutorImage,
            std::remove_cv_t<decltype(finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(SelectorLLI{}, ExecutorLLI{})
                    )
                )
            ))>
        > &&
        detail::valid_descriptor_step_size_v<ExecutorImage>;

    template<typename SelectorLLI, typename ExecutorLLI>
    concept CanConstruct3ArgDispatch = ValidDescriptorDispatchLayout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        std::remove_cv_t<decltype(finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(SelectorLLI{}, ExecutorLLI{})
                )
            )
        ))>
    >;

    // Verify GPDMA_Flag::UT3 (bit 26) and UB2 (bit 25) match RM0456 / stm32u575xx.h
    static_assert(GPDMA_Flag::UT3 == 0x0400'0000UL);
    static_assert(GPDMA_Flag::UB2 == 0x0200'0000UL);
    static_assert(lli_flags<LLI__3_t>() == (GPDMA_Flag::UT3 | GPDMA_Flag::ULL));
    static_assert(lli_flags<LLI__B2_t>() == (GPDMA_Flag::UB2 | GPDMA_Flag::ULL));

    // Valid Selector types: 12BSD, 1BSD, 2BSD, BSD
    static_assert(CanConstruct3ArgDispatch<LLI_12BSD_t, LLI_12BSD_t>);
    static_assert(CanConstruct3ArgDispatch<LLI_1BSD_t, LLI_12BSD_t>);
    static_assert(CanConstruct3ArgDispatch<LLI_2BSD_t, LLI_12BSD_t>);
    static_assert(CanConstruct3ArgDispatch<LLI_BSD_t, LLI_12BSD_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI_S_t, DESC_S_t>);

    // Invalid Selector types
    static_assert(!CanConstruct3ArgDispatch<LLI_SD_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI_12BS_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI_12BD_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI_12BSD_B2_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI_12BSD_3_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI_12BSD_3B2_t, LLI_12BSD_t>);
    static_assert(!CanConstruct3ArgDispatch<LLI__t, LLI_12BSD_t>);

    // Representative DESC_* across all 4 groups (including non-SD types) and LLI_* types
    static_assert(CanConstruct4ArgDispatch<LLI_12BSD_t, LLI_S_t, DESC_S_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_1BSD_t, LLI_D_t, DESC_D_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_2BSD_t, LLI_B_t, DESC_B_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI__B2_t, DESC__B2_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI__3_t, DESC__3_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI__3B2_t, DESC__3B2_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_12BSD_t, LLI_12BSD_3B2_t, DESC_12BSD_3B2_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI__t, LLI__t>);
    static_assert(CanConstruct4ArgDispatch<LLI_BSD_t, LLI_SD_t, LLI_SD_t>);
    static_assert(CanConstruct4ArgDispatch<LLI_12BSD_t, LLI_12BSD_3B2_t, LLI_12BSD_3B2_t>);

    // Mismatched ExecutorImage rejected
    static_assert(!CanConstruct4ArgDispatch<LLI_12BSD_t, LLI_12BSD_t, DESC_SD_t>);
    static_assert(!CanConstruct4ArgDispatch<LLI_12BSD_t, LLI_SD_t, DESC_12BSD_t>);

    // Constexpr end-to-end tests: 3-arg layout with LLI_BSD_t + LLI_B_t(.CBR1=0) dynamic branching
    constexpr bool test_dynamic_branch_dispatch()
    {
        auto root = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_BSD_t{}, LLI_B_t{})
                ),
                make_list<GroupA, ListB>(
                    make_chain(LLI__t{})
                ),
                make_list<GroupB, ListC>(
                    make_chain(LLI__t{})
                )
            )
        );
        using root_t = decltype(root);
        using layout_t = descriptor_dispatch_layout<
            list_entry<GroupA, ListA>,
            list_tail<GroupA, ListA>,
            root_t
        >;

        constexpr uint32_t branch_b = start_cllr<list_entry<GroupA, ListB>>(root);
        constexpr uint32_t branch_c = start_cllr<list_entry<GroupB, ListC>>(root);

        descriptor_step<LLI_B_t> steps[3] = {
            layout_t::make_step(&steps[1], root, LLI_B_t{ .CBR1 = 0, .CLLR = branch_b }),
            layout_t::make_step(&steps[2], root, LLI_B_t{ .CBR1 = 0, .CLLR = branch_c }),
            layout_t::make_step(nullptr, root, LLI_B_t{ .CBR1 = 0, .CLLR = 0 })
        };

        layout_t::connect_selector(root, steps, start_at<0>{});
        if (!check::links<layout_t>(root, steps))
        {
            return false;
        }
        if (!check::links<list_entry<GroupA, ListA>, list_tail<GroupA, ListA>>(root, steps))
        {
            return false;
        }

        // Negative constexpr checks
        {
            auto bad_cbr1 = root;
            chain_node_at<0>(group_chain_at<0>(bad_cbr1)).current.CBR1 += 4;
            if (check::links<layout_t>(bad_cbr1, root, steps)) return false;
        }
        {
            auto bad_cllr = root;
            chain_node_at<0>(group_chain_at<0>(bad_cllr)).current.CLLR = 0;
            if (check::links<layout_t>(bad_cllr, root, steps)) return false;
        }
        {
            auto r2 = root;
            descriptor_step<LLI_B_t> bad_steps[2] = {
                layout_t::make_step(&bad_steps[1], r2, LLI_B_t{ .CBR1 = 0, .CLLR = branch_b }),
                layout_t::make_step(&bad_steps[2], r2, LLI_B_t{ .CBR1 = 0, .CLLR = 0 }) // out-of-range next
            };
            layout_t::connect_selector(r2, bad_steps);
            if (check::links<layout_t>(r2, bad_steps)) return false;
        }
        {
            auto r2 = root;
            descriptor_step<LLI_B_t> bad_target[1] = {
                layout_t::make_step(&bad_target[0], r2, LLI_B_t{ .CBR1 = 0, .CLLR = 0x1234U })
            };
            layout_t::connect_selector(r2, bad_target);
            if (check::links<layout_t>(r2, bad_target)) return false;
        }
        // Reject LLI_B_t with BNDT > 0 (missing CSAR/CDAR would overwrite EXECUTION_ROOT)
        {
            auto r2 = root;
            descriptor_step<LLI_B_t> bad_nonzero[1] = {
                layout_t::make_step(&bad_nonzero[0], r2, LLI_B_t{ .CBR1 = 4, .CLLR = branch_b })
            };
            layout_t::connect_selector(r2, bad_nonzero);
            if (check::links<layout_t>(r2, bad_nonzero)) return false;
        }
        // Reject LLI__t Executor (implicit BNDT = sizeof(step) > 0 without CSAR/CDAR)
        {
            auto root_no_cbr1 = finalize_group(
                make_group(
                    make_list<GroupA, ListA>(make_chain(LLI_BSD_t{}, LLI__t{})),
                    make_list<GroupA, ListB>(make_chain(LLI__t{}))
                )
            );
            using no_cbr1_layout_t = descriptor_dispatch_layout<
                list_entry<GroupA, ListA>,
                list_tail<GroupA, ListA>,
                decltype(root_no_cbr1)
            >;
            descriptor_step<LLI__t> bad_implicit[1] = {
                no_cbr1_layout_t::make_step(
                    nullptr,
                    root_no_cbr1,
                    LLI__t{ .CLLR = start_cllr<list_entry<GroupA, ListB>>(root_no_cbr1) }
                )
            };
            no_cbr1_layout_t::connect_selector(root_no_cbr1, bad_implicit);
            if (check::links<no_cbr1_layout_t>(root_no_cbr1, bad_implicit)) return false;
        }

        return true;
    }
    static_assert(test_dynamic_branch_dispatch());

    // Constexpr tests: LLI_12BSD_t Selector CTR1/CTR2 mandatory vs free bits & DESC_SD_t / DESC_BS_t / DESC_S_t
    constexpr bool test_12bsd_selector_and_desc_s()
    {
        uint32_t dummy_buf = 0;
        uint32_t dummy_dst = 0;
        auto root = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(
                        LLI_12BSD_t{
                            .CTR1 = valid_ctr1 | 0xC0F0'00F0UL, // custom SAP/DAP/SSEC/DSEC/bursts allowed
                            .CTR2 = valid_ctr2 | 0xC000'0000UL  // custom TCEM allowed
                        },
                        LLI_SD_t{}
                    )
                )
            )
        );
        using root_t = decltype(root);
        using layout_t = descriptor_dispatch_layout<
            list_entry<GroupA, ListA>,
            list_tail<GroupA, ListA>,
            root_t
        >;

        descriptor_step<DESC_SD_t> steps[2] = {
            layout_t::make_step(&steps[1], root, DESC_SD_t{ .CSAR_pointer = &dummy_buf, .CDAR_pointer = &dummy_dst }),
            layout_t::make_step(&steps[0], root, DESC_SD_t{ .CSAR = 0x2000'0000UL, .CDAR = 0x4000'0000UL })
        };

        layout_t::connect_selector(root, steps);
        if (!check::links<layout_t>(root, steps))
        {
            return false;
        }

        // Hardware-triggered Selector (SWREQ = 0) is now allowed
        {
            auto hw_trig = root;
            chain_node_at<0>(group_chain_at<0>(hw_trig)).current.CTR2 = 0x010B'0000UL;
            if (!check::links<layout_t>(hw_trig, root, steps)) return false;
        }

        // Valid 0-byte preload with DESC_BS_t (CBR1 = 0, no CDAR)
        {
            auto root_bs = finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(
                            LLI_12BSD_t{ .CTR1 = valid_ctr1, .CTR2 = valid_ctr2 },
                            LLI_BS_t{}
                        )
                    )
                )
            );
            using bs_layout_t = descriptor_dispatch_layout<
                list_entry<GroupA, ListA>,
                list_tail<GroupA, ListA>,
                decltype(root_bs)
            >;
            descriptor_step<DESC_BS_t> bs_steps[1] = {
                bs_layout_t::make_step(&bs_steps[0], root_bs, DESC_BS_t{ .CBR1 = 0, .CSAR_pointer = &dummy_buf })
            };
            bs_layout_t::connect_selector(root_bs, bs_steps);
            if (!check::links<bs_layout_t>(root_bs, bs_steps)) return false;
        }

        // Invalid: DESC_S_t (missing CDAR with implicit BNDT = sizeof(step) > 0) must be rejected
        {
            auto root_s = finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(
                            LLI_12BSD_t{ .CTR1 = valid_ctr1, .CTR2 = valid_ctr2 },
                            LLI_S_t{}
                        )
                    )
                )
            );
            using s_layout_t = descriptor_dispatch_layout<
                list_entry<GroupA, ListA>,
                list_tail<GroupA, ListA>,
                decltype(root_s)
            >;
            descriptor_step<DESC_S_t> s_steps[1] = {
                s_layout_t::make_step(&s_steps[0], root_s, DESC_S_t{ .CSAR_pointer = &dummy_buf })
            };
            s_layout_t::connect_selector(root_s, s_steps);
            if (check::links<s_layout_t>(root_s, s_steps)) return false;
        }

        // Bad CTR1: SINC=0
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 &= ~0x0000'0008UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad CTR1: PAM != 0
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 |= 0x0000'0800UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad CTR1: SDW != word
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 &= ~0x0000'0003UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad CTR1: SBX=1
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 |= 0x0000'2000UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad CTR2: PFREQ=1
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR2 |= 0x0000'1000UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad CTR2: TRIGPOL == 0b11 (reserved)
        {
            auto bad = root;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR2 |= 0x0300'0000UL;
            if (check::links<layout_t>(bad, root, steps)) return false;
        }
        // Bad step.next_selector_cllr
        {
            auto r2 = root;
            descriptor_step<DESC_SD_t> bad_steps[1] = {
                layout_t::make_step(&bad_steps[0], r2, DESC_SD_t{ .CSAR_pointer = &dummy_buf, .CDAR_pointer = &dummy_dst })
            };
            bad_steps[0].next_selector_cllr = 0;
            layout_t::connect_selector(r2, bad_steps);
            if (check::links<layout_t>(r2, bad_steps)) return false;
        }
        // Bad step.next_selector_cdar_pointer
        {
            auto r2 = root;
            descriptor_step<DESC_SD_t> bad_steps[1] = {
                layout_t::make_step(&bad_steps[0], r2, DESC_SD_t{ .CSAR_pointer = &dummy_buf, .CDAR_pointer = &dummy_dst })
            };
            bad_steps[0].next_selector_cdar_pointer = &dummy_buf;
            layout_t::connect_selector(r2, bad_steps);
            if (check::links<layout_t>(r2, bad_steps)) return false;
        }

        return true;
    }
    static_assert(test_12bsd_selector_and_desc_s());
#elif defined(DESCRIPTOR_MISMATCHED_EXECUTOR_REJECTED)
    constexpr auto root = finalize_group(
        make_group(
            make_list<GroupA, ListA>(make_chain(LLI_12BSD_t{}, LLI_12BSD_t{}))
        )
    );
    using invalid_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        std::remove_cv_t<decltype(root)>
    >;
    [[maybe_unused]] constexpr auto step = invalid_layout_t::make_step(
        nullptr,
        const_cast<std::remove_cv_t<decltype(root)>&>(root),
        DESC_SD_t{}
    );
#elif defined(DESCRIPTOR_INVALID_SELECTOR_REJECTED)
    constexpr auto root = finalize_group(
        make_group(
            make_list<GroupA, ListA>(make_chain(LLI_SD_t{}, LLI_12BSD_t{}))
        )
    );
    using invalid_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        std::remove_cv_t<decltype(root)>
    >;
    [[maybe_unused]] constexpr auto cllr = invalid_layout_t::selector_to_executor_cllr;
#elif defined(DESCRIPTOR_NON_ADJACENT_REJECTED)
    constexpr auto root = finalize_group(
        make_group(
            make_list<GroupA, ListA>(make_chain(LLI_12BSD_t{}, LLI__t{}, LLI_12BSD_t{}))
        )
    );
    using invalid_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        std::remove_cv_t<decltype(root)>
    >;
    [[maybe_unused]] constexpr auto cllr = invalid_layout_t::selector_to_executor_cllr;
#elif defined(GRAPH_AND_SETTINGS_CHECKS)
    constexpr uint32_t sel_ctr1 = 0x000A'400AUL;
    constexpr uint32_t sel_ctr2 = 0x0000'0200UL;
    constexpr uint32_t tx_ctr1  = 0x0000'4008UL; // byte width, SINC=1, DINC=0
    constexpr uint32_t tx_ctr2  = 0x0000'0407UL;

    // 1. uses_2d_registers & validate_node_settings / validate_step_settings
    constexpr bool test_2d_and_usef_settings()
    {
        constexpr auto root_1d = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(
                        LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 16 },
                        LLI_SD_t{}
                    )
                )
            )
        );
        constexpr auto root_2d = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_B2_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 16 })
                )
            )
        );
        if (check::uses_2d(root_1d)) return false;
        if (!check::uses_2d(root_2d)) return false;
        if (!check::settings(root_1d)) return false;

        // Invalid SDW_LOG2 == 3 (64-bit reserved)
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 = 0x0002'0003UL;
            if (check::settings(bad)) return false;
        }
        // Invalid DDW_LOG2 == 3
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 = 0x0003'0002UL;
            if (check::settings(bad)) return false;
        }
        // Invalid SBX on byte width
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 = 0x0000'2000UL;
            if (check::settings(bad)) return false;
        }
        // Invalid DHX on half-word destination
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CTR1 = 0x0801'0002UL;
            if (check::settings(bad)) return false;
        }
        // Invalid CBR1 reserved bit 27
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CBR1 = 0x0800'0004UL;
            if (check::settings(bad)) return false;
        }
        // Invalid BNDT % src_width != 0 (word source width = 4, BNDT = 6)
        {
            auto bad = root_1d;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CBR1 = 6;
            if (check::settings(bad)) return false;
        }

        // Step settings & 2D step detection
        descriptor_step<DESC_12BSD_t> steps_1d[1] = {
            { .executor = DESC_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 8 } }
        };
        descriptor_step<DESC_12BSD_3_t> steps_2d[1] = {
            { .executor = DESC_12BSD_3_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 6 } } // 6 % 4 != 0
        };
        if (check::uses_2d(steps_1d)) return false;
        if (!check::uses_2d(steps_2d)) return false;
        if (!check::settings(steps_1d)) return false;
        if (check::settings(steps_2d)) return false;

        // CBR1 2D/block-repeat bits (BRC / BRSDEC) detection on 1D structs
        {
            auto brc_root = root_1d;
            chain_node_at<0>(group_chain_at<0>(brc_root)).current.CBR1 = (1UL << 16) | 4UL; // BRC=1
            if (!check::uses_2d(brc_root)) return false;

            descriptor_step<DESC_12BSD_t> brsdec_step[1] = {
                { .executor = DESC_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = (1UL << 30) | 4UL } }
            };
            if (!check::uses_2d(brsdec_step)) return false;
        }

        // Inherited SDW_LOG2 alignment check across static CLLR & Selector->Executor
        {
            constexpr auto inherited_bad = finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(
                            LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 }, // SDW = 4
                            LLI_BSD_t{ .CBR1 = 6 } // 6 % 4 != 0
                        )
                    )
                )
            );
            if (check::settings(inherited_bad)) return false;

            descriptor_step<DESC_BSD_t> bad_bsd_step[1] = {
                { .executor = DESC_BSD_t{ .CBR1 = 10 } } // Selector SDW = 4, 10 % 4 != 0
            };
            if (check::settings(bad_bsd_step)) return false;
        }

        return true;
    }
    static_assert(test_2d_and_usef_settings());

    // 2. validate_entry_init & validate_no_empty_loops
    constexpr bool test_entry_init_and_empty_loops()
    {
        // Valid direct 12BSD entry
        constexpr auto ok_direct = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                )
            )
        );
        if (!check::entry_init<list_entry<GroupA, ListA>>(ok_direct)) return false;

        // Valid jump-node then 12_t + BSD_t split entry
        constexpr auto ok_split = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(
                        LLI__t{},
                        LLI_12_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 },
                        LLI_BSD_t{ .CBR1 = 4 }
                    )
                )
            )
        );
        if (!check::entry_init<list_entry<GroupA, ListA>>(ok_split)) return false;

        // Invalid: BSD_t alone at entry (missing CTR1/CTR2)
        constexpr auto bad_missing_12 = finalize_group(
            make_group(
                make_list<GroupA, ListA>(make_chain(LLI_BSD_t{ .CBR1 = 4 }))
            )
        );
        if (check::entry_init<list_entry<GroupA, ListA>>(bad_missing_12)) return false;

        // Invalid: LLI_SD_t at entry overwritten by LLI_12BSD_t while BNDT==0 (skipped write!)
        constexpr auto bad_skipped_sd = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(
                        LLI_SD_t{ .CSAR = 0x2000'0000UL, .CDAR = 0x4000'0000UL },
                        LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 }
                    )
                )
            )
        );
        if (check::entry_init<list_entry<GroupA, ListA>>(bad_skipped_sd)) return false;

        // Valid loop where CBR1=4 was set before entering LLI_SD_t loop (GPDMA retains BNDT=4)
        constexpr auto ok_retained_loop = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                ),
                make_list<GroupA, ListB>(
                    make_chain(LLI_SD_t{}, LLI_SD_t{})
                ),
                jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListB>>{}
            )
        );
        if (!check::no_empty_loops<list_entry<GroupA, ListA>>(ok_retained_loop)) return false;
        if (!check::no_empty_loops(ok_retained_loop)) return false;

        // Invalid: pure LLI__t spin loop (BNDT == 0 forever)
        constexpr auto bad_spin_loop = finalize_group(
            make_group(
                make_list<GroupA, ListA>(make_chain(LLI__t{}, LLI__t{})),
                jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListA>>{}
            )
        );
        if (check::no_empty_loops<list_entry<GroupA, ListA>>(bad_spin_loop)) return false;
        if (check::no_empty_loops(bad_spin_loop)) return false;

        // Invalid: loop that explicitly sets CBR1 == 0
        constexpr auto bad_zero_cbr1_loop = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                ),
                make_list<GroupA, ListB>(
                    make_chain(LLI_B_t{ .CBR1 = 0 }, LLI_SD_t{})
                ),
                jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListB>>{}
            )
        );
        if (check::no_empty_loops<list_entry<GroupA, ListA>>(bad_zero_cbr1_loop)) return false;
        if (check::no_empty_loops(bad_zero_cbr1_loop)) return false;

        // Invalid in multi-entry ROOT: Entry A sets CBR1=4, Entry B has no CBR1, both merge into LLI_SD_t loop
        constexpr auto bad_multi_entry_merge = finalize_group(
            make_group(
                end_list(make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                )),
                end_list(make_list<GroupB, ListB>(
                    make_chain(LLI_12SD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 })
                )),
                make_list<GroupA, ListC>(
                    make_chain(LLI_SD_t{})
                ),
                jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListC>>{},
                jump<list_tail<GroupB, ListB>, list_entry<GroupA, ListC>>{},
                jump<list_tail<GroupA, ListC>, list_entry<GroupA, ListC>>{}
            )
        );
        if (check::no_empty_loops(bad_multi_entry_merge)) return false;

        return true;
    }
    static_assert(test_entry_init_and_empty_loops());

    // 3. Null-next Selector return hazard & validate_selector_preserved & reachability / acyclicity
    constexpr bool test_null_next_and_selector_preserved_and_reachability()
    {
        // Root with Entry -> Selector(LLI_BSD_t) -> Executor(LLI_12BSD_t) -> Restore -> Selector, plus Spare
        auto root_with_restore = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                ),
                make_list<GroupA, ListB>(
                    make_chain(LLI_BSD_t{}, LLI_12BSD_t{})
                ),
                make_list<GroupA, ListC>(
                    make_chain(LLI_12_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 })
                ),
                jump<list_tail<GroupA, ListC>, list_entry<GroupA, ListB>>{}
            )
        );
        using root_t = decltype(root_with_restore);
        using EntryPos = list_entry<GroupA, ListA>;
        using SelPos   = list_entry<GroupA, ListB>;
        using ExePos   = list_tail<GroupA, ListB>;

        // Executor clobbers CTR1/CTR2 to SPI TX mode, but ListC restores sel_ctr1/sel_ctr2 before Selector!
        descriptor_step<DESC_12BSD_t> ring_steps[2] = {
            descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                &ring_steps[1],
                root_with_restore,
                DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 }
            ),
            descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                &ring_steps[0],
                root_with_restore,
                DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 }
            )
        };
        descriptor_dispatch_layout<SelPos, ExePos, root_t>::connect_selector(
            root_with_restore,
            ring_steps
        );

        if (!check::links<SelPos, ExePos>(root_with_restore, ring_steps)) return false;
        if (!check::selector_preserved<SelPos, ExePos>(root_with_restore, ring_steps)) return false;
        if (!check::selector_preserved<EntryPos, SelPos, ExePos>(root_with_restore, ring_steps)) return false;
        if (!check::nodes_reachable<EntryPos>(root_with_restore)) return false;
        if (!check::steps_reachable<SelPos, ExePos>(root_with_restore, ring_steps)) return false;
        if (!check::all_reachable<EntryPos, SelPos, ExePos>(root_with_restore, ring_steps)) return false;
        if (check::acyclic<EntryPos>(root_with_restore)) return false; // has loop
        if (check::acyclic<EntryPos, SelPos, ExePos>(root_with_restore, ring_steps)) return false; // infinite dispatch loop
        if (!check::no_empty_loops<EntryPos, SelPos, ExePos>(root_with_restore, ring_steps)) return false;

        // If ListC breaks CTR1 restoration -> validate_selector_preserved must return false!
        {
            auto bad_restore = root_with_restore;
            chain_node_at<0>(group_chain_at<2>(bad_restore)).current.CTR1 = tx_ctr1;
            if (check::selector_preserved<SelPos, ExePos>(bad_restore, ring_steps)) return false;
        }
        // If Entry fails to set selector-compatible CTR1 before first LLI_BSD_t Selector -> from_entry false!
        {
            auto bad_entry = root_with_restore;
            chain_node_at<0>(group_chain_at<0>(bad_entry)).current.CTR1 = tx_ctr1;
            if (!check::selector_preserved<SelPos, ExePos>(bad_entry, ring_steps)) return false; // loop still restores
            if (check::selector_preserved<EntryPos, SelPos, ExePos>(bad_entry, ring_steps)) return false; // 1st entry broken!
        }

        // Null-next step on looping DESC_* root must be REJECTED by validate_dispatch!
        {
            auto r2 = root_with_restore;
            descriptor_step<DESC_12BSD_t> bad_null_steps[1] = {
                descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                    nullptr, // ERROR: ListC jumps back to SelPos!
                    r2,
                    DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 }
                )
            };
            descriptor_dispatch_layout<SelPos, ExePos, root_t>::connect_selector(r2, bad_null_steps);
            if (check::links<SelPos, ExePos>(r2, bad_null_steps)) return false;
        }

        // Unused step in steps[3] (ring only visits 0 <-> 1, leaving 2 orphaned)
        {
            auto r2 = root_with_restore;
            descriptor_step<DESC_12BSD_t> orphan_steps[3] = {
                descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                    &orphan_steps[1], r2, DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 }),
                descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                    &orphan_steps[0], r2, DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 }),
                descriptor_dispatch_layout<SelPos, ExePos, root_t>::make_step(
                    &orphan_steps[0], r2, DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10 })
            };
            descriptor_dispatch_layout<SelPos, ExePos, root_t>::connect_selector(r2, orphan_steps);
            if (!check::links<SelPos, ExePos>(r2, orphan_steps)) return false; // safe, just unused
            if (check::steps_reachable<SelPos, ExePos>(r2, orphan_steps)) return false;
            if (check::all_reachable<EntryPos, SelPos, ExePos>(r2, orphan_steps)) return false;
        }

        // Dynamic LLI_B_t(.CBR1=0) branching: ListB returns to DynSel to fetch step[1] -> ListC (terminates)
        auto dyn_root = finalize_group(
            make_group(
                end_list(make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 16 }, LLI_B_t{})
                )),
                end_list(make_list<GroupA, ListB>(make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 }))),
                end_list(make_list<GroupB, ListC>(make_chain(LLI__t{}))), // non-looping finish chain
                jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListA>>{}
            )
        );
        using dyn_t = decltype(dyn_root);
        using DynSel = list_entry<GroupA, ListA>;
        using DynExe = list_tail<GroupA, ListA>;

        if (!check::acyclic<DynSel>(dyn_root)) return false;
        if (check::nodes_reachable<DynSel>(dyn_root)) return false; // static CLLR alone doesn't reach ListB/ListC

        // With dynamic steps jumping to ListB (-> DynSel) and ListC (CLLR==0) -> all nodes & steps reachable, and finite acyclic!
        descriptor_step<LLI_B_t> dyn_steps[2] = {
            descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::make_step(
                &dyn_steps[1],
                dyn_root,
                LLI_B_t{ .CBR1 = 0, .CLLR = start_cllr<list_entry<GroupA, ListB>>(dyn_root) }
            ),
            descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::make_step(
                nullptr, // valid: ListC ends at CLLR == 0 without returning to DynSel!
                dyn_root,
                LLI_B_t{ .CBR1 = 0, .CLLR = start_cllr<list_entry<GroupB, ListC>>(dyn_root) }
            )
        };
        descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::connect_selector(dyn_root, dyn_steps);
        if (!check::links<DynSel, DynExe>(dyn_root, dyn_steps)) return false;
        if (!check::steps_reachable<DynSel, DynExe>(dyn_root, dyn_steps)) return false;
        if (!check::all_reachable<DynSel, DynSel, DynExe>(dyn_root, dyn_steps)) return false;
        if (!check::acyclic<DynSel, DynSel, DynExe>(dyn_root, dyn_steps)) return false;
        if (!check::no_empty_loops<DynSel, DynSel, DynExe>(dyn_root, dyn_steps)) return false;
        // Starting at DynExe before DynSel ever ran cannot reach ListB/ListC -> false
        if (check::all_reachable<DynExe, DynSel, DynExe>(dyn_root, dyn_steps)) return false;

        // If ListB stops at CLLR == 0 instead of returning to DynSel -> step[1] & ListC are unreachable!
        {
            auto r2 = dyn_root;
            chain_node_at<0>(group_chain_at<1>(r2)).current.CLLR = 0;
            if (check::steps_reachable<DynSel, DynExe>(r2, dyn_steps)) return false;
            if (check::all_reachable<DynSel, DynSel, DynExe>(r2, dyn_steps)) return false;
        }

        // If ListC is NOT jumped to by any step -> all_dispatch_reachable must return false!
        {
            auto r2 = dyn_root;
            descriptor_step<LLI_B_t> partial_steps[1] = {
                descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::make_step(
                    &partial_steps[0],
                    r2,
                    LLI_B_t{ .CBR1 = 0, .CLLR = start_cllr<list_entry<GroupA, ListB>>(dyn_root) }
                )
            };
            descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::connect_selector(r2, partial_steps);
            if (!check::links<DynSel, DynExe>(r2, partial_steps)) return false;
            if (check::all_reachable<DynSel, DynSel, DynExe>(r2, partial_steps)) return false; // ListC unused!
        }

        // If dyn_steps[0] has next == nullptr AND jumps back to DynSel -> rejected!
        {
            auto r2 = dyn_root;
            descriptor_step<LLI_B_t> bad_dyn[1] = {
                descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::make_step(
                    nullptr,
                    r2,
                    LLI_B_t{ .CBR1 = 0, .CLLR = start_cllr<DynSel>(dyn_root) }
                )
            };
            descriptor_dispatch_layout<DynSel, DynExe, dyn_t>::connect_selector(r2, bad_dyn);
            if (check::links<DynSel, DynExe>(r2, bad_dyn)) return false;
        }

        // Dynamic empty loop detection: LLI_B_t(.CBR1=0) jumps into an LLI_SD_t self-loop
        {
            auto spin_root = finalize_group(
                make_group(
                    end_list(make_list<GroupA, ListA>(
                        make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 16 }, LLI_B_t{})
                    )),
                    make_list<GroupA, ListB>(make_chain(LLI_SD_t{})),
                    jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListB>>{}
                )
            );
            using spin_t = decltype(spin_root);
            descriptor_step<LLI_B_t> spin_steps[1] = {
                descriptor_dispatch_layout<DynSel, DynExe, spin_t>::make_step(
                    nullptr,
                    spin_root,
                    LLI_B_t{ .CBR1 = 0, .CLLR = start_cllr<list_entry<GroupA, ListB>>(spin_root) }
                )
            };
            descriptor_dispatch_layout<DynSel, DynExe, spin_t>::connect_selector(spin_root, spin_steps);
            if (check::no_empty_loops<DynSel, DynSel, DynExe>(spin_root, spin_steps)) return false;
        }

        return true;
    }
    static_assert(test_null_next_and_selector_preserved_and_reachability());

    // 4. Standalone check::links() negative tests (corrupted CLLR targets)
    constexpr bool test_validate_root_negatives()
    {
        constexpr auto base = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 }, LLI_SD_t{})
                )
            )
        );
        if (!check::links(base)) return false;

        // Misaligned CLLR (bits [1:0] != 0)
        {
            auto bad1 = base;
            chain_node_at<0>(group_chain_at<0>(bad1)).current.CLLR |= 0x1U;
            if (check::links(bad1)) return false;

            auto bad2 = base;
            chain_node_at<0>(group_chain_at<0>(bad2)).current.CLLR |= 0x2U;
            if (check::links(bad2)) return false;
        }
        // Out-of-bounds offset (>= sizeof(base))
        {
            auto bad = base;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CLLR =
                static_cast<uint32_t>(sizeof(base)) | GPDMA_Flag::ULL;
            if (check::links(bad)) return false;
        }
        // Mid-node offset (offset 4 is inside 24-byte LLI_12BSD_t node 0)
        {
            auto bad = base;
            chain_node_at<1>(group_chain_at<0>(bad)).current.CLLR =
                4U | GPDMA_Flag::ULL;
            if (check::links(bad)) return false;
        }
        // Mismatched update flags for target node 0 (LLI_12BSD_t)
        {
            auto bad = base;
            chain_node_at<1>(group_chain_at<0>(bad)).current.CLLR = GPDMA_Flag::ULL;
            if (check::links(bad)) return false;
        }
        // Reserved bit in CLLR set (bit 20)
        {
            auto bad = base;
            chain_node_at<0>(group_chain_at<0>(bad)).current.CLLR |= (1UL << 20);
            if (check::links(bad)) return false;
        }

        return true;
    }
    static_assert(test_validate_root_negatives());
#elif defined(CONFLICTING_JUMP_WIRING)
    [[maybe_unused]] constexpr auto invalid = make_group(
        make_list<GroupA, ListA>(make_chain(LLI__t{}, LLI__t{})),
        make_list<GroupA, ListB>(node()),
        make_list<GroupB, ListC>(node()),
        jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListB>>{},
        jump<node_at<GroupA, ListA, 1>, list_entry<GroupB, ListC>>{}
    );
#elif defined(CONFLICTING_JUMP_END_WIRING)
    [[maybe_unused]] constexpr auto invalid = make_group(
        make_list<GroupA, ListA>(node()),
        make_list<GroupA, ListB>(node()),
        jump<list_entry<GroupA, ListA>, list_entry<GroupA, ListB>>{},
        end_node<list_entry<GroupA, ListA>>{}
    );
#elif defined(UNFINALIZED_LOAD_LLI_REJECTED)
    struct MockChannel
    {
        uint32_t CLBAR;
        uint32_t CLLR;
    };
    inline void test_unfinalized_load(MockChannel& ch)
    {
        constexpr auto group = make_group(make_list<GroupA, ListA>(node()));
        load<list_entry<GroupA, ListA>>(ch, group);
    }
#elif defined(INVALID_LOAD_LLI_POSITION_REJECTED)
    struct MockChannel
    {
        uint32_t CLBAR;
        uint32_t CLLR;
    };
    inline void test_invalid_load_pos(MockChannel& ch)
    {
        constexpr auto root = finalize_group(
            make_group(make_list<GroupA, ListA>(node()))
        );
        load<list_entry<GroupA, ListB>>(ch, root);
    }
#elif defined(INVALID_ENTRY_INIT_INDEX_REJECTED)
    constexpr auto root = finalize_group(
        make_group(make_list<GroupA, ListA>(node()))
    );
    static_assert(check::entry_init<node_at<GroupA, ListA, 99>>(root));
#elif defined(DIAGNOSTIC_EDGE_CASES)
    struct MockChannel
    {
        uint32_t CLBAR;
        uint32_t CLLR;
    };

    struct alignas(8) OverAlignedDesc
    {
        uint32_t CSAR;
        uint32_t CDAR;
    };

    struct alignas(8) OverAlignedLli
    {
        uint32_t CSAR;
        uint32_t CLLR;
    };

    static_assert(!valid_desc_layout<OverAlignedDesc>());
    static_assert(!valid_lli_layout<OverAlignedLli>());

    // Empty / non-list group traits must not satisfy MutableGroup / FinalizedGroup
    static_assert(!FinalizedGroup<finalized_group<>>);
    static_assert(!FinalizedGroup<finalized_group<int>>);
    static_assert(!MutableGroup<group<wiring_rules<>>>);
    static_assert(!MutableGroup<group<wiring_rules<>, int>>);

    // Anonymous list must not match named position lookup
    constexpr auto tagless_root = finalize_group(
        make_group(make_list(node()))
    );
    static_assert(!ValidNodePosition<
        list_entry<default_group_tag, anonymous_list_tag<decltype(node())>>,
        decltype(tagless_root)
    >);

    // make_list with const chain variable / explicit const Chain type
    constexpr auto const_chain = make_chain(LLI_12BSD_t{}, LLI_12BSD_t{});
    constexpr auto const_list_group = make_group(
        make_list<GroupA, ListA>(const_chain),
        make_list<GroupA, ListB, const decltype(const_chain)>(const_chain)
    );
    constexpr auto const_inst_group = instantiate<InstanceA>(
        make_group(
            make_list<GroupA, ListA>(const_chain),
            make_list<GroupA, ListB>(const_chain),
            jump<const list_tail<GroupA, ListA>, const list_entry<GroupA, ListB>>{},
            end_node<const list_tail<GroupA, ListB>>{}
        )
    );
    static_assert(check::links(const_list_group));
    static_assert(check::links(const_inst_group));

    // const-qualified NodePosition types must resolve to the true List/Node offset
    constexpr uint32_t edge_ctr1 = 0x000A'400AUL;
    constexpr uint32_t edge_ctr2 = 0x0000'0200UL;
    constexpr auto edge_root = finalize_group(
        make_group(
            make_list<GroupA, ListA>(
                make_chain(
                    LLI_12BSD_t{ .CTR1 = edge_ctr1, .CTR2 = edge_ctr2, .CBR1 = 4 },
                    LLI_12BSD_t{ .CTR1 = edge_ctr1, .CTR2 = edge_ctr2, .CBR1 = 4 }
                )
            ),
            make_list<GroupA, ListB>(
                make_chain(
                    LLI_12BSD_t{ .CTR1 = edge_ctr1, .CTR2 = edge_ctr2, .CBR1 = 4 },
                    LLI_12BSD_t{ .CTR1 = edge_ctr1, .CTR2 = edge_ctr2, .CBR1 = 4 }
                )
            )
        )
    );
    using edge_root_t = decltype(edge_root); // const finalized_group<...>

    static_assert(ValidNodePosition<const list_entry<GroupA, ListB>, edge_root_t>);
    static_assert(ValidNodePosition<const node_at<GroupA, ListB, 1>, edge_root_t>);
    static_assert(ValidNodePosition<const list_tail<GroupA, ListB>, edge_root_t>);
    static_assert(
        start_cllr<const list_entry<GroupA, ListB>>(edge_root) ==
        start_cllr<list_entry<GroupA, ListB>>(edge_root)
    );
    static_assert(
        start_cllr<const list_entry<GroupA, ListB>>(edge_root) !=
        start_cllr<list_entry<GroupA, ListA>>(edge_root)
    );
    static_assert(
        start_cllr<const node_at<GroupA, ListB, 1>>(edge_root) ==
        start_cllr<node_at<GroupA, ListB, 1>>(edge_root)
    );
    static_assert(
        start_cllr<const list_tail<GroupA, ListB>>(edge_root) ==
        start_cllr<list_tail<GroupA, ListB>>(edge_root)
    );

    static_assert(check::entry_init<const list_entry<GroupA, ListA>>(edge_root));
    static_assert(check::nodes_reachable<const list_entry<GroupA, ListA>>(edge_root));
    static_assert(check::acyclic<const list_entry<GroupA, ListA>>(edge_root));
    static_assert(check::no_empty_loops<const list_entry<GroupA, ListA>>(edge_root));

    using const_pos_layout_t = descriptor_dispatch_layout<
        const list_entry<GroupA, ListB>,
        const list_tail<GroupA, ListB>,
        edge_root_t
    >;
    static_assert(
        const_pos_layout_t::selector_to_executor_cllr ==
        start_cllr<list_tail<GroupA, ListB>>(edge_root)
    );

    // ValidDescriptorDispatchLayout must cleanly evaluate to false (no hard error) for invalid types
    static_assert(!ValidDescriptorDispatchLayout<list_entry<GroupA, ListA>, list_tail<GroupA, ListA>, int>);
    static_assert(!ValidDescriptorDispatchLayout<list_entry<GroupA, ListA>, list_tail<GroupA, ListA>, LLI_Static_t>);
    static_assert(!ValidDescriptorDispatchLayout<list_entry<GroupA, ListA>, list_tail<GroupA, ListA>, const DESC_12BSD_t>);
    static_assert(!ValidDescriptorDispatchLayout<list_entry<GroupA, ListA>, list_tail<GroupA, ListA>, OverAlignedDesc>);

    [[maybe_unused]] inline void test_const_pos_load_lli(MockChannel& ch)
    {
        load<const list_entry<GroupA, ListB>>(ch, edge_root);
    }
#elif defined(INVALID_MAKE_LIST_CHAIN_REJECTED)
    [[maybe_unused]] constexpr auto invalid = finalize_group(
        make_group(
            make_list<GroupA, ListA>(LLI_12BSD_t{})
        )
    );
#elif defined(INVALID_START_CLLR_POSITION_TYPE_REJECTED)
    constexpr auto root = finalize_group(
        make_group(make_list<GroupA, ListA>(node()))
    );
    [[maybe_unused]] constexpr auto invalid = start_cllr<GroupA>(root);
#elif defined(DESCRIPTOR_INVALID_EXECUTOR_IMAGE_REJECTED)
    constexpr auto root = finalize_group(
        make_group(
            make_list<GroupA, ListA>(make_chain(LLI_12BSD_t{}, LLI_12BSD_t{}))
        )
    );
    using invalid_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        decltype(root)
    >;
    [[maybe_unused]] constexpr auto step = invalid_layout_t::make_step(
        nullptr,
        const_cast<std::remove_cv_t<decltype(root)>&>(root),
        LLI_Static_t{}
    );
#elif defined(DESCRIPTOR_MISSING_4TH_ROOT_ARG_REJECTED)
    using invalid_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        DESC_12BSD_t
    >;
    [[maybe_unused]] constexpr auto cllr = invalid_layout_t::selector_to_executor_cllr;
#elif defined(BETA4_VARIABLE_DISPATCH_AND_HELPERS)
    constexpr uint32_t sel_ctr1 = 0x000A'400AUL;
    constexpr uint32_t sel_ctr2 = 0x0000'0200UL;
    constexpr uint32_t tx_ctr1  = 0x0000'4008UL;
    constexpr uint32_t tx_ctr2  = 0x0000'0407UL;

    uint8_t b4_buf0[16]{};
    uint8_t b4_buf1[16]{};
    uint32_t b4_dst_reg = 0;

    constexpr bool test_beta4_features()
    {
        auto& buf0 = b4_buf0;
        auto& buf1 = b4_buf1;
        auto& dst_reg = b4_dst_reg;

        // 1. make_dispatch_pair + validate_group + Mode A prefix optimization (DESC_12B_t on LLI_12BSD_t)
        auto prefix_root = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_dispatch_pair(
                        LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 },
                        LLI_12BSD_t{
                            .CTR1 = tx_ctr1,
                            .CTR2 = tx_ctr2,
                            .CBR1 = 8,
                            .CSAR_pointer = buf0,
                            .CDAR_pointer = &dst_reg
                        }
                    )
                ),
                jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListA>>{}
            )
        );
        using prefix_root_t = decltype(prefix_root);
        using prefix_layout_t = descriptor_dispatch_layout<
            list_entry<GroupA, ListA>,
            list_tail<GroupA, ListA>,
            prefix_root_t
        >;

        std::array<prefix_layout_t::step_for<DESC_12B_t>, 2> prefix_steps{};
        prefix_steps =
            prefix_layout_t::make_step_ring<DESC_12B_t>(
                prefix_steps,
                prefix_root,
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 12 },
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 16 }
            );
        prefix_layout_t::connect_selector(prefix_root, prefix_steps, start_at<0>{});
        if (!check::dispatcher<list_entry<GroupA, ListA>, prefix_layout_t>(prefix_root, prefix_steps))
        {
            return false;
        }
        if (chain_node_at<0>(group_chain_at<0>(prefix_root)).current.CBR1 != 24U)
        {
            return false;
        }
        if (chain_node_at<0>(group_chain_at<0>(prefix_root)).current.CLLR !=
            start_cllr<list_tail<GroupA, ListA>>(prefix_root))
        {
            return false;
        }

        // 2. Mode B: plan_step_ring -> bind (heterogeneous packed chain)
        auto var_root = finalize_group(
            make_group(
                end_list(make_list<GroupA, ListA>(
                    make_dispatch_pair<LLI_12BSD_t>(
                        LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 }
                    )
                )),
                end_list(make_list<GroupB, ListB>(
                    make_chain(LLI__t{})
                )),
                jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListA>>{}
            )
        );
        using var_root_t = decltype(var_root);
        using SelPos = list_entry<GroupA, ListA>;
        using ExePos = list_tail<GroupA, ListA>;
        using var_layout_t = descriptor_dispatch_layout<SelPos, ExePos, var_root_t>;

        constexpr uint32_t sel_cllr = start_cllr<SelPos>(var_root);
        constexpr uint32_t finish_cllr = start_cllr<list_entry<GroupB, ListB>>(var_root);

        constexpr auto ring_plan = var_layout_t::plan_step_ring(
            LLI_12BSD_t{
                .CTR1 = tx_ctr1,
                .CTR2 = tx_ctr2,
                .CBR1 = 10,
                .CSAR_pointer = buf0,
                .CDAR_pointer = &dst_reg,
                .CLLR = sel_cllr
            },
            DESC_12B_t{
                .CTR1 = tx_ctr1,
                .CTR2 = tx_ctr2,
                .CBR1 = 12
            },
            LLI_B_t{
                .CBR1 = 0,
                .CLLR = sel_cllr
            }
        );
        typename decltype(ring_plan)::type ring_chain{};
        ring_chain = ring_plan.bind(ring_chain, var_root);
        static_assert(sizeof(ring_chain) == 40U + 28U + 24U);
        if (ring_chain.step<0>().next_selector_cbr1 != 28U) return false;
        if (ring_chain.step<1>().next_selector_cbr1 != 24U) return false;
        if (ring_chain.step<2>().next_selector_cbr1 != 40U) return false;
        if (ring_chain.step<0>().next_selector_cllr !=
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))))
        {
            return false;
        }
        if (ring_chain.step<1>().next_selector_cllr !=
            start_cllr<LLI_B_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))))
        {
            return false;
        }
        if (ring_chain.step<2>().next_selector_cllr !=
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))))
        {
            return false;
        }

        var_layout_t::connect_selector(var_root, ring_chain, start_at<0>{});
        if (!check::links<var_layout_t>(var_root, ring_chain)) return false;
        if (!check::steps_reachable<var_layout_t>(var_root, ring_chain)) return false;
        if (!check::no_empty_loops<SelPos, var_layout_t>(var_root, ring_chain)) return false;
        if (!check::settings(ring_chain)) return false;
        if (check::uses_2d(ring_chain)) return false;

        // Runtime index connect_selector & set_next / set_end
        if (var_layout_t::connect_selector(var_root, ring_chain, 3U)) return false; // out of range
        if (!var_layout_t::connect_selector(var_root, ring_chain, 2U)) return false;
        if (chain_node_at<0>(group_chain_at<0>(var_root)).current.CBR1 != 24U) return false;

        // 3. One-shot plan_steps ending at GroupB/ListB (acyclic)
        constexpr auto oneshot_plan = var_layout_t::plan_steps(
            LLI_12BSD_t{
                .CTR1 = tx_ctr1,
                .CTR2 = tx_ctr2,
                .CBR1 = 10,
                .CSAR_pointer = buf1,
                .CDAR_pointer = &dst_reg,
                .CLLR = sel_cllr
            },
            LLI_B_t{
                .CBR1 = 0,
                .CLLR = finish_cllr
            }
        );
        typename decltype(oneshot_plan)::type oneshot_chain{};
        oneshot_chain = oneshot_plan.bind(oneshot_chain, var_root);
        var_layout_t::connect_selector(var_root, oneshot_chain, start_at<0>{});
        if (oneshot_chain.step<1>().next_selector_csar_pointer != nullptr) return false;
        if (oneshot_chain.step<1>().next_selector_cbr1 != 0U) return false;
        if (oneshot_chain.step<1>().next_selector_cllr != 0U) return false;
        if (!check::dispatcher<SelPos, var_layout_t>(var_root, oneshot_chain)) return false;
        if (!check::acyclic<SelPos, var_layout_t>(var_root, oneshot_chain)) return false;

        // Dynamic set_next / set_end on oneshot_chain (compile-time and runtime)
        var_layout_t::set_next<0, 0>(oneshot_chain, var_root);
        if (oneshot_chain.step<0>().next_selector_cbr1 != 40U) return false;
        if (step_at<0>(oneshot_chain).next_selector_cbr1 != 40U) return false;
        var_layout_t::set_end<1>(oneshot_chain);
        if (oneshot_chain.step<1>().next_selector_cbr1 != 0U) return false;
        if (var_layout_t::set_next(oneshot_chain, 2U, 0U, var_root)) return false;
        if (var_layout_t::set_next(oneshot_chain, 0U, 2U, var_root)) return false;
        if (!var_layout_t::set_next(oneshot_chain, 1U, 0U, var_root)) return false;
        if (step_at<1>(oneshot_chain).next_selector_cbr1 != 40U) return false;
        if (var_layout_t::set_end(oneshot_chain, 2U)) return false;
        if (!var_layout_t::set_end(oneshot_chain, 1U)) return false;
        if (step_at<1>(oneshot_chain).next_selector_cbr1 != 0U) return false;

        // Mode A parity helpers: deduced make_step_ring/make_steps, step_at, set_next/set_end
        {
            std::array<prefix_layout_t::step_for<DESC_12B_t>, 2> deduced_ring{};
            deduced_ring = prefix_layout_t::make_step_ring(
                deduced_ring,
                prefix_root,
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4 },
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 8 }
            );
            if (step_at<0>(deduced_ring).next_selector_csar_pointer != &deduced_ring[1]) return false;
            if (step_at<1>(deduced_ring).next_selector_csar_pointer != &deduced_ring[0]) return false;

            std::array<prefix_layout_t::step_for<DESC_12B_t>, 2> deduced_steps{};
            deduced_steps = prefix_layout_t::make_steps(
                deduced_steps,
                prefix_root,
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4 },
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 8 }
            );
            if (step_at<1>(deduced_steps).next_selector_csar_pointer != nullptr) return false;

            prefix_layout_t::set_next<1, 0>(deduced_steps, prefix_root);
            if (step_at<1>(deduced_steps).next_selector_csar_pointer != &deduced_steps[0]) return false;
            prefix_layout_t::set_end<1>(deduced_steps);
            if (step_at<1>(deduced_steps).next_selector_csar_pointer != nullptr) return false;
            if (prefix_layout_t::set_next(deduced_steps, 2U, 0U, prefix_root)) return false;
            if (!prefix_layout_t::set_next(deduced_steps, 1U, 0U, prefix_root)) return false;
            if (prefix_layout_t::set_end(deduced_steps, 2U)) return false;
            if (!prefix_layout_t::set_end(deduced_steps, 1U)) return false;

            descriptor_step<DESC_12B_t> c_arr[2]{ deduced_steps[0], deduced_steps[1] };
            if (step_at<0>(c_arr).executor.CBR1 != 4U) return false;
            prefix_layout_t::set_next<1, 0>(c_arr, prefix_root);
            if (c_arr[1].next_selector_csar_pointer != &c_arr[0]) return false;
            prefix_layout_t::set_end<1>(c_arr);
            if (c_arr[1].next_selector_csar_pointer != nullptr) return false;
            if (prefix_layout_t::set_next(c_arr, 2U, 0U, prefix_root)) return false;
            if (!prefix_layout_t::set_next(c_arr, 1U, 0U, prefix_root)) return false;
            if (prefix_layout_t::set_end(c_arr, 2U)) return false;
            if (!prefix_layout_t::set_end(c_arr, 1U)) return false;

            prefix_layout_t::fixed_step_chain_for<DESC_12B_t, 2> fixed_chain{};
            fixed_chain = prefix_layout_t::make_step_ring(
                fixed_chain,
                prefix_root,
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 12 },
                DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 16 }
            );
            prefix_layout_t::connect_selector(prefix_root, fixed_chain, start_at<0>{});
            if (!check::dispatcher<list_entry<GroupA, ListA>, prefix_layout_t>(prefix_root, fixed_chain))
            {
                return false;
            }
            if (!check::steps_reachable<prefix_layout_t>(prefix_root, fixed_chain)) return false;
            if (!check::settings(fixed_chain)) return false;
            if (check::uses_2d(fixed_chain)) return false;
            if (step_at<0>(fixed_chain).next_selector_csar_pointer != &fixed_chain[1]) return false;
            prefix_layout_t::set_end<1>(fixed_chain);
            if (fixed_chain.step<1>().next_selector_csar_pointer != nullptr) return false;
            if (prefix_layout_t::set_next(fixed_chain, 2U, 0U, prefix_root)) return false;
            if (!prefix_layout_t::set_next(fixed_chain, 1U, 0U, prefix_root)) return false;
            if (prefix_layout_t::set_end(fixed_chain, 2U)) return false;
            if (!prefix_layout_t::set_end(fixed_chain, 1U)) return false;
        }

        // Negative: one-shot step with next == nullptr returning to Selector must fail validate_dispatch
        {
            auto bad_chain = oneshot_chain;
            bad_chain.step<1>().executor.CLLR = sel_cllr;
            if (check::links<var_layout_t>(var_root, bad_chain)) return false;
        }

        // Negative: pre-Selector entry node with BNDT > 0 missing CSAR/CDAR must fail validate_dispatcher
        {
            auto incomplete_root = finalize_group(
                make_group(
                    make_list<GroupA, ListA>(
                        make_chain(LLI_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4U })
                    ),
                    end_list(make_list<GroupA, ListB>(
                        make_dispatch_pair<LLI_12BSD_t>(
                            LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 }
                        )
                    )),
                    jump<list_tail<GroupA, ListB>, list_entry<GroupA, ListB>>{}
                )
            );
            using inc_root_t = decltype(incomplete_root);
            using inc_layout_t = descriptor_dispatch_layout<
                list_entry<GroupA, ListB>,
                list_tail<GroupA, ListB>,
                inc_root_t
            >;
            constexpr auto inc_plan = inc_layout_t::plan_steps(
                LLI_12BSD_t{
                    .CTR1 = tx_ctr1,
                    .CTR2 = tx_ctr2,
                    .CBR1 = 4U,
                    .CSAR_pointer = buf0,
                    .CDAR_pointer = &dst_reg,
                    .CLLR = start_cllr<list_entry<GroupA, ListB>>(incomplete_root)
                }
            );
            typename decltype(inc_plan)::type inc_chain{};
            inc_chain = inc_plan.bind(inc_chain, incomplete_root);
            inc_layout_t::connect_selector(incomplete_root, inc_chain, start_at<0>{});
            if (check::dispatcher<list_entry<GroupA, ListA>, inc_layout_t>(incomplete_root, inc_chain))
            {
                return false;
            }
        }

        // 4. validate_group on regular non-dispatch chain
        constexpr auto simple_chain = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_chain(LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2, .CBR1 = 4 })
                )
            )
        );
        if (!check::group<list_entry<GroupA, ListA>>(simple_chain)) return false;

        return true;
    }
    static_assert(test_beta4_features());

    // Static-storage namespace-scope Mode B self-binding test (C++20 [basic.life] compliance)
    constexpr auto ns_mode_b_root_img = finalize_group(
        make_group(
            end_list(make_list<GroupA, ListA>(
                make_dispatch_pair<LLI_12BSD_t>(
                    LLI_12BSD_t{ .CTR1 = 0x000A'400AU, .CTR2 = 0x0000'0200U }
                )
            )),
            jump<list_tail<GroupA, ListA>, list_entry<GroupA, ListA>>{}
        )
    );
    using ns_mode_b_root_t = std::remove_cv_t<decltype(ns_mode_b_root_img)>;
    using ns_mode_b_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        ns_mode_b_root_t
    >;
    constexpr uint32_t ns_mode_b_src = 0x12345678U;
    uint32_t ns_mode_b_dst = 0U;
    extern ns_mode_b_root_t ns_mode_b_exec_root;
    constexpr auto ns_mode_b_plan = ns_mode_b_layout_t::plan_step_ring(
        LLI_12BSD_t{
            .CTR1 = 0x0002'4002U,
            .CTR2 = 0x0000'0200U,
            .CBR1 = 4U,
            .CSAR_pointer = &ns_mode_b_src,
            .CDAR_pointer = &ns_mode_b_dst,
            .CLLR = start_cllr<list_entry<GroupA, ListA>>(ns_mode_b_root_img)
        },
        DESC_12B_t{
            .CTR1 = 0x0002'4002U,
            .CTR2 = 0x0000'0200U,
            .CBR1 = 8U
        }
    );
    extern const decltype(ns_mode_b_plan)::type ns_mode_b_chain;
    constexpr decltype(ns_mode_b_plan)::type ns_mode_b_chain =
        ns_mode_b_plan.bind(ns_mode_b_chain, ns_mode_b_exec_root);
    constexpr auto make_ns_mode_b_image()
    {
        auto r = ns_mode_b_root_img;
        ns_mode_b_layout_t::initialize_selector(r, ns_mode_b_exec_root, ns_mode_b_chain, start_at<0>{});
        return r;
    }
    constinit ns_mode_b_root_t ns_mode_b_exec_root = make_ns_mode_b_image();
    static_assert(check::dispatcher<list_entry<GroupA, ListA>, ns_mode_b_layout_t>(
        make_ns_mode_b_image(),
        ns_mode_b_exec_root,
        ns_mode_b_chain
    ));

    // Static-storage namespace-scope Mode A fixed_descriptor_step_chain self-binding test (C++20 [basic.life])
    extern ns_mode_b_root_t ns_mode_a_exec_root;
    constexpr auto ns_mode_a_plan = ns_mode_b_layout_t::plan_fixed_step_ring(
        DESC_12BSD_t{
            .CTR1 = 0x0002'4002U,
            .CTR2 = 0x0000'0200U,
            .CBR1 = 4U,
            .CSAR_pointer = &ns_mode_b_src,
            .CDAR_pointer = &ns_mode_b_dst
        },
        DESC_12BSD_t{
            .CTR1 = 0x0002'4002U,
            .CTR2 = 0x0000'0200U,
            .CBR1 = 8U,
            .CSAR_pointer = &ns_mode_b_src,
            .CDAR_pointer = &ns_mode_b_dst
        }
    );
    extern const decltype(ns_mode_a_plan)::type ns_mode_a_chain;
    constexpr decltype(ns_mode_a_plan)::type ns_mode_a_chain =
        ns_mode_a_plan.bind(ns_mode_a_chain, ns_mode_a_exec_root);
    static_assert(sizeof(ns_mode_a_chain) == 64U);
    constexpr auto make_ns_mode_a_image()
    {
        auto r = ns_mode_b_root_img;
        ns_mode_b_layout_t::initialize_selector(r, ns_mode_a_exec_root, ns_mode_a_chain, start_at<0>{});
        return r;
    }
    constinit ns_mode_b_root_t ns_mode_a_exec_root = make_ns_mode_a_image();
    static_assert(check::dispatcher<list_entry<GroupA, ListA>, ns_mode_b_layout_t>(
        make_ns_mode_a_image(),
        ns_mode_a_exec_root,
        ns_mode_a_chain
    ));

    extern const ns_mode_b_layout_t::fixed_step_chain_for<DESC_12BSD_t, 2> ns_mode_a_direct_chain;
    constexpr ns_mode_b_layout_t::fixed_step_chain_for<DESC_12BSD_t, 2> ns_mode_a_direct_chain =
        ns_mode_b_layout_t::make_step_ring(
            ns_mode_a_direct_chain,
            ns_mode_a_exec_root,
            DESC_12BSD_t{
                .CTR1 = 0x0002'4002U,
                .CTR2 = 0x0000'0200U,
                .CBR1 = 4U,
                .CSAR_pointer = &ns_mode_b_src,
                .CDAR_pointer = &ns_mode_b_dst
            },
            DESC_12BSD_t{
                .CTR1 = 0x0002'4002U,
                .CTR2 = 0x0000'0200U,
                .CBR1 = 8U,
                .CSAR_pointer = &ns_mode_b_src,
                .CDAR_pointer = &ns_mode_b_dst
            }
        );
    static_assert(ns_mode_a_direct_chain[0].next_selector_csar_pointer == &ns_mode_a_direct_chain[1]);
    static_assert(ns_mode_a_direct_chain[1].next_selector_csar_pointer == &ns_mode_a_direct_chain[0]);

    constexpr auto ns_mode_a_oneshot_root_img = finalize_group(
        make_group(
            end_list(make_list<GroupA, ListA>(
                make_dispatch_pair<LLI_12BSD_t>(
                    LLI_12BSD_t{ .CTR1 = 0x000A'400AU, .CTR2 = 0x0000'0200U }
                )
            )),
            end_list(make_list<GroupB, ListB>(make_chain(LLI__t{})))
        )
    );
    using ns_mode_a_oneshot_root_t = std::remove_cv_t<decltype(ns_mode_a_oneshot_root_img)>;
    using ns_mode_a_oneshot_layout_t = descriptor_dispatch_layout<
        list_entry<GroupA, ListA>,
        list_tail<GroupA, ListA>,
        ns_mode_a_oneshot_root_t
    >;
    extern ns_mode_a_oneshot_root_t ns_mode_a_oneshot_exec_root;
    constexpr auto ns_mode_a_oneshot_plan = ns_mode_a_oneshot_layout_t::plan_fixed_steps(
        DESC_12BSD_t{
            .CTR1 = 0x0002'4002U,
            .CTR2 = 0x0000'0200U,
            .CBR1 = 4U,
            .CSAR_pointer = &ns_mode_b_src,
            .CDAR_pointer = &ns_mode_b_dst
        }
    );
    extern const decltype(ns_mode_a_oneshot_plan)::type ns_mode_a_oneshot_chain;
    constexpr decltype(ns_mode_a_oneshot_plan)::type ns_mode_a_oneshot_chain =
        ns_mode_a_oneshot_plan.bind(ns_mode_a_oneshot_chain, ns_mode_a_oneshot_exec_root);
    constexpr auto make_ns_mode_a_oneshot_image()
    {
        auto r = ns_mode_a_oneshot_root_img;
        ns_mode_a_oneshot_layout_t::initialize_selector(
            r, ns_mode_a_oneshot_exec_root, ns_mode_a_oneshot_chain, start_at<0>{}
        );
        return r;
    }
    constinit ns_mode_a_oneshot_root_t ns_mode_a_oneshot_exec_root = make_ns_mode_a_oneshot_image();
    static_assert(check::acyclic<list_entry<GroupA, ListA>, ns_mode_a_oneshot_layout_t>(
        make_ns_mode_a_oneshot_image(),
        ns_mode_a_oneshot_chain
    ));
#elif defined(RUNTIME_DISPATCH_POLICIES)
    constexpr bool test_runtime_dispatch_policies()
    {
        uint32_t src_buf[4]{};
        uint32_t dst_reg = 0;

        constexpr uint32_t sel_ctr1 = 0x000A'400A;
        constexpr uint32_t sel_ctr2 = 0x0000'0200;
        constexpr uint32_t tx_ctr1 = 0x0002'4002;
        constexpr uint32_t tx_ctr2 = 0x0000'0200;

        auto root = finalize_group(
            make_group(
                make_list<GroupA, ListA>(
                    make_dispatch_pair<LLI_12BSD_t>(
                        LLI_12BSD_t{ .CTR1 = sel_ctr1, .CTR2 = sel_ctr2 }
                    )
                ),
                make_list<GroupB, ListB>(
                    make_chain(
                        LLI_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4 }
                    )
                )
            )
        );

        using root_t = decltype(root);
        using SelPos = list_entry<GroupA, ListA>;
        using ExePos = list_tail<GroupA, ListA>;
        using FinishPos = list_entry<GroupB, ListB>;
        using layout_t = descriptor_dispatch_layout<SelPos, ExePos, root_t>;

        constexpr uint32_t sel_cllr = start_cllr<SelPos>(root);
        constexpr uint32_t finish_cllr = start_cllr<FinishPos>(root);

        // 1. Small heterogeneous chain (N = 4 <= auto_dispatch::literal_threshold)
        constexpr auto small_plan = layout_t::plan_steps(
            LLI_12BSD_t{
                .CTR1 = tx_ctr1,
                .CTR2 = tx_ctr2,
                .CBR1 = 16,
                .CSAR = 0,
                .CDAR = 0,
                .CLLR = sel_cllr
            },
            DESC_12B_t{
                .CTR1 = tx_ctr1,
                .CTR2 = tx_ctr2,
                .CBR1 = 12
            },
            LLI_B_t{
                .CBR1 = 8,
                .CLLR = finish_cllr
            },
            DESC_B_t{
                .CBR1 = 4
            }
        );
        typename decltype(small_plan)::type small_chain{};
        small_chain = small_plan.bind(small_chain, root);

        const uint32_t expected_small_cbr1[4] = { 40U, 28U, 24U, 20U };
        const uint32_t expected_small_cllr[4] = {
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_B_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_B_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t)))
        };
        const void* const expected_small_ptr[4] = {
            &small_chain.step<0>(),
            &small_chain.step<1>(),
            &small_chain.step<2>(),
            &small_chain.step<3>()
        };

        auto check_small = [&](auto call_fn) -> bool
        {
            if (call_fn(root, small_chain, 4U)) return false;
            for (std::size_t i = 0; i < 4U; ++i)
            {
                auto r = root;
                if (!call_fn(r, small_chain, i)) return false;
                const auto& sel = chain_node_at<0>(group_chain_at<0>(r)).current;
                if (sel.CBR1 != expected_small_cbr1[i]) return false;
                if (sel.CSAR_pointer != expected_small_ptr[i]) return false;
                if (sel.CDAR_pointer != &sel.CBR1) return false;
                if (sel.CLLR != expected_small_cllr[i]) return false;
            }
            return true;
        };

        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx);
        })) return false;
        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx, literal_dispatch{});
        })) return false;
        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx, table_dispatch{});
        })) return false;
        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx, auto_dispatch{});
        })) return false;
        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::template connect_selector<literal_dispatch>(r, c, idx);
        })) return false;
        if (!check_small([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::template connect_selector<table_dispatch>(r, c, idx);
        })) return false;

        // 2. Large heterogeneous chain (N = 7 > auto_dispatch::literal_threshold)
        constexpr auto large_plan = layout_t::plan_steps(
            LLI_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4, .CSAR = 0, .CDAR = 0, .CLLR = sel_cllr },
            DESC_12B_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 8 },
            DESC_12BS_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 10, .CSAR = 0 },
            LLI_B_t{ .CBR1 = 12, .CLLR = finish_cllr },
            DESC_B_t{ .CBR1 = 16 },
            LLI_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 20, .CSAR = 0, .CDAR = 0, .CLLR = sel_cllr },
            DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 24, .CSAR = 0, .CDAR = 0 }
        );
        typename decltype(large_plan)::type large_chain{};
        large_chain = large_plan.bind(large_chain, root);

        const uint32_t expected_large_cbr1[7] = { 40U, 28U, 32U, 24U, 20U, 40U, 36U };
        const uint32_t expected_large_cllr[7] = {
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_B_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_B_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t))),
            start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(sizeof(LLI_12BSD_t)))
        };
        const void* const expected_large_ptr[7] = {
            &large_chain.step<0>(),
            &large_chain.step<1>(),
            &large_chain.step<2>(),
            &large_chain.step<3>(),
            &large_chain.step<4>(),
            &large_chain.step<5>(),
            &large_chain.step<6>()
        };

        auto check_large = [&](auto call_fn) -> bool
        {
            if (call_fn(root, large_chain, 7U)) return false;
            for (std::size_t i = 0; i < 7U; ++i)
            {
                auto r = root;
                if (!call_fn(r, large_chain, i)) return false;
                const auto& sel = chain_node_at<0>(group_chain_at<0>(r)).current;
                if (sel.CBR1 != expected_large_cbr1[i]) return false;
                if (sel.CSAR_pointer != expected_large_ptr[i]) return false;
                if (sel.CDAR_pointer != &sel.CBR1) return false;
                if (sel.CLLR != expected_large_cllr[i]) return false;
            }
            return true;
        };

        if (!check_large([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx);
        })) return false;
        if (!check_large([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx, table_dispatch{});
        })) return false;
        if (!check_large([](auto& r, const auto& c, std::size_t idx) {
            return layout_t::connect_selector(r, c, idx, literal_dispatch{});
        })) return false;

        // 3. Mode A compatibility with explicit policy tags
        std::array<descriptor_step<DESC_12BSD_t>, 2> mode_a_arr{};
        mode_a_arr = layout_t::template make_steps<DESC_12BSD_t>(
            mode_a_arr,
            root,
            DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4, .CSAR_pointer = src_buf, .CDAR_pointer = &dst_reg },
            DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 8, .CSAR_pointer = src_buf, .CDAR_pointer = &dst_reg }
        );
        if (!layout_t::connect_selector(root, mode_a_arr, 1U, literal_dispatch{})) return false;
        if (!layout_t::connect_selector(root, mode_a_arr, 0U, table_dispatch{})) return false;
        if (!layout_t::template connect_selector<literal_dispatch>(root, mode_a_arr, 1U)) return false;
        if (!layout_t::template connect_selector<table_dispatch>(root, mode_a_arr, 0U)) return false;

        const descriptor_step<DESC_12BSD_t> mode_a_c[2] = { mode_a_arr[0], mode_a_arr[1] };
        if (!layout_t::connect_selector(root, mode_a_c, 1U, literal_dispatch{})) return false;
        if (!layout_t::connect_selector(root, mode_a_c, 0U, table_dispatch{})) return false;
        if (!layout_t::template connect_selector<literal_dispatch>(root, mode_a_c, 1U)) return false;
        if (!layout_t::template connect_selector<table_dispatch>(root, mode_a_c, 0U)) return false;

        layout_t::fixed_step_chain_for<DESC_12BSD_t, 2> mode_a_fixed{};
        mode_a_fixed = layout_t::make_steps(
            mode_a_fixed,
            root,
            DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 4, .CSAR_pointer = src_buf, .CDAR_pointer = &dst_reg },
            DESC_12BSD_t{ .CTR1 = tx_ctr1, .CTR2 = tx_ctr2, .CBR1 = 8, .CSAR_pointer = src_buf, .CDAR_pointer = &dst_reg }
        );
        if (!layout_t::connect_selector(root, mode_a_fixed, 1U, literal_dispatch{})) return false;
        if (!layout_t::template connect_selector<table_dispatch>(root, mode_a_fixed, 0U)) return false;

        // 4. Legacy public validator members must not be exposed on descriptor_dispatch_layout
        auto check_no_legacy_members = []<typename L>() consteval {
            static_assert(!requires { &L::validate; });
            static_assert(!requires { &L::validate_selector_preserved; });
            static_assert(!requires { &L::all_steps_reachable; });
            static_assert(!requires { &L::validate_selector_preserved_from_entry; });
            static_assert(!requires { &L::all_dispatch_reachable; });
            static_assert(!requires { &L::is_acyclic; });
            static_assert(!requires { &L::validate_no_empty_loops; });
        };
        check_no_legacy_members.template operator()<layout_t>();

        // 5. CSAR_pointer / CDAR_pointer accept volatile / const volatile pointers
        const volatile uint32_t cv_src = 0x1234'5678UL;
        volatile uint32_t v_dst = 0;
        static_assert(std::is_same_v<decltype(LLI_12BSD_t::CSAR_pointer), const volatile void*>);
        static_assert(std::is_same_v<decltype(LLI_12BSD_t::CDAR_pointer), volatile void*>);
        LLI_12BSD_t v_node{
            .CTR1 = tx_ctr1,
            .CTR2 = tx_ctr2,
            .CBR1 = 4,
            .CSAR_pointer = &cv_src,
            .CDAR_pointer = &v_dst
        };
        if (v_node.CSAR_pointer != &cv_src) return false;
        if (v_node.CDAR_pointer != &v_dst) return false;

        return true;
    }
    static_assert(test_runtime_dispatch_policies());
#elif defined(INVALID_DISPATCH_PAIR_SELECTOR_REJECTED)
    [[maybe_unused]] constexpr auto invalid =
        make_dispatch_pair<LLI_12BSD_t>(LLI_SD_t{});
#elif defined(LARGE_CHAIN_DEFAULT_LIMITS)
    template<std::size_t... Is>
    consteval auto make_large_chain_320(std::index_sequence<Is...>)
    {
        constexpr LLI_12BSD_t first_node{
            .CTR1 = 0x0002'4002UL,
            .CTR2 = 0x0000'0200UL,
            .CBR1 = 4UL
        };
        constexpr LLI_2SD_t step_node{
            .CTR2 = 0x0000'0200UL
        };
        return make_chain(first_node, ((void)Is, step_node)...);
    }

    struct LargeGroup;
    struct LargeList0;
    struct LargeList1;

    constexpr auto large_list_0 = make_list<LargeGroup, LargeList0>(
        make_large_chain_320(std::make_index_sequence<319>{})
    );
    constexpr auto large_list_1 = make_list<LargeGroup, LargeList1>(
        make_large_chain_320(std::make_index_sequence<319>{})
    );
    constexpr auto large_root = finalize_group(
        make_group(large_list_0, large_list_1)
    );
    using Entry = list_entry<LargeGroup, LargeList0>;

    constexpr std::size_t expected_chain_bytes =
        sizeof(LLI_12BSD_t) + 319 * sizeof(LLI_2SD_t);

    static_assert(std::is_standard_layout_v<decltype(large_root)>);
    static_assert(sizeof(large_list_0) == expected_chain_bytes);
    static_assert(sizeof(large_list_1) == expected_chain_bytes);
    static_assert(sizeof(large_root) == 2 * expected_chain_bytes + 4);
    static_assert(is_finalized_group_v<decltype(large_root)>);
    static_assert(check::group<Entry>(large_root));
    static_assert(check::nodes_reachable<Entry>(large_root));
    static_assert(check::acyclic<Entry>(large_root));
    static_assert(!check::uses_2d(large_root));
    static_assert(
        chain_node_at<319>(group_chain_at<0>(large_root)).current.CLLR ==
        start_cllr<LLI_12BSD_t>(static_cast<uint32_t>(expected_chain_bytes))
    );
    static_assert(
        chain_node_at<319>(group_chain_at<1>(large_root)).current.CLLR == 0
    );
#else
#error "A compile-test case must be selected"
#endif
}
