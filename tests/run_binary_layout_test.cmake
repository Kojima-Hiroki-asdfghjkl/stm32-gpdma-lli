foreach(var IN ITEMS
    CXX_COMPILER NM_EXECUTABLE OBJCOPY_EXECUTABLE READELF_EXECUTABLE
    SOURCE INCLUDE_DIR LINKER_SCRIPT OPT_FLAGS WORK_DIR
)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "Missing required argument: ${var}")
    endif()
endforeach()

file(MAKE_DIRECTORY "${WORK_DIR}")

set(elf_file "${WORK_DIR}/binary_layout_test.elf")
set(opt_list "${OPT_FLAGS}")
separate_arguments(opt_list)

execute_process(
    COMMAND
        "${CXX_COMPILER}"
        ${opt_list}
        -std=c++20
        -Wall
        -Wextra
        -Wno-missing-field-initializers
        -Wpedantic
        -Werror
        -mcpu=cortex-m33
        -mfpu=fpv5-sp-d16
        -mfloat-abi=hard
        -fno-exceptions
        -fno-rtti
        -fno-threadsafe-statics
        -fdata-sections
        -ffunction-sections
        -nostdlib
        "-Wl,--gc-sections"
        "-T" "${LINKER_SCRIPT}"
        "-I${INCLUDE_DIR}"
        "${SOURCE}"
        -lgcc
        -o "${elf_file}"
    RESULT_VARIABLE build_res
    OUTPUT_VARIABLE build_out
    ERROR_VARIABLE build_err
)

if(NOT build_res EQUAL 0)
    message(FATAL_ERROR
        "Binary layout test build failed (${OPT_FLAGS}):\n${build_out}\n${build_err}"
    )
endif()

# 1. Check nm for zero static constructors and extract symbol addresses
execute_process(
    COMMAND "${NM_EXECUTABLE}" "${elf_file}"
    RESULT_VARIABLE nm_res
    OUTPUT_VARIABLE nm_out
    ERROR_VARIABLE nm_err
)
if(NOT nm_res EQUAL 0)
    message(FATAL_ERROR "arm-none-eabi-nm failed:\n${nm_err}")
endif()

string(FIND "${nm_out}" "_GLOBAL__sub_I_" subi_pos)
if(NOT subi_pos EQUAL -1)
    message(FATAL_ERROR "Found unexpected _GLOBAL__sub_I_ static constructor (${OPT_FLAGS}):\n${nm_out}")
endif()

string(FIND "${nm_out}" "__static_initialization_and_destruction" sinit_pos)
if(NOT sinit_pos EQUAL -1)
    message(FATAL_ERROR "Found unexpected static initialization helper (${OPT_FLAGS}):\n${nm_out}")
endif()

function(extract_symbol_addr nm_text sym_name out_var)
    string(REGEX MATCH "([0-9a-fA-F]+) [A-Za-z] [^\r\n]*${sym_name}(\r?\n|$)" match_line "${nm_text}")
    if(NOT match_line)
        message(FATAL_ERROR "Symbol '${sym_name}' not found in nm output")
    endif()
    string(TOUPPER "${CMAKE_MATCH_1}" addr_hex)
    set(${out_var} "${addr_hex}" PARENT_SCOPE)
endfunction()

extract_symbol_addr("${nm_out}" "g_test_src_words" ADDR_SRC)
extract_symbol_addr("${nm_out}" "g_test_dst_words" ADDR_DST)
extract_symbol_addr("${nm_out}" "g_mode_a_ring" ADDR_MODE_A)
extract_symbol_addr("${nm_out}" "g_mode_b_chain" ADDR_MODE_B)
extract_symbol_addr("${nm_out}" "EXEC_ROOT_A" ADDR_ROOT_A)
extract_symbol_addr("${nm_out}" "EXEC_ROOT_B" ADDR_ROOT_B)

if(NOT ADDR_ROOT_A STREQUAL "20020000")
    message(FATAL_ERROR "Expected EXEC_ROOT_A at 20020000, got ${ADDR_ROOT_A}")
