;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper69init

	.struct mapperData
countdown:	.word 0
stepcycles:	.word 0		;@ Fixed-point 16.16 cycles per scanline
irqEn:		.byte 0
cmd:		.byte 0
s5b_reg:	.byte 0		;@ Selected Sunsoft 5B audio register (0..15)
s5b_trig:	.byte 0		;@ Envelope trigger counter (written on reg 13)
;@----------------------------------------------------------------------------
.section .text,"ax"
;@----------------------------------------------------------------------------
;@ Sunsoft FME-7, 5A & 5B
;@ Used in:
;@ Barcode World
;@ Batman ROTJ
;@ Gimmick
;@ Gremlins (J)
;@ Hebereke
mapper69init:
;@----------------------------------------------------------------------------
	.word write0,write1,write2,write3

	mov r1,#-1
	mov r1,r1,lsr#16
	str_ r1,countdown

	ldr_ r1,emuFlags
	tst r1,#PALTIMING
	ldrne r1,=0x006A9000		;@ PAL (~106.56 cycles/line)
	ldreq r1,=0x0071AAAB		;@ NTSC (113.66667 cycles/line)
	str_ r1,stepcycles

	adr r0,hook
	str_ r0,scanlineHook

	stmfd sp!,{r0-r2,lr}
	mov r0,#0
	ldr r1,=exsound_state_ram
	mov r2,#256/4
	bl filler

	mov r0,#0
	ldr r1,=ipc_region
	add r1,r1,#4608
	mov r2,#256/4
	bl filler

	mov r0,#0x3F
	ldr r1,=exsound_state_ram
	strb r0,[r1,#7]
	ldr r1,=ipc_region
	add r1,r1,#4608
	strb r0,[r1,#7]

	mov r0,r1
	mov r1,#32
	bl DC_FlushRange
	ldmfd sp!,{r0-r2,lr}

	bx lr
;@----------------------------------------------------------------------------
write0:		;@ $8000
;@----------------------------------------------------------------------------
	strb_ r0,cmd
	bx lr
;@----------------------------------------------------------------------------
write1:		;@ $A000
;@----------------------------------------------------------------------------
	ldrb_ r1,cmd
	movs r1,r1,lsl#29
	ldrcc r2,=writeCHRTBL
	adrcs r2,commandList
	ldr pc,[r2,r1,lsr#27]
;@----------------------------------------------------------------------------
write2:		;@ $C000-$DFFF: Sunsoft 5B audio register select
;@----------------------------------------------------------------------------
	and r0,r0,#0x0F
	strb_ r0,s5b_reg
	bx lr
;@----------------------------------------------------------------------------
write3:		;@ $E000-$FFFF: Sunsoft 5B audio register write
;@----------------------------------------------------------------------------
	stmfd sp!,{r0-r3,r12,lr}
	ldrb_ r1,s5b_reg
	and r1,r1,#0x0F
	ldr r2,=exsound_state_ram
	strb r0,[r2,r1]
	ldr r3,=ipc_region
	add r3,r3,#4608
	strb r0,[r3,r1]

	cmp r1,#13
	ldreqb_ r0,s5b_trig
	addeq r0,r0,#1
	streqb_ r0,s5b_trig
	streqb r0,[r2,#16]
	streqb r0,[r3,#16]

	mov r0,r3
	mov r1,#32
	bl DC_FlushRange
	ldmfd sp!,{r0-r3,r12,pc}
;@----------------------------------------------------------------------------
commandList:	.word mapJinx,map89_,mapAB_,mapCD_,mirrorKonami_,irqEn69,irqA69,irqB69
;@----------------------------------------------------------------------------

irqEn69:
	strb_ r0,irqEn
	mov r0,#0
	b rp2A03SetIRQPin
irqA69:
	strb_ r0,countdown+2
	bx lr
irqB69:
	strb_ r0,countdown+3
	mov r0,#0x00
	strb_ r0,countdown
	mov r0,#0x48
	strb_ r0,countdown+1
	bx lr
;@----------------------------------------------------------------------------
mapJinx:
;@----------------------------------------------------------------------------
	tst r0,#0x40
	ldreq r1,=rom_W			;@ Swap in ROM at $6000-$7FFF.
	ldrne r1,=sram_W		;@ Swap in sram at $6000-$7FFF.
	str_ r1,m6502WriteTbl+12
	beq map67_
	ldr r1,=CART_SRAM-0x6000	;@ sram at $6000.
	str_ r1,m6502MemTbl+12
	bx lr
;@----------------------------------------------------------------------------
hook:
;@----------------------------------------------------------------------------
	ldrb_ r2,irqEn
	tst r2,#0x80			;@ Timer enabled?
	bxeq lr

	ldr_ r0,countdown
	ldr_ r1,stepcycles		;@ Fixed-point 16.16 cycles per scanline.
	subs r0,r0,r1
	str_ r0,countdown
	bxpl lr

	ands r0,r2,#1			;@ IRQ enabled?
	bne rp2A03SetIRQPin
	bx lr
