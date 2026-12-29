/* 仅用于离线构建。将 Xtensa 相对调用与绝对地址表分开。 */
ENTRY(play)
SECTIONS
{
  . = 0x41000000;
  .text : { *(.literal .literal.*) *(.text .text.*) . = ALIGN(4); }
  . = 0x3d000000;
  .data : { *(.rodata .rodata.* .srodata.*) *(.data .data.*) . = ALIGN(4); }
  .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(4); }
  /DISCARD/ : { *(.eh_frame* .comment .xtensa.* .xt.* .note.*) }
}
