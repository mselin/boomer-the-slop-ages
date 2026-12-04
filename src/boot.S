| Boot block: loads the image that follows it and starts it.
	.text
start:
	.ascii "DOS"
	.byte 0
	.long 0			| checksum (patched)
	.long 880
entry:	| a1 = trackdisk IORequest, a6 = ExecBase
	move.l	%a1,%a5
	move.l	total(%pc),%d0
	move.l	#0x10002,%d1		| MEMF_CHIP | MEMF_CLEAR
	jsr	-198(%a6)		| AllocMem
	tst.l	%d0
	beq.s	fail
	move.l	%d0,%a4
	move.l	%a5,%a1
	move.w	#2,28(%a1)		| CMD_READ
	move.l	loadlen(%pc),36(%a1)	| io_Length
	move.l	%a4,40(%a1)		| io_Data
	move.l	#1024,44(%a1)		| io_Offset
	jsr	-456(%a6)		| DoIO
	move.l	%a5,%a1
	move.w	#9,28(%a1)		| TD_MOTOR
	clr.l	36(%a1)
	jsr	-456(%a6)
	| relocate
	move.l	%a4,%d1
	move.l	%a4,%a0
	add.l	relocs(%pc),%a0
	move.l	nrel(%pc),%d0
	beq.s	2f
1:	move.l	(%a0)+,%a1
	add.l	%d1,(%a1,%d1.l)
	subq.l	#1,%d0
	bne.s	1b
2:	| clear the reloc table / bss
	move.l	%a4,%a0
	add.l	relocs(%pc),%a0
	move.l	nrel(%pc),%d0
	beq.s	4f
3:	clr.l	(%a0)+
	subq.l	#1,%d0
	bne.s	3b
4:	jmp	(%a4)
fail:	moveq	#-1,%d0
	rts
	.balign 4
	.globl params
params:
total:	.long 0		| bytes to allocate
loadlen:.long 0		| bytes to read (multiple of 512)
relocs:	.long 0		| offset of the relocation table
nrel:	.long 0