endif()
if(NOT ADDR_ROOT_B STREQUAL "20030000")
    message(FATAL_ERROR "Expected EXEC_ROOT_B at 20030000, got ${ADDR_ROOT_B}")
endif()

# 2. Check readelf -l for zero RWE segments
execute_process(
    COMMAND "${READELF_EXECUTABLE}" -l "${elf_file}"
    RESULT_VARIABLE readelf_res
    OUTPUT_VARIABLE readelf_out
    ERROR_VARIABLE readelf_err
)
if(NOT readelf_res EQUAL 0)
    message(FATAL_ERROR "arm-none-eabi-readelf failed:\n${readelf_err}")
endif()

string(FIND "${readelf_out}" "RWE" rwe_pos)
if(NOT rwe_pos EQUAL -1)
    message(FATAL_ERROR "Found RWX (RWE) ELF segment (${OPT_FLAGS}):\n${readelf_out}")
endif()

# 3. Extract binary sections and verify relocated memory words
function(dump_section_hex sec_name out_hex out_len)
    set(bin_path "${WORK_DIR}/${sec_name}.bin")
    execute_process(
        COMMAND "${OBJCOPY_EXECUTABLE}" -O binary "--only-section=${sec_name}" "${elf_file}" "${bin_path}"
        RESULT_VARIABLE oc_res
        ERROR_VARIABLE oc_err
    )
    if(NOT oc_res EQUAL 0)
        message(FATAL_ERROR "objcopy failed for ${sec_name}:\n${oc_err}")
    endif()
    file(SIZE "${bin_path}" bin_size)
    if(bin_size GREATER 0)
        file(READ "${bin_path}" hex_str HEX)
        string(TOUPPER "${hex_str}" hex_str)
    else()
        set(hex_str "")
    endif()
    set(${out_hex} "${hex_str}" PARENT_SCOPE)
    set(${out_len} "${bin_size}" PARENT_SCOPE)
endfunction()

function(read_le32 hex_str byte_offset out_hex)
    math(EXPR start_char "${byte_offset} * 2")
    string(SUBSTRING "${hex_str}" ${start_char} 8 le_word)
    string(SUBSTRING "${le_word}" 0 2 b0)
    string(SUBSTRING "${le_word}" 2 2 b1)
    string(SUBSTRING "${le_word}" 4 2 b2)
    string(SUBSTRING "${le_word}" 6 2 b3)
    set(${out_hex} "${b3}${b2}${b1}${b0}" PARENT_SCOPE)
endfunction()

function(hex_add base_hex offset_dec out_hex)
    math(EXPR sum_dec "0x${base_hex} + ${offset_dec}")
    math(EXPR sum_hex "${sum_dec}" OUTPUT_FORMAT HEXADECIMAL)
    string(REPLACE "0x" "" sum_hex "${sum_hex}")
    string(TOUPPER "${sum_hex}" sum_hex)
    string(LENGTH "${sum_hex}" hex_len)
    while(hex_len LESS 8)
        set(sum_hex "0${sum_hex}")
        math(EXPR hex_len "${hex_len} + 1")
    endwhile()
    set(${out_hex} "${sum_hex}" PARENT_SCOPE)
endfunction()

function(assert_word label hex_str byte_offset expected_hex)
    read_le32("${hex_str}" ${byte_offset} actual_hex)
    if(NOT actual_hex STREQUAL "${expected_hex}")
        message(FATAL_ERROR
            "${label} @+${byte_offset}: expected 0x${expected_hex}, got 0x${actual_hex}"
        )
    endif()
endfunction()

dump_section_hex(".init_array" HEX_INIT_ARRAY LEN_INIT_ARRAY)
if(NOT LEN_INIT_ARRAY EQUAL 0)
    message(FATAL_ERROR "Expected .init_array to be empty, got ${LEN_INIT_ARRAY} bytes")
endif()

