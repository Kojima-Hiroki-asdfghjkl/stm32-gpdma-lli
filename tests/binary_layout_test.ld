ENTRY(_test_entry)

MEMORY
{
  ROM   (rx) : ORIGIN = 0x08000000, LENGTH = 512K
  SRAM1 (rw) : ORIGIN = 0x20020000, LENGTH = 64K
  SRAM2 (rw) : ORIGIN = 0x20030000, LENGTH = 64K
  SRAM3 (rw) : ORIGIN = 0x200A0000, LENGTH = 64K
}

SECTIONS
{
  .text : ALIGN(8)
  {
    KEEP(*(.text._test_entry))
    *(.text .text.*)
  } > ROM

  .rodata (READONLY) : ALIGN(8)
  {
    *(.rodata .rodata.*)
  } > ROM

  .test_mode_a (READONLY) : ALIGN(8)
  {
    KEEP(*(.test_mode_a))
  } > ROM

  .test_mode_b (READONLY) : ALIGN(8)
  {
    KEEP(*(.test_mode_b))
  } > ROM

  .init_array (READONLY) : ALIGN(4)
  {
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
  } > ROM

  .ARM.exidx (READONLY) : ALIGN(4)
  {
    *(.ARM.exidx*)
  } > ROM

  .sram1_root : ALIGN(8)
  {
    KEEP(*(.sram1_root))
  } > SRAM1 AT > ROM

  .sram2_root : ALIGN(8)
  {
    KEEP(*(.sram2_root))
  } > SRAM2 AT > ROM

  .data : ALIGN(8)
  {
    *(.data .data.*)
  } > SRAM3 AT > ROM

  .bss (NOLOAD) : ALIGN(8)
  {
    *(.bss .bss.*)
    *(COMMON)
  } > SRAM3

  /DISCARD/ :
  {
    *(.note*)
    *(.comment*)
  }
}
