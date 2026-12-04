;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper5init
	.global mmc5_exram_mode

.struct mapperData
counter:	.byte 0
enable:		.byte 0
prgSize:	.byte 0
chrSize:	.byte 0
chrBank:	.byte 0
mmc5IrqR:	.byte 0
mmc5Mul1:	.byte 0
mmc5Mul2:	.byte 0
m5mirror:	.byte 0
fillTile:	.byte 0
fillAttr:	.byte 0
pad5:		.byte 0

prgPage0:	.byte 0
prgPage1:	.byte 0
prgPage2:	.byte 0
prgPage3:	.byte 0

chrPage0:	.hword 0
chrPage1:	.hword 0
chrPage2:	.hword 0
chrPage3:	.hword 0
chrPage4:	.hword 0
chrPage5:	.hword 0
chrPage6:	.hword 0
chrPage7:	.hword 0
chrPage8:	.hword 0
chrPage9:	.hword 0
chrPage10:	.hword 0
chrPage11:	.hword 0
;@----------------------------------------------------------------------------
.section .text,"ax"
;@----------------------------------------------------------------------------
;@ MMC5
mapper5init:
;@----------------------------------------------------------------------------
	.word rom_W,rom_W,rom_W,rom_W

	ldr r1,=write0
	str_ r1,rp2A03MemWrite

	ldr r1,=mmc5_r
	str_ r1,rp2A03MemRead

	mov r0,#3
	strb_ r0,prgSize
	strb_ r0,chrSize

	mov r0,#0x7f
	strb_ r0,prgPage0
	strb_ r0,prgPage1
	strb_ r0,prgPage2
	strb_ r0,prgPage3

	ldr r0,=hook
	str_ r0,scanlineHook

	stmfd sp!,{r0-r2,lr}
	mov r0,#0
	ldr r1,=mmc5_exram_mode
	strb r0,[r1]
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
	mov r1,#32
	bl DC_FlushRange
	ldmfd sp!,{r0-r2,lr}

	bx lr
	.ltorg
;@----------------------------------------------------------------------------
BGCNT	= 0x1800	;@ Also defined in RP2C02.s
m0000_xram:
	.word BGCNT+0x0400, NES_XRAM+0x1C00,NES_XRAM+0x1C00,NES_XRAM+0x1C00,NES_XRAM+0x1C00
	.word NDS_BG+0x2000,NDS_BG+0x2000,NDS_BG+0x2000,NDS_BG+0x2000
;@----------------------------------------------------------------------------
write0:
;@-------------------------------监视 char *-----------------------------------
	cmp addy,#0x5000
	blo empty_W
	cmp addy,#0x5100
	blo map5Sound
	cmp addy,#0x5c00
	bge mmc5_c00w
	cmp addy,#0x5200
	bge mmc5_200

	ands r2,addy,#0xff
	beq _00
	cmp r2,#0x01
	beq _01
	cmp r2,#0x04
	beq _04
	cmp r2,#0x05
	beq _05
	cmp r2,#0x06
	beq _06
	cmp r2,#0x07
	beq _07
	cmp r2,#0x14
	bxlt lr			;@ Get out.
	cmp r2,#0x17
	ble _17
	cmp r2,#0x20
	bxlt lr			;@ Get out.
	cmp r2,#0x27
	ble _20
	cmp r2,#0x2b
	ble _28
	cmp r2,#0x30
	beq _30
	bx lr			;@ Get out.

_00:
	and r0,r0,#0x03
	strb_ r0,prgSize
	b mmc5Prg
_01:
	and r0,r0,#0x03
	strb_ r0,chrSize
	b mmc5ChrB		;@ Both A and B?
_04:
	and r0,r0,#0x03
	ldr r1,=mmc5_exram_mode
	strb r0,[r1]
	bx lr
m0000_fill:
	.word BGCNT+0x0400, NES_XRAM+0x1800,NES_XRAM+0x1800,NES_XRAM+0x1800,NES_XRAM+0x1800
	.word NDS_BG+0x2000,NDS_BG+0x2000,NDS_BG+0x2000,NDS_BG+0x2000

_06:
	strb_ r0,fillTile
	b updateFillNT

_07:
	and r0,r0,#3
	mov r1,#0x55
	mul r0,r1,r0
	strb_ r0,fillAttr
updateFillNT:
	stmfd sp!,{r0-r4,r12,lr}
	ldr r1,=NES_XRAM+0x1800
	ldrb_ r0,fillTile
	orr r0,r0,r0,lsl#8
	orr r0,r0,r0,lsl#16
	mov r2,#960/4
	bl filler
	ldr r1,=NES_XRAM+0x1800+960
	ldrb_ r0,fillAttr
	orr r0,r0,r0,lsl#8
	orr r0,r0,r0,lsl#16
	mov r2,#64/4
	bl filler
	ldrb_ r0,m5mirror
	cmp r0,#0xFF
	bne 1f
	ldr r0,=m0000_fill
	bl setNameTables
