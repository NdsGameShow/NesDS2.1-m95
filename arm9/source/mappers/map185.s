;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper185init

;@----------------------------------------------------------------------------
.section .text,"ax"
;@----------------------------------------------------------------------------
mapper185init:
;@----------------------------------------------------------------------------
	.word write185,write185,write185,write185

	stmfd sp!,{r0-r2,lr}
	ldr r0,=0xFFFFFFFF
	ldr r1,=dummy_chr_1k
	mov r2,#0x400/4
	bl filler

	mov r0,#0
	bl chr01234567_
	ldmfd sp!,{r0-r2,pc}

;@----------------------------------------------------------------------------
write185:		;@ $8000-$FFFF write
;@----------------------------------------------------------------------------
	;@ Copy-protection check:
	;@ Enable CHR-ROM when (data & 0x03) != 0 and data != 0x13
	cmp r0,#0x13
	beq chr_disable
	tst r0,#0x03
	beq chr_disable

chr_enable:
	mov r0,#0
	b chr01234567_

chr_disable:
	;@ Point all vram_map[0..7] ($0000-$1FFF) entries to dummy_chr_1k (0xFF)
	ldr r1,=dummy_chr_1k
	ldr r2,=vram_map
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2],#4
	str r1,[r2]
	bx lr

;@----------------------------------------------------------------------------
.section .bss
.align 4
dummy_chr_1k:
	.skip 0x400
;@----------------------------------------------------------------------------
	.end
