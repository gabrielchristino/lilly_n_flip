OUTPUT_ARCH(arm)
ENTRY(_start)
MEMORY { rom : ORIGIN = 0x08000000, LENGTH = 32M
         iwram : ORIGIN = 0x03000000, LENGTH = 31K
         ewram : ORIGIN = 0x02000000, LENGTH = 256K }
SECTIONS {
  .text : { KEEP(*(.crt0)) *(.text .text.*) *(.rodata .rodata.*) *(.glue*) . = ALIGN(4); } > rom
  .ARM.exidx : { *(.ARM.exidx*) . = ALIGN(4); } > rom
  .data : { __data_start = .; *(.iwram .iwram.*) *(.data .data.*) . = ALIGN(4); __data_end = .; } > iwram AT > rom
  __data_load = LOADADDR(.data);
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; } > iwram
  .ewram (NOLOAD) : { *(.ewram) } > ewram
}
