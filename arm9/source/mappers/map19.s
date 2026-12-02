;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper19init
	.global mapper210init

	.struct mapperData
counter:	.word 0
reg0:		.byte 0
reg1:		.byte 0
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

	;@ Namco 163 は 4画面独立ネームテーブル配置を使用する
	stmfd sp!,{r0-r2,lr}
	ldr r0,=0x1800+0xc000
	str_ r0,bg0Cnt
	ldr r1,=agb_nt_map
	ldr r2,=NDS_BG
	str r2,[r1],#4
	add r2,r2,#0x800
	str r2,[r1],#4
	add r2,r2,#0x800
	str r2,[r1],#4
	add r2,r2,#0x800
	str r2,[r1]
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
	beq soundwrite

	cmp r1,#0x5000
	streqb_ r0,counter+2
	moveq r0,#0
	beq rp2A03SetIRQPin

	cmp r1,#0x5800
	bxne lr
	strb_ r0,counter+3
	mov r0,#0
	b rp2A03SetIRQPin
;@----------------------------------------------------------------------------
map19_r:
	cmp addy,#0x4800
	blo empty_R
	mov r0, #0

	and r1,addy,#0x7800

	cmp r1,#0x5000
	ldreqb_ r0,counter+2
	bxeq lr

	cmp r1,#0x5800
	ldreqb_ r0,counter+3
	biceq r0, r0, #0x80
	bx lr

;@----------------------------------------------------------------------------
map19_8:
;@----------------------------------------------------------------------------
	cmp r0, #0xE0
	bcc 0f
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
	and r0, r0, #0x07		;@ 8KB CHR-RAM (CART_VRAM) の 1KB ページ 0..7
	ldr r2,=CART_VRAM
	add r0,r2,r0,lsl#10
	ldr r2,=vram_map
	str r0,[r2,r1,lsl#2]
	bx lr

;@----------------------------------------------------------------------------
map19_C:			;@ $C000/$C800/$D000/$D800: NameTable RAM/ROM mapping
;@----------------------------------------------------------------------------
	stmfd sp!,{r3-r6,addy,lr}

	;@ 4画面独立ネームテーブル構成を維持
	ldr r2,=0x1800+0xc000
	str_ r2,bg0Cnt
	ldr r2,=agb_nt_map
	ldr r3,=NDS_BG
	str r3,[r2,#0]
	add r4,r3,#0x800
	str r4,[r2,#4]
	add r4,r3,#0x1000
	str r4,[r2,#8]
	add r4,r3,#0x1800
	str r4,[r2,#12]

	mov r4, addy, lsr#11
	and r4, r4, #3			;@ r4 = slot (0..3: $2000/$2400/$2800/$2C00)

	cmp r0, #0xE0
	bcc map19_nt_chrrom

map19_nt_ciram:
	;@ r0 >= 0xE0: 内蔵CIRAM (NES_NTRAM + 0x000 or 0x400)
	and r0, r0, #1
	ldr r3, =NES_NTRAM
	add r3, r3, r0, lsl#10		;@ r3 = ソース1KBアドレス
	b map19_nt_apply

map19_nt_chrrom:
	;@ r0 < 0xE0: CHR-ROM 1KB ページ r0 をネームテーブルへ割り当て
	ldr_ r2, vmemMask
	and r0, r0, r2, lsr#10
	ldr_ r3, vmemBase
	add r3, r3, r0, lsl#10		;@ r3 = ソースCHR-ROM 1KBアドレス

map19_nt_apply:
	;@ nes_nt0[slot] (およびミラー nes_nt0[slot+4]) と vram_map[8+slot] を更新
	ldr r2, =nes_nt0
	str r3, [r2, r4, lsl#2]
	add r2, r2, #16
	str r3, [r2, r4, lsl#2]

	ldr r2, =vram_map+8*4
	str r3, [r2, r4, lsl#2]

	;@ 割り当てた 1KB ネームテーブル＋属性を NDS_BG + slot*0x800 へ即時反映
	ldr r5, =NDS_BG
	add r5, r5, r4, lsl#11		;@ r5 = 書き込み先 NDS_BG スロット
	mov r6, #0
nt_copy_loop:
	mov r1, r3
	mov r2, r5
	mov addy, r6
	ldrb r0, [r1, addy]
	bl writeBG
	add r6, r6, #1
	cmp r6, #0x400
	bne nt_copy_loop

	ldmfd sp!,{r3-r6,addy,pc}

;@----------------------------------------------------------------------------
map19_E:
;@----------------------------------------------------------------------------
	and r1,addy,#0x7800
	cmp r1,#0x6000
	beq map19_E000
	cmp r1,#0x7000
	beq mapCD_
	cmp r1,#0x7800
	beq soundwrite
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
@	adds r0,r0,#0x71aaab		@ 113.66667
	adds r0,r0,#0x720000
	str_ r0,counter
	bxcc lr

	mov r0,#1
	b rp2A03SetIRQPin
