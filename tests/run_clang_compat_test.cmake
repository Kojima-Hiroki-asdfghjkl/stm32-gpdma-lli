foreach(var IN ITEMS INCLUDE_DIR SOURCE WORK_DIR)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "Missing required argument: ${var}")
    endif()
endforeach()

set(cases
    UNIQUE_TAGS
    SUBGROUP_COMPOSITION
    DECLARATIVE_WIRING_COMPOSITION
    DESCRIPTOR_DISPATCH_EXTENDED
    GRAPH_AND_SETTINGS_CHECKS
    DIAGNOSTIC_EDGE_CASES
    BETA4_VARIABLE_DISPATCH_AND_HELPERS
    RUNTIME_DISPATCH_POLICIES
)

file(MAKE_DIRECTORY "${WORK_DIR}")

if(CLANGXX)
    foreach(case_name IN LISTS cases)
        execute_process(
            COMMAND
                "${CLANGXX}"
                --target=arm-none-eabi
                -mcpu=cortex-m33
                -mfpu=fpv5-sp-d16
                -mfloat-abi=hard
                -std=c++20
                -Wall
                -Wextra
                -Wno-missing-field-initializers
                -Wpedantic
                -Werror
                -fsyntax-only
                "-I${INCLUDE_DIR}"
                "-D${case_name}"
                "${SOURCE}"
            RESULT_VARIABLE res
            OUTPUT_VARIABLE out
            ERROR_VARIABLE err
        )
        if(NOT res EQUAL 0)
            message(FATAL_ERROR
                "clang++ compatibility check failed for ${case_name}:\n${out}\n${err}"
            )
        endif()
    endforeach()
elseif(CLANGD)
    if(NOT DEFINED GCC_DRIVER OR "${GCC_DRIVER}" STREQUAL "")
        message(FATAL_ERROR "GCC_DRIVER is required when using CLANGD")
    endif()
    get_filename_component(source_dir "${SOURCE}" DIRECTORY)
    get_filename_component(project_root "${source_dir}" DIRECTORY)
    foreach(case_name IN LISTS cases)
        set(cmd_line "\"${GCC_DRIVER}\" -std=c++20 -Wall -Wextra -Wno-missing-field-initializers -Wpedantic -Werror -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -I${INCLUDE_DIR} -D${case_name} -c ${SOURCE}")
        string(REPLACE "\"" "\\\"" escaped_cmd "${cmd_line}")
        file(WRITE "${WORK_DIR}/compile_commands.json"
            "[\n  {\n    \"directory\": \"${project_root}\",\n    \"command\": \"${escaped_cmd}\",\n    \"file\": \"${SOURCE}\"\n  }\n]\n"
        )
        execute_process(
            COMMAND
                "${CLANGD}"
                "--compile-commands-dir=${WORK_DIR}"
                "--query-driver=${GCC_DRIVER}*"
                "--check-locations=false"
                "--check=${SOURCE}"
            RESULT_VARIABLE res
            OUTPUT_VARIABLE out
            ERROR_VARIABLE err
        )
        set(combined "${out}\n${err}")
        string(FIND "${combined}" "All checks completed, 0 errors" ok_pos)
        if(NOT res EQUAL 0 OR ok_pos EQUAL -1)
            message(FATAL_ERROR
                "starm-clangd compatibility check failed for ${case_name} (exit=${res}):\n${combined}"
            )
        endif()
    endforeach()
else()
    message(FATAL_ERROR "Neither CLANGXX nor CLANGD was provided")
endif()
