;@----------------------------------------------------------------------------
	#include "equates.h"
;@----------------------------------------------------------------------------
	.global mapper85init
	.extern exsound_state_ram
	.extern ipc_region
	.extern DC_FlushRange
;@----------------------------------------------------------------------------
.section .text,"ax"
;@----------------------------------------------------------------------------
;@ Konami VRC7
;@ Used in:
;@ Tiny Toon Adventure 2 (J)...
;@ Lagrange Point, requires CHRRAM swappability  =)
mapper85init:
;@----------------------------------------------------------------------------
	.word write85,write85,write85,write85
	stmfd sp!,{lr}
	bl Konami_Init
	ldr r0,=write85
	ldr r1,=globals+m6502WriteTbl+16
	str r0,[r1,#0]
	str r0,[r1,#4]
	str r0,[r1,#8]
	str r0,[r1,#12]
	ldmfd sp!,{pc}

VRC7:
	tst addy,#0x20
	bne vrc7_data
	and r0,r0,#0x3F
	ldr r1,=vrc7_reg_addr
	strb r0,[r1]
	bx lr

vrc7_data:
	stmfd sp!,{r0-r4,r12,lr}
	ldr r1,=vrc7_reg_addr
	ldrb r1,[r1]
	ldr r2,=exsound_state_ram
	ldrb r4,[r2,r1]		;@ previous register value
	strb r0,[r2,r1]
	ldr r3,=ipc_region
	add r3,r3,#4608
	strb r0,[r3,r1]
	cmp r1,#0x20
	blt 1f
	cmp r1,#0x25
	bgt 1f
	tst r0,#0x10			;@ new KeyOn == 1 ?
	beq 1f
	tst r4,#0x10			;@ previous KeyOn == 0 ? (rising edge only)
	bne 1f
	add r3,r1,#0x21			;@ 0x41..0x46 rising-edge KeyOn counter
	ldrb r4,[r2,r3]
	add r4,r4,#1
	strb r4,[r2,r3]
	ldr r3,=ipc_region
	add r3,r3,#4608
	add r4,r1,#0x21
	ldrb r12,[r3,r4]
	add r12,r12,#1
	strb r12,[r3,r4]
1:
	ldr r0,=ipc_region
	add r0,r0,#4608
	mov r1,#96
	bl DC_FlushRange
	ldr r2,=exsound_state_ram
	ldrb r3,[r2,#0x40]
	add r3,r3,#1
	strb r3,[r2,#0x40]
	ldr r4,=ipc_region
	add r4,r4,#4608
	strb r3,[r4,#0x40]
	add r0,r4,#0x40
	mov r1,#32
	bl DC_FlushRange
	ldmfd sp!,{r0-r4,r12,pc}
;@----------------------------------------------------------------------------
write85:
;@----------------------------------------------------------------------------
	mov r1,addy,lsr#11
	and r1,r1,#0xE
	tst addy,#0x38
	orrne r1,r1,#1

	ldr pc,[pc,r1,lsl#2]
	nop
tbl85:	.word map89_,mapAB_,mapCD_,VRC7,chr0_,chr1_,chr2_,chr3_,chr4_,chr5_,chr6_,chr7_,mirrorKonami_,KoLatch,KoIRQEnable,KoIRQack
;@----------------------------------------------------------------------------
	.section .bss
	.align 2
vrc7_reg_addr:
	.byte 0
	.space 3
;@----------------------------------------------------------------------------
	.end