# Verify .sram1_root (Mode A ROOT: 88 bytes)
dump_section_hex(".sram1_root" HEX_ROOT_A LEN_ROOT_A)
if(NOT LEN_ROOT_A EQUAL 88)
    message(FATAL_ERROR "Expected .sram1_root size 88, got ${LEN_ROOT_A}")
endif()

hex_add("${ADDR_SRC}" 4 ADDR_SRC_1)
hex_add("${ADDR_SRC}" 8 ADDR_SRC_2)
hex_add("${ADDR_SRC}" 12 ADDR_SRC_3)
hex_add("${ADDR_DST}" 4 ADDR_DST_1)
hex_add("${ADDR_DST}" 8 ADDR_DST_2)
hex_add("${ADDR_DST}" 12 ADDR_DST_3)

assert_word("ROOT_A.Node0.CSAR" "${HEX_ROOT_A}" 12 "${ADDR_SRC}")
assert_word("ROOT_A.Node0.CDAR" "${HEX_ROOT_A}" 16 "${ADDR_DST}")
assert_word("ROOT_A.Node0.CLLR" "${HEX_ROOT_A}" 20 "50010018")
assert_word("ROOT_A.Node1.CSAR" "${HEX_ROOT_A}" 28 "${ADDR_SRC_1}")
assert_word("ROOT_A.Node1.CLLR" "${HEX_ROOT_A}" 32 "F8010024")
assert_word("ROOT_A.Sel.CBR1"   "${HEX_ROOT_A}" 44 "00000020")
assert_word("ROOT_A.Sel.CSAR"   "${HEX_ROOT_A}" 48 "${ADDR_MODE_A}")
assert_word("ROOT_A.Sel.CDAR"   "${HEX_ROOT_A}" 52 "20020030")
assert_word("ROOT_A.Sel.CLLR"   "${HEX_ROOT_A}" 56 "F801003C")
assert_word("ROOT_A.Exe.CLLR"   "${HEX_ROOT_A}" 80 "F8010024")

# Verify .test_mode_a (Mode A 3-step ring: 96 bytes)
dump_section_hex(".test_mode_a" HEX_MODE_A LEN_MODE_A)
if(NOT LEN_MODE_A EQUAL 96)
    message(FATAL_ERROR "Expected .test_mode_a size 96, got ${LEN_MODE_A}")
endif()

hex_add("${ADDR_MODE_A}" 32 ADDR_MODE_A_1)
hex_add("${ADDR_MODE_A}" 64 ADDR_MODE_A_2)

assert_word("ModeA[0].next_csar" "${HEX_MODE_A}" 0  "${ADDR_MODE_A_1}")
assert_word("ModeA[0].next_cdar" "${HEX_MODE_A}" 4  "20020030")
assert_word("ModeA[0].next_cllr" "${HEX_MODE_A}" 8  "F801003C")
assert_word("ModeA[0].exe.cbr1"  "${HEX_MODE_A}" 20 "00000004")
assert_word("ModeA[0].exe.csar"  "${HEX_MODE_A}" 24 "${ADDR_SRC}")
assert_word("ModeA[0].exe.cdar"  "${HEX_MODE_A}" 28 "${ADDR_DST}")

assert_word("ModeA[1].next_csar" "${HEX_MODE_A}" 32 "${ADDR_MODE_A_2}")
assert_word("ModeA[1].next_cdar" "${HEX_MODE_A}" 36 "20020030")
assert_word("ModeA[1].next_cllr" "${HEX_MODE_A}" 40 "F801003C")
assert_word("ModeA[1].exe.cbr1"  "${HEX_MODE_A}" 52 "00000008")
assert_word("ModeA[1].exe.csar"  "${HEX_MODE_A}" 56 "${ADDR_SRC_1}")
assert_word("ModeA[1].exe.cdar"  "${HEX_MODE_A}" 60 "${ADDR_DST_1}")

