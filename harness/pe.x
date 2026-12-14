OUTPUT_FORMAT(pei-i386)
SECTIONS
{
  . = SIZEOF_HEADERS;
  . = ALIGN(__section_alignment__);
  .text __image_base__ + ( __section_alignment__ < 0x1000 ? . : __section_alignment__ ) : { *(.text) *(.text$*) }
  .data BLOCK(__section_alignment__) : { *(.data) *(.data$*) }
  .rdata BLOCK(__section_alignment__) : { *(.rdata) *(.rdata$*) *(.rodata*) }
  .bss BLOCK(__section_alignment__) : { *(.bss) *(COMMON) }
  .idata BLOCK(__section_alignment__) : { SORT(*)(.idata$2) SORT(*)(.idata$3) LONG(0) LONG(0) LONG(0) LONG(0) LONG(0) SORT(*)(.idata$4) SORT(*)(.idata$5) SORT(*)(.idata$6) SORT(*)(.idata$7) }
  /DISCARD/ : { *(.drectve) *(.debug*) *(.eh_frame) *(.llvm_addrsig) }
}
