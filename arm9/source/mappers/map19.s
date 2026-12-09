;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper19init
	.global mapper210init
	.global exsound_state_ram
	.global exchr_ram

	.global map19_no_irq_boost
	.struct mapperData
counter:	.word 0
reg0:		.byte 0
reg1:		.byte 0
n163_addr:	.byte 0
n163_inc:	.byte 0
nt_src:		.skip 16
;@----------------------------------------------------------------------------
.section .text,"ax"
;@----------------------------------------------------------------------------
;@ Namco 129 & Namco 163
;@ Used in:
;@ Digital Devil Story: Megami Tensei II
;@ Final Lap
;@ Hydlide 3
;@ Star Wars
;@ Pac-Man Championship Edition
mapper19init:
;@----------------------------------------------------------------------------
	.word map19_8,map19_A,map19_C,map19_E

	adr r1,write0
	str_ r1,rp2A03MemWrite

	adr r1,map19_r
	str_ r1,rp2A03MemRead

	adr r0,hook
	str_ r0,scanlineHook

	stmfd sp!,{r0-r2,lr}
	mov r0,#0
	str_ r0,counter
	bl rp2A03SetIRQPin
	mov r0,#0
	ldr r1,=exsound_state_ram
	mov r2,#256/4
	bl filler

	mov r0,#0
	ldr r1,=ipc_region
	add r1,r1,#4608
	mov r2,#256/4
	bl filler
	ldr r0,=ipc_region
	add r0,r0,#4608
	mov r1,#256
	bl DC_FlushRange

	ldr r2,=NES_NTRAM
	adrl_ r1,nt_src
	str r2,[r1,#0]
	str r2,[r1,#8]
	add r2,r2,#0x400
	str r2,[r1,#4]
	str r2,[r1,#12]
	ldmfd sp!,{r0-r2,lr}

	ldr r0,=VRAM_chr		;@ Enable chr write
	ldr r1,=vram_write_tbl
	mov r2,#8
	b filler

;@----------------------------------------------------------------------------
mapper210init:
;@----------------------------------------------------------------------------
	.word map19_8,map19_A,map210_C,map19_E

	bx lr

;@----------------------------------------------------------------------------
write0:
	cmp addy,#0x4800
	blo empty_W
	and r1,addy,#0x7800
	cmp r1,#0x4800
	beq map19_w4800

	cmp r1,#0x5000
	streqb_ r0,counter+2
	moveq r0,#0
	streqb_ r0,counter
	streqb_ r0,counter+1
	beq rp2A03SetIRQPin

	cmp r1,#0x5800
	bxne lr
	strb_ r0,counter+3
	mov r0,#0
	strb_ r0,counter
	strb_ r0,counter+1
	ldr_ r1,counter
	tst r1,#0x80000000
	beq 1f
	ldr r2,=map19_no_irq_boost
	ldrb r2,[r2]
	tst r2,r2
	ldreq r2,=0x00D80000		@ Pre-advance by 3 scanlines (114*3) for Megami Tensei II etc.
	ldrne r2,=0x00480000		@ Pre-advance by ~0.63 scanlines for Rolling Thunder status bar split
	adds r1,r1,r2
	strcc_ r1,counter		@ Skip boost only if counter would immediately overflow
1:
	mov r0,#0
	b rp2A03SetIRQPin

map19_w4800:
	stmfd sp!,{r0-r3,r12,lr}
	ldrb_ r1,n163_addr
	ldr r2,=exsound_state_ram
	strb r0,[r2,r1]
	ldr r2,=ipc_region
	add r2,r2,#4608
	strb r0,[r2,r1]
	add r0,r2,r1
	bic r0,r0,#31
	mov r1,#32
	bl DC_FlushRange
	ldrb_ r1,n163_addr
	ldrb_ r2,n163_inc
	tst r2,#0x80
	addne r1,r1,#1
	andne r1,r1,#0x7F
	strneb_ r1,n163_addr
	ldmfd sp!,{r0-r3,r12,pc}

;@----------------------------------------------------------------------------
map19_r:
	cmp addy,#0x4800
	blo empty_R
	mov r0, #0

	and r1,addy,#0x7800

	cmp r1,#0x4800
	beq map19_r4800

	cmp r1,#0x5000
	ldreqb_ r0,counter+2
	bxeq lr

	cmp r1,#0x5800
	ldreqb_ r0,counter+3
	bx lr

map19_r4800:
	ldrb_ r1,n163_addr
	ldr r2,=exsound_state_ram
	ldrb r0,[r2,r1]
	ldrb_ r2,n163_inc
	tst r2,#0x80
	addne r1,r1,#1
	andne r1,r1,#0x7F
	strneb_ r1,n163_addr
	bx lr

;@----------------------------------------------------------------------------
map19_8:
;@----------------------------------------------------------------------------
	cmp r0, #0xE0
	bcc 0f
	ldr_ r1, vmemMask
	cmp r1, #0x38000
	bhi 0f				;@ Titles with >=256KB CHR-ROM (e.g., Megami Tensei II) map 0xE0-0xFF as CHR-ROM
	ldrb_ r1, reg0
	ands r1, r1, r1
	beq 1f
0:
	and r1,addy,#0x7800
	ldr r2,=writeCHRTBL
	ldr pc,[r2,r1,lsr#9]

;@----------------------------------------------------------------------------
map19_A:
;@----------------------------------------------------------------------------
	cmp r0, #0xE0
	bcc 0f
	ldr_ r1, vmemMask
	cmp r1, #0x38000
	bhi 0f				;@ Titles with >=256KB CHR-ROM (e.g., Megami Tensei II) map 0xE0-0xFF as CHR-ROM
	ldrb_ r1, reg1
	ands r1, r1, r1
	beq 1f
0:
	and r1,addy,#0x7800
	ldr r2,=writeCHRTBL
	ldr pc,[r2,r1,lsr#9]

1:
	and r1,addy,#0x7800
	mov r1, r1, lsr#11		;@ slot 0..7
	and r0, r0, #0x1F		;@ 1KB page index (0..31) within 32KB exchr_ram

	orr r2, r0, #0x8000
	adr_ r3, nesChrMap
	add r3, r3, r1, lsl#1
	strh r2, [r3]

	ldr r2,=exchr_ram
	add r0,r2,r0,lsl#10
	ldr r2,=vram_map
	str r0,[r2,r1,lsl#2]
	bx lr

;@----------------------------------------------------------------------------
map19_C:			;@ $C000/$C800/$D000/$D800: NameTable RAM/ROM mapping
;@----------------------------------------------------------------------------
	stmfd sp!,{r3-r8,addy,lr}

	mov r4, addy, lsr#11
	and r4, r4, #3			;@ r4 = slot (0..3: $2000/$2400/$2800/$2C00)

	cmp r0, #0xE0
	bcc map19_nt_chrrom

map19_nt_ciram:
	and r0, r0, #1
	ldr r3, =NES_NTRAM
	add r3, r3, r0, lsl#10
	b map19_nt_apply

map19_nt_chrrom:
	ldr_ r2, vmemMask
	and r0, r0, r2, lsr#10
	ldr_ r3, vmemBase
	add r3, r3, r0, lsl#10

map19_nt_apply:
	adrl_ r2, nt_src
	str r3, [r2, r4, lsl#2]

	ldr r2, =nes_nt0
	str r3, [r2, r4, lsl#2]
	add r2, r2, #16
	str r3, [r2, r4, lsl#2]

	ldr r2, =vram_map+8*4
	str r3, [r2, r4, lsl#2]

	;@ Select optimal NDS bg0Cnt mirroring mode from the 4 nametable slots
	adrl_ r2, nt_src
	ldr r5, [r2, #0]		;@ slot 0 ($2000)
	ldr r6, [r2, #4]		;@ slot 1 ($2400)
	ldr r7, [r2, #8]		;@ slot 2 ($2800)
	ldr r8, [r2, #12]		;@ slot 3 ($2C00)

	cmp r5, r6
	cmpeq r7, r8
	beq map19_check_1scr_or_h

	cmp r5, r7
	cmpeq r6, r8
	beq map19_mode_v

	;@ 4-screen independent mirroring (512x512)
	ldr r0, =0x1800+0xc000
	str_ r0, bg0Cnt
	ldr r2, =agb_nt_map
	ldr r1, =NDS_BG
	str r1, [r2, #0]
	add r1, r1, #0x800
	str r1, [r2, #4]
	add r1, r1, #0x800
	str r1, [r2, #8]
	add r1, r1, #0x800
	str r1, [r2, #12]
	b map19_nt_copy

map19_check_1scr_or_h:
	cmp r5, r7
	beq map19_mode_1scr

	;@ Horizontal mirroring (256x512: slot 0/1 = top, slot 2/3 = bottom)
	ldr r0, =0x1800+0x8000
	str_ r0, bg0Cnt
	ldr r2, =agb_nt_map
	ldr r1, =NDS_BG
	str r1, [r2, #0]
	str r1, [r2, #4]
	add r1, r1, #0x800
	str r1, [r2, #8]
	str r1, [r2, #12]
	b map19_nt_copy

map19_mode_v:
	;@ Vertical mirroring (512x256: slot 0/2 = left, slot 1/3 = right)
	ldr r0, =0x1800+0x4000
	str_ r0, bg0Cnt
	ldr r2, =agb_nt_map
	ldr r1, =NDS_BG
	str r1, [r2, #0]
	str r1, [r2, #8]
	add r1, r1, #0x800
	str r1, [r2, #4]
	str r1, [r2, #12]
	b map19_nt_copy

map19_mode_1scr:
	;@ Single-screen mirroring (256x256)
	ldr r0, =0x1800+0x0000
	str_ r0, bg0Cnt
	ldr r2, =agb_nt_map
	ldr r1, =NDS_BG
	str r1, [r2, #0]
	str r1, [r2, #4]
	str r1, [r2, #8]
	str r1, [r2, #12]

map19_nt_copy:
	;@ Immediately sync 1KB nametable data to the corresponding NDS_BG slot
	ldr r2, =agb_nt_map
	ldr r5, [r2, r4, lsl#2]
	mov r6, #0
nt_copy_loop:
	stmfd sp!,{r3,r5}
	mov r1, r3
	mov r2, r5
	mov addy, r6
	ldrb r0, [r1, addy]
	bl writeBG
	ldmfd sp!,{r3,r5}
	add r6, r6, #1
	cmp r6, #0x400
	bne nt_copy_loop

	ldmfd sp!,{r3-r8,addy,pc}

;@----------------------------------------------------------------------------
map19_E:
;@----------------------------------------------------------------------------
	and r1,addy,#0x7800
	cmp r1,#0x6000
	beq map19_E000
	cmp r1,#0x7000
	beq mapCD_
	cmp r1,#0x7800
	beq map19_F800
	cmp r1,#0x6800
	bxne lr

	and r1, r0, #0x40
	strb_ r1, reg0
	and r1, r0, #0x80
	strb_ r1, reg1
	b mapAB_

map19_E000:
	stmfd sp!,{r0,addy,lr}
	bl soundwrite
	ldmfd sp!,{r0,addy,lr}
	b map89_

map19_F800:
	and r1, r0, #0x7F
	strb_ r1, n163_addr
	and r1, r0, #0x80
	strb_ r1, n163_inc
	bx lr

;@----------------------------------------------------------------------------
map210_C:			;@ Enable WRAM.
;@----------------------------------------------------------------------------
	tst addy,#0x1800
	bxne lr
	tst r0,#1
	;@ Enable WRAM if set
	bx lr
;@----------------------------------------------------------------------------
hook:				;@ Counter is 15bit, enable is top bit.
;@----------------------------------------------------------------------------

	ldr_ r0,counter
	tst r0,#0x80000000			@ Enabled
	bxeq lr
	ldr r1,=0x71aaab			@ 113.66667
	adds r0,r0,r1
	bcs hook_irq
	str_ r0,counter
	bx lr

hook_irq:
	bic r0,r0,#0x80000000		@ Clear IRQ enable bit on overflow per Namco 163/129 hardware spec
	str_ r0,counter
	mov r0,#1
	b rp2A03SetIRQPin

;@----------------------------------------------------------------------------
.section .bss
.align 4
map19_no_irq_boost:
	.byte 0
	.align 4
exsound_state_ram:
	.skip 256
exchr_ram:
	.skip 0x8000
;@----------------------------------------------------------------------------
	.end
