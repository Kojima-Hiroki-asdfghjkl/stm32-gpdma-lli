if(NOT DEFINED CXX_COMPILER OR
   NOT DEFINED SOURCE OR
   NOT DEFINED INCLUDE_DIR OR
   NOT DEFINED CASE_NAME OR
   NOT DEFINED EXPECT_SUCCESS)
    message(FATAL_ERROR "Compile-test arguments are incomplete")
endif()

set(extra_flags_list "")
if(DEFINED EXTRA_CXX_FLAGS AND NOT "${EXTRA_CXX_FLAGS}" STREQUAL "")
    separate_arguments(extra_flags_list NATIVE_COMMAND "${EXTRA_CXX_FLAGS}")
endif()

execute_process(
    COMMAND
        "${CXX_COMPILER}"
        -std=c++20
        -Wall
        -Wextra
        -Wno-missing-field-initializers
        -Wpedantic
        ${extra_flags_list}
        -fsyntax-only
        "-I${INCLUDE_DIR}"
        "-D${CASE_NAME}"
        "${SOURCE}"
    RESULT_VARIABLE compile_result
    OUTPUT_VARIABLE compile_stdout
    ERROR_VARIABLE compile_stderr
)

set(compile_output "${compile_stdout}\n${compile_stderr}")

if(EXPECT_SUCCESS)
    if(NOT compile_result EQUAL 0)
        message(FATAL_ERROR
            "Expected compilation to succeed for ${CASE_NAME}:\n${compile_output}"
        )
    endif()
else()
    if(compile_result EQUAL 0)
        message(FATAL_ERROR
            "Expected compilation to fail for ${CASE_NAME}"
        )
    endif()

    if(CASE_NAME STREQUAL "DUPLICATE_HEAD" OR
           CASE_NAME STREQUAL "DUPLICATE_TAIL")
        set(expected_diagnostic
            "GroupTag/ListTag pair must be unique in one ROOT"
        )
    elseif(CASE_NAME STREQUAL "INVALID_JUMP_WIRING" OR
           CASE_NAME STREQUAL "INVALID_GROUP_WIRING")
        set(expected_diagnostic
            "Wiring rule target position must exist in one ROOT"
        )
    elseif(CASE_NAME STREQUAL "CONFLICTING_JUMP_WIRING" OR
           CASE_NAME STREQUAL "CONFLICTING_JUMP_END_WIRING")
        set(expected_diagnostic
            "Conflicting wiring rules target the same source node in one group call"
        )
    elseif(CASE_NAME STREQUAL "FINALIZED_INSTANTIATE_REJECTED" OR
           CASE_NAME STREQUAL "FINALIZED_WIRING_REJECTED")
        set(expected_diagnostic
            "finalized_group cannot be modified, wired, instantiated, or finalized again"
        )
    elseif(CASE_NAME STREQUAL "DESCRIPTOR_MISMATCHED_EXECUTOR_REJECTED")
        set(expected_diagnostic
            "ExecutorImage registers must match Executor LLI node in ROOT"
        )
    elseif(CASE_NAME STREQUAL "DESCRIPTOR_INVALID_SELECTOR_REJECTED")
        set(expected_diagnostic
            "Selector node must be LLI_BSD_t, LLI_1BSD_t, LLI_2BSD_t, or LLI_12BSD_t"
        )
    elseif(CASE_NAME STREQUAL "DESCRIPTOR_NON_ADJACENT_REJECTED")
        set(expected_diagnostic
            "Executor node must be placed immediately after Selector node in ROOT"
        )
    elseif(CASE_NAME STREQUAL "UNFINALIZED_LOAD_LLI_REJECTED")
        set(expected_diagnostic
            "load requires a finalized_group; call finalize_group first"
        )
    elseif(CASE_NAME STREQUAL "INVALID_LOAD_LLI_POSITION_REJECTED")
        set(expected_diagnostic
            "Specified GroupTag/ListTag does not exist in ROOT"
        )
    elseif(CASE_NAME STREQUAL "INVALID_ENTRY_INIT_INDEX_REJECTED")
        set(expected_diagnostic
            "Specified NodeIndex is out of range for target List in ROOT"
        )
    elseif(CASE_NAME STREQUAL "INVALID_MAKE_LIST_CHAIN_REJECTED")
        set(expected_diagnostic
            "make_list argument must be a chain created by make_chain(...)"
        )
    elseif(CASE_NAME STREQUAL "INVALID_START_CLLR_POSITION_TYPE_REJECTED")
        set(expected_diagnostic
            "Position type must be node_at, list_entry, or list_tail"
        )
    elseif(CASE_NAME STREQUAL "DESCRIPTOR_INVALID_EXECUTOR_IMAGE_REJECTED")
        set(expected_diagnostic
            "ExecutorImage must be a valid DESC_*_t or LLI_*_t layout type"
        )
    elseif(CASE_NAME STREQUAL "DESCRIPTOR_MISSING_4TH_ROOT_ARG_REJECTED")
        set(expected_diagnostic
            "descriptor_dispatch_layout<Selector, Executor, ROOT> requires a finalized_group as the 3rd argument"
        )
    elseif(CASE_NAME STREQUAL "INVALID_DISPATCH_PAIR_SELECTOR_REJECTED")
        set(expected_diagnostic
            "Selector node must be LLI_BSD_t, LLI_1BSD_t, LLI_2BSD_t, or LLI_12BSD_t"
        )
    endif()

    if(DEFINED expected_diagnostic)
        string(FIND "${compile_output}" "${expected_diagnostic}" diagnostic_position)

        if(diagnostic_position EQUAL -1)
            message(FATAL_ERROR
                "Compilation failed without the expected diagnostic for "
                "${CASE_NAME}:\n${compile_output}"
            )
        endif()
    endif()
endif()
