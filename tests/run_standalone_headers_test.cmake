if(NOT DEFINED CXX_COMPILER OR NOT DEFINED INCLUDE_DIR)
    message(FATAL_ERROR "Standalone-headers test arguments are incomplete")
endif()

file(GLOB_RECURSE headers
    "${INCLUDE_DIR}/*.hpp"
)
list(SORT headers)

if(NOT headers)
    message(FATAL_ERROR "No headers found under ${INCLUDE_DIR}")
endif()

set(work_dir "${CMAKE_CURRENT_BINARY_DIR}/test_work/standalone_headers")
file(MAKE_DIRECTORY "${work_dir}")
set(wrapper_cpp "${work_dir}/header_check.cpp")

set(extra_flags_list "")
if(DEFINED EXTRA_CXX_FLAGS AND NOT "${EXTRA_CXX_FLAGS}" STREQUAL "")
    separate_arguments(extra_flags_list NATIVE_COMMAND "${EXTRA_CXX_FLAGS}")
endif()

foreach(hdr IN LISTS headers)
    file(RELATIVE_PATH rel_hdr "${INCLUDE_DIR}" "${hdr}")
    file(WRITE "${wrapper_cpp}" "#include \"${rel_hdr}\"\n")
    execute_process(
        COMMAND
            "${CXX_COMPILER}"
            -std=c++20
            -Wall
            -Wextra
            -Wpedantic
            -Werror
            ${extra_flags_list}
            -fsyntax-only
            "-I${INCLUDE_DIR}"
            "${wrapper_cpp}"
        RESULT_VARIABLE res
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    if(NOT res EQUAL 0)
        message(FATAL_ERROR
            "Standalone header syntax check failed for ${hdr}:\n${out}\n${err}"
        )
    endif()
endforeach()
