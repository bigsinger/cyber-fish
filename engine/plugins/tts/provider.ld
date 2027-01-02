/* 固定地址的只读映射与可执行映射共享同一组物理页。 */
ENTRY(provider)
SECTIONS {
  .header 0x3C700000 : AT(0) { KEEP(*(.provider)) }
  .text 0x42700040 : AT(64) {
    *(.literal .literal.* .text .text.*)
    . = ALIGN(16);
    . += 16;
  }
  .rodata 0x3C700040 + SIZEOF(.text) : AT(64 + SIZEOF(.text)) {
    *(.rodata .rodata.* .srodata .srodata.*)
    . = ALIGN(16);
  }
  .forbidden : { *(.data .data.* .bss .bss.* COMMON) }
  /DISCARD/ : { *(.comment .note* .xt.* .xtensa.* .eh_frame* .debug*) }
  ASSERT(SIZEOF(.header) == 60, "C ABI mismatch")
  ASSERT(SIZEOF(.forbidden) == 0, "mutable globals not allowed")
  ASSERT(SIZEOF(.text)+SIZEOF(.rodata)+64 <= 0x40000, "plugin too large")
}