assert_word("ModeA[2].next_csar" "${HEX_MODE_A}" 64 "${ADDR_MODE_A}")
assert_word("ModeA[2].next_cdar" "${HEX_MODE_A}" 68 "20020030")
assert_word("ModeA[2].next_cllr" "${HEX_MODE_A}" 72 "F801003C")
assert_word("ModeA[2].exe.cbr1"  "${HEX_MODE_A}" 84 "0000000C")
assert_word("ModeA[2].exe.csar"  "${HEX_MODE_A}" 88 "${ADDR_SRC_2}")
assert_word("ModeA[2].exe.cdar"  "${HEX_MODE_A}" 92 "${ADDR_DST_2}")

# Verify .sram2_root (Mode B ROOT: 52 bytes)
dump_section_hex(".sram2_root" HEX_ROOT_B LEN_ROOT_B)
if(NOT LEN_ROOT_B EQUAL 52)
    message(FATAL_ERROR "Expected .sram2_root size 52, got ${LEN_ROOT_B}")
endif()

assert_word("ROOT_B.Sel.CBR1"    "${HEX_ROOT_B}" 8  "00000028")
assert_word("ROOT_B.Sel.CSAR"    "${HEX_ROOT_B}" 12 "${ADDR_MODE_B}")
assert_word("ROOT_B.Sel.CDAR"    "${HEX_ROOT_B}" 16 "20030008")
assert_word("ROOT_B.Sel.CLLR"    "${HEX_ROOT_B}" 20 "F8010018")
assert_word("ROOT_B.Exe.CLLR"    "${HEX_ROOT_B}" 44 "F8010000")

# Verify .test_mode_b (Mode B packed chain: 40 + 36 + 24 = 100 bytes)
dump_section_hex(".test_mode_b" HEX_MODE_B LEN_MODE_B)
if(NOT LEN_MODE_B EQUAL 100)
    message(FATAL_ERROR "Expected .test_mode_b size 100, got ${LEN_MODE_B}")
endif()

hex_add("${ADDR_MODE_B}" 40 ADDR_MODE_B_1)
hex_add("${ADDR_MODE_B}" 76 ADDR_MODE_B_2)

assert_word("ModeB[0].next_cbr1" "${HEX_MODE_B}" 0  "00000024")
assert_word("ModeB[0].next_csar" "${HEX_MODE_B}" 4  "${ADDR_MODE_B_1}")
assert_word("ModeB[0].next_cdar" "${HEX_MODE_B}" 8  "20030008")
assert_word("ModeB[0].next_cllr" "${HEX_MODE_B}" 12 "F8010018")
assert_word("ModeB[0].exe.csar"  "${HEX_MODE_B}" 28 "${ADDR_SRC_2}")
assert_word("ModeB[0].exe.cdar"  "${HEX_MODE_B}" 32 "${ADDR_DST_2}")

assert_word("ModeB[1].next_cbr1" "${HEX_MODE_B}" 40 "00000018")
assert_word("ModeB[1].next_csar" "${HEX_MODE_B}" 44 "${ADDR_MODE_B_2}")
assert_word("ModeB[1].next_cdar" "${HEX_MODE_B}" 48 "20030008")
assert_word("ModeB[1].next_cllr" "${HEX_MODE_B}" 52 "20010018")
assert_word("ModeB[1].exe.cbr1"  "${HEX_MODE_B}" 64 "0000000C")
assert_word("ModeB[1].exe.csar"  "${HEX_MODE_B}" 68 "${ADDR_SRC_3}")
assert_word("ModeB[1].exe.cdar"  "${HEX_MODE_B}" 72 "${ADDR_DST_3}")

assert_word("ModeB[2].next_cbr1" "${HEX_MODE_B}" 76 "00000028")
assert_word("ModeB[2].next_csar" "${HEX_MODE_B}" 80 "${ADDR_MODE_B}")
assert_word("ModeB[2].next_cdar" "${HEX_MODE_B}" 84 "20030008")
assert_word("ModeB[2].next_cllr" "${HEX_MODE_B}" 88 "F8010018")
assert_word("ModeB[2].exe.cbr1"  "${HEX_MODE_B}" 92 "00000000")
assert_word("ModeB[2].exe.cllr"  "${HEX_MODE_B}" 96 "F8010000")
