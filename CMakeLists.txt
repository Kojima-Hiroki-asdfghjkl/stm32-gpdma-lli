cmake_minimum_required(VERSION 3.22)

project(stm32_gpdma_lli VERSION 2.0.0 LANGUAGES CXX)

# ==========================================
# Header-only INTERFACE library target
# ==========================================

add_library(stm32_gpdma_lli INTERFACE)
add_library(stm32_gpdma_lli::stm32_gpdma_lli ALIAS stm32_gpdma_lli)

target_include_directories(stm32_gpdma_lli INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(stm32_gpdma_lli INTERFACE cxx_std_20)

# ==========================================
# Tests (enabled when built as top-level project)
# ==========================================

option(STM32_GPDMA_LLI_BUILD_TESTS "Build and register CTest suite" ${PROJECT_IS_TOP_LEVEL})
option(STM32_GPDMA_LLI_ENABLE_ARM_CLANG_TEST "Enable Clang C++20 pedantic check against ARM sysroot" OFF)
set(STM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS "" CACHE STRING
    "Extra compiler flags passed to compile/standalone-header tests (e.g. -m32 or -mcpu=cortex-m33 ...)")

if(STM32_GPDMA_LLI_BUILD_TESTS)
    include(CTest)
endif()

if(STM32_GPDMA_LLI_BUILD_TESTS AND BUILD_TESTING)
    function(add_gpdma_compile_test name case_name expect_success)
        add_test(
            NAME ${name}
            COMMAND ${CMAKE_COMMAND}
                "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/program_list_tag_compile_test.cpp"
                "-DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
                "-DCASE_NAME=${case_name}"
                "-DEXPECT_SUCCESS=${expect_success}"
                "-DEXTRA_CXX_FLAGS=${STM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_compile_test.cmake"
        )
    endfunction()

    add_gpdma_compile_test(group_list_tags_unique UNIQUE_TAGS TRUE)
    add_gpdma_compile_test(subgroup_composition SUBGROUP_COMPOSITION TRUE)
    add_gpdma_compile_test(reuse_group REUSE_GROUP TRUE)
    add_gpdma_compile_test(node_index_range NODE_INDEX_RANGE TRUE)
    add_gpdma_compile_test(auto_connect_lists AUTO_CONNECT_LISTS TRUE)
    add_gpdma_compile_test(explicit_list_end EXPLICIT_LIST_END TRUE)
    add_gpdma_compile_test(multiple_group_instances MULTIPLE_GROUP_INSTANCES TRUE)
    add_gpdma_compile_test(list_tag_only LIST_TAG_ONLY TRUE)
    add_gpdma_compile_test(tagless_lists TAGLESS_LISTS TRUE)
    add_gpdma_compile_test(finalized_instantiate_rejected FINALIZED_INSTANTIATE_REJECTED FALSE)
    add_gpdma_compile_test(finalized_group FINALIZED_GROUP TRUE)
    add_gpdma_compile_test(finalized_wiring_rejected FINALIZED_WIRING_REJECTED FALSE)
    add_gpdma_compile_test(declarative_wiring_composition DECLARATIVE_WIRING_COMPOSITION TRUE)
    add_gpdma_compile_test(invalid_jump_wiring INVALID_JUMP_WIRING FALSE)
    add_gpdma_compile_test(invalid_group_wiring INVALID_GROUP_WIRING FALSE)
    add_gpdma_compile_test(group_list_tags_duplicate_head DUPLICATE_HEAD FALSE)
    add_gpdma_compile_test(group_list_tags_duplicate_tail DUPLICATE_TAIL FALSE)
    add_gpdma_compile_test(descriptor_dispatch_extended DESCRIPTOR_DISPATCH_EXTENDED TRUE)
    add_gpdma_compile_test(descriptor_mismatched_executor_rejected DESCRIPTOR_MISMATCHED_EXECUTOR_REJECTED FALSE)
    add_gpdma_compile_test(descriptor_invalid_selector_rejected DESCRIPTOR_INVALID_SELECTOR_REJECTED FALSE)
    add_gpdma_compile_test(descriptor_non_adjacent_rejected DESCRIPTOR_NON_ADJACENT_REJECTED FALSE)
    add_gpdma_compile_test(graph_and_settings_checks GRAPH_AND_SETTINGS_CHECKS TRUE)
    add_gpdma_compile_test(conflicting_jump_wiring CONFLICTING_JUMP_WIRING FALSE)
    add_gpdma_compile_test(conflicting_jump_end_wiring CONFLICTING_JUMP_END_WIRING FALSE)
    add_gpdma_compile_test(unfinalized_load_rejected UNFINALIZED_LOAD_LLI_REJECTED FALSE)
    add_gpdma_compile_test(invalid_load_position_rejected INVALID_LOAD_LLI_POSITION_REJECTED FALSE)
    add_gpdma_compile_test(invalid_entry_init_index_rejected INVALID_ENTRY_INIT_INDEX_REJECTED FALSE)
    add_gpdma_compile_test(diagnostic_edge_cases DIAGNOSTIC_EDGE_CASES TRUE)
    add_gpdma_compile_test(invalid_make_list_chain_rejected INVALID_MAKE_LIST_CHAIN_REJECTED FALSE)
    add_gpdma_compile_test(invalid_start_cllr_position_type_rejected INVALID_START_CLLR_POSITION_TYPE_REJECTED FALSE)
    add_gpdma_compile_test(descriptor_invalid_executor_image_rejected DESCRIPTOR_INVALID_EXECUTOR_IMAGE_REJECTED FALSE)
    add_gpdma_compile_test(descriptor_missing_root_arg_rejected DESCRIPTOR_MISSING_4TH_ROOT_ARG_REJECTED FALSE)
    add_gpdma_compile_test(variable_dispatch_and_helpers BETA4_VARIABLE_DISPATCH_AND_HELPERS TRUE)
    add_gpdma_compile_test(runtime_dispatch_policies RUNTIME_DISPATCH_POLICIES TRUE)
    add_gpdma_compile_test(invalid_dispatch_pair_selector_rejected INVALID_DISPATCH_PAIR_SELECTOR_REJECTED FALSE)
    add_gpdma_compile_test(large_chain_default_limits LARGE_CHAIN_DEFAULT_LIMITS TRUE)

    # Standalone self-contained header check (all 18 headers)
    add_test(
        NAME standalone_headers_self_contained
        COMMAND ${CMAKE_COMMAND}
            "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
            "-DEXTRA_CXX_FLAGS=${STM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_standalone_headers_test.cmake"
    )

    # Linked ARM ELF binary layout, relocation, and static-constructor checks
    get_filename_component(TEST_TOOLCHAIN_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(CMAKE_CXX_COMPILER MATCHES "arm-none-eabi")
        find_program(GPDMA_NM
            NAMES arm-none-eabi-nm
            PATHS "${TEST_TOOLCHAIN_BIN_DIR}"
        )
        find_program(GPDMA_OBJCOPY
            NAMES arm-none-eabi-objcopy
            PATHS "${TEST_TOOLCHAIN_BIN_DIR}"
        )
        find_program(GPDMA_READELF
            NAMES arm-none-eabi-readelf
            PATHS "${TEST_TOOLCHAIN_BIN_DIR}"
        )

        if(GPDMA_NM AND GPDMA_OBJCOPY AND GPDMA_READELF)
            function(add_gpdma_binary_layout_test name opt_flags)
                add_test(
                    NAME ${name}
                    COMMAND ${CMAKE_COMMAND}
                        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
                        "-DNM_EXECUTABLE=${GPDMA_NM}"
                        "-DOBJCOPY_EXECUTABLE=${GPDMA_OBJCOPY}"
                        "-DREADELF_EXECUTABLE=${GPDMA_READELF}"
                        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/binary_layout_relocation_test.cpp"
                        "-DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
                        "-DLINKER_SCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tests/binary_layout_test.ld"
                        "-DOPT_FLAGS=${opt_flags}"
                        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/test_work/${name}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_binary_layout_test.cmake"
                )
            endfunction()

            add_gpdma_binary_layout_test(binary_layout_O0 "-O0")
            add_gpdma_binary_layout_test(binary_layout_Og "-Og")
            add_gpdma_binary_layout_test(binary_layout_O2 "-O2")
            add_gpdma_binary_layout_test(binary_layout_O3 "-O3")
            add_gpdma_binary_layout_test(binary_layout_Os "-Os")
            add_gpdma_binary_layout_test(binary_layout_O2_lto "-O2 -flto")
            add_gpdma_binary_layout_test(binary_layout_Os_lto "-Os -flto")
        endif()

        # Clang C++20 pedantic compatibility (opt-in; clang++ or STM32Cube starm-clangd)
        if(STM32_GPDMA_LLI_ENABLE_ARM_CLANG_TEST)
            find_program(GPDMA_CLANGXX NAMES clang++ starm-clang++)
            file(GLOB GPDMA_ST_CLANGD_DIRS "$ENV{LOCALAPPDATA}/stm32cube/bundles/st-arm-clangd/*/bin")
            find_program(GPDMA_CLANGD
                NAMES starm-clangd
                PATHS ${GPDMA_ST_CLANGD_DIRS}
            )
            if(GPDMA_CLANGXX OR GPDMA_CLANGD)
                add_test(
                    NAME clang_c20_pedantic_compat
                    COMMAND ${CMAKE_COMMAND}
                        "-DCLANGXX=${GPDMA_CLANGXX}"
                        "-DCLANGD=${GPDMA_CLANGD}"
                        "-DGCC_DRIVER=${CMAKE_CXX_COMPILER}"
                        "-DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
                        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/program_list_tag_compile_test.cpp"
                        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/test_work/clang_c20_pedantic_compat"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_clang_compat_test.cmake"
                )
            endif()
        endif()
    endif()
endif()