1:
	ldmfd sp!,{r0-r4,r12,pc}

_05:
	strb_ r0,m5mirror
	cmp r0,#0xFF
	ldreq r0,=m0000_fill
	beq setNameTables
	cmp r0,#0x55
	beq mirror5_1
	cmp r0,#0
	beq mirror5_1
	cmp r0, #0xaa
	ldreq r0,=m0000_xram
	beq setNameTables
	cmp r0,#0xE4
	beq mirror4_
	eor r1,r0,r0,lsr#4
	ands r0,r1,#0x0C
	b mirror2V_
@	b mirrorKonami_


mirror5_1:
	cmp r0,#0
	b mirror1_

_14:
_15:
_16:
_17:
	sub r2,r2,#0x14
	adrl_ r1,prgPage0
	strb r0,[r1,r2]
mmc5Prg:
	ldrb_ r1,prgSize
	cmp r1,#0x00
	bne not0
	ldrb_ r0,prgPage1
	mov r0,r0,lsr#2
	b map89ABCDEF_
not0:
	str lr,[sp,#-4]!
	cmp r1,#0x01
	bne not1
	ldrb_ r0,prgPage1
	mov r0,r0,lsr#1
	bl map89AB_
	ldrb_ r0,prgPage3
	mov r0,r0,lsr#1
	ldr lr,[sp],#4
	b mapCDEF_
not1:
	cmp r1,#0x02
	bne not2
	ldrb_ r0,prgPage1
	mov r0,r0,lsr#1
	bl map89AB_
	ldrb_ r0,prgPage2
	bl mapCD_
	ldrb_ r0,prgPage3
	ldr lr,[sp],#4
	b mapEF_
not2:
	ldrb_ r0,prgPage0
	bl map89_
	ldrb_ r0,prgPage1
	bl mapAB_
	ldrb_ r0,prgPage2
	bl mapCD_
	ldrb_ r0,prgPage3
	ldr lr,[sp],#4
	b mapEF_

_20:				;@ For sprites.
_21:
_22:
_23:
_24:
_25:
_26:
_27:
	ldrb_ r1,chrBank
	orr r0, r0, r1, lsl#8
	adrl_ r1,chrPage0
	sub r2,r2,#0x20
	add r1, r1, r2, lsl#1
	strh r0, [r1]
mmc5ChrA:
	str lr,[sp,#-4]!
	ldrb_ r1,chrSize
	cmp r1,#0x00
	bne notCh0
	ldrh_ r0,chrPage7
	mov r0,r0,lsr#3
	bl chr01234567_
	ldmfd sp!,{pc}
notCh0:
	cmp r1,#0x01
	bne notCh1
	ldrh_ r0,chrPage3
	mov r0,r0,lsr#2
	bl chr0123_
	ldrh_ r0,chrPage7
	mov r0,r0,lsr#2
	bl chr4567_
	ldmfd sp!,{pc}
notCh1:
	cmp r1,#0x02
	bne notCh2
	ldrh_ r0,chrPage1
	mov r0,r0,lsr#1
	bl chr01_
	ldrh_ r0,chrPage3
	mov r0,r0,lsr#1
	bl chr23_
	ldrh_ r0,chrPage5
	mov r0,r0,lsr#1
	bl chr45_
	ldrh_ r0,chrPage7
	mov r0,r0,lsr#1
	bl chr67_
	ldmfd sp!,{pc}
notCh2:
	ldrh_ r0,chrPage0
	bl chr0_
	ldrh_ r0,chrPage1
	bl chr1_
	ldrh_ r0,chrPage2
	bl chr2_
	ldrh_ r0,chrPage3
	bl chr3_
	ldrh_ r0,chrPage4
	bl chr4_
	ldrh_ r0,chrPage5
	bl chr5_
	ldrh_ r0,chrPage6
	bl chr6_
	ldrh_ r0,chrPage7
	bl chr7_
	ldmfd sp!,{pc}
_30:
	and r0, r0, #3
	strb_ r0, chrBank
	bx lr
_28:				;@ For background ($5128-$512B).
_29:
_2a:
_2b:
	ldrb_ r1,chrBank
	orr r0, r0, r1, lsl#8
	adrl_ r1,chrPage0
	sub r2,r2,#0x20
	add r1, r1, r2, lsl#1
	strh r0,[r1]
mmc5ChrB:
	ldr r0,=mmc5_exram_mode
	ldrb r0,[r0]
	cmp r0,#1
	bxeq lr
	str lr,[sp,#-4]!
	ldrb_ r1,chrSize
	cmp r1,#0x00
	bne notChB0
	ldrh_ r0,chrPage11
	mov r0,r0,lsr#3
	bl chr0123_
	ldmfd sp!,{pc}
notChB0:
	cmp r1,#0x01
	bne notChB1
	ldrh_ r0,chrPage11
	mov r0,r0,lsr#2
	bl chr0123_
	ldmfd sp!,{pc}
notChB1:
	cmp r1,#0x02
	bne notChB2
	ldrh_ r0,chrPage9
	mov r0,r0,lsr#1
	bl chr01_
	ldrh_ r0,chrPage11
	mov r0,r0,lsr#1
	bl chr23_
	ldmfd sp!,{pc}
notChB2:
	ldrh_ r0,chrPage8
	bl chr0_
	ldrh_ r0,chrPage9
	bl chr1_
	ldrh_ r0,chrPage10
	bl chr2_
	ldrh_ r0,chrPage11
	bl chr3_
	ldmfd sp!,{pc}

map5Sound:
	and r1,addy,#0xff
	cmp r1,#0x16
	bxcs lr
	stmfd sp!,{r0-r3,r12,lr}
	ldr r2,=exsound_state_ram
	strb r0,[r2,r1]
	ldr r3,=ipc_region
	add r3,r3,#4608
	strb r0,[r3,r1]

	cmp r1,#0x03
	ldreqb r0,[r2,#0x16]
	addeq r0,r0,#1
	streqb r0,[r2,#0x16]
	streqb r0,[r3,#0x16]

	cmp r1,#0x07
	ldreqb r0,[r2,#0x17]
	addeq r0,r0,#1
	streqb r0,[r2,#0x17]
	streqb r0,[r3,#0x17]

	cmp r1,#0x15
	ldreqb r0,[r2,#0x18]
	addeq r0,r0,#1
	streqb r0,[r2,#0x18]
	streqb r0,[r3,#0x18]

	mov r0,r3
	mov r1,#32
	bl DC_FlushRange
	ldmfd sp!,{r0-r3,r12,pc}
;@----------------------------------------------------------------------------
mmc5_200:
	and r2,addy,#0xff
	cmp r2,#0x03
	streqb_ r0,counter
	bxeq lr

	cmp r2,#0x04
	beq setEnIrq

	cmp r2,#0x05
	streqb_ r0,mmc5Mul1
	bxeq lr

	cmp r2,#0x06
	streqb_ r0,mmc5Mul2
	bx lr

setEnIrq:
	and r0,r0,#0x80
	strb_ r0,enable
	ldrb_ r1,mmc5IrqR
	and r0,r0,r1
	b rp2A03SetIRQPin
;@----------------------------------------------------------------------------
mmc5_c00w:
	ldr r1, =NES_XRAM - 0x4000
	strb r0, [r1, addy]
	ldrb_ r1, m5mirror
	cmp r1, #0xAA
	bxne lr
	ldr r1, =NES_XRAM + 0x1C00
	ldr r2, =NDS_BG+0x2000
	b writeBG
;@----------------------------------------------------------------------------
;@ never reach here, the NES_XRAM is read from m6502MemTbl
mmc5_c00r:
	ldr r1, =NES_XRAM - 0x4000
	ldrb r0, [r1, addy]
	bx lr

;@----------------------------------------------------------------------------
mmc5_r:		@5204,5205,5206
	cmp addy,#0x5200
	blo empty_R
	cmp addy,#0x5C00
	bge mmc5_c00r
	and r2,addy,#0xff
	cmp r2,#0x04
	beq MMC5IRQR
	cmp r2,#0x05
	beq MMC5MulA
	cmp r2,#0x06
	beq MMC5MulB

	mov r0,#0xff
	bx lr

MMC5IRQR:
	stmfd sp!,{lr}
	mov r0,#0
	bl rp2A03SetIRQPin
	ldmfd sp!,{lr}
	ldrb_ r0,mmc5IrqR
	and r1,r0,#0x40
	strb_ r1,mmc5IrqR
	bx lr

MMC5MulA:
	ldrb_ r1,mmc5Mul1
	ldrb_ r2,mmc5Mul2
	mul r0,r1,r2
	and r0,r0,#0xff
	bx lr
MMC5MulB:
	ldrb_ r1,mmc5Mul1
	ldrb_ r2,mmc5Mul2
	mul r0,r1,r2
	mov r0,r0,lsr#8
	bx lr

;@----------------------------------------------------------------------------
hook:
;@----------------------------------------------------------------------------
	ldrb_ r2,counter
	ldr_ r1,scanline
	ldrb_ r0,mmc5IrqR
	cmp r1,#0
	orreq r0,#0x40
	beq h1

	cmp r1,#240
	biceq r0,r0,#0xC0
	beq h1

	cmp r1,r2
	orreq r0,r0,#0x80
	strb_ r0,mmc5IrqR

	ldrb_ r2,enable
	ands r0,r0,r2
	bne rp2A03SetIRQPin
	bx lr
h1:
	strb_ r0,mmc5IrqR
	ldrb_ r1,enable
	ands r0,r0,r1
	beq rp2A03SetIRQPin
	bx lr
;@----------------------------------------------------------------------------

	.section .bss
	.align 2
mmc5_exram_mode:
	.byte 0
	.align 2
