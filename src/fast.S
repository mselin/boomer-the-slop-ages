| The inner loops and the interrupt entries, by hand.
| C calling convention of m68k gcc: arguments on the stack, d0-d1/a0-a1 free.
	.text

| void draw_wall_col(u8 *dst, const u8 *texcol, u16 height)
| One column of the view: sky, a texture column scaled to height, floor.
| The view is stored row after row, so a column steps 80 bytes.
	.globl draw_wall_col
draw_wall_col:
	movem.l	%d2-%d7,-(%sp)
	move.l	32(%sp),%a0
	move.l	36(%sp),%d4
	cmp.w	#511,%d4
	bls.s	1f
	move.w	#511,%d4
1:	move.w	%d4,%d0
	lsl.w	#2,%d0
	lea	steptab,%a1
	move.l	(%a1,%d0.w),%d2		| texels per pixel, 16.16
	move.l	28(%sp),%a1
	moveq	#48,%d5
	sub.w	%d4,%d5
	bmi.s	tall
	lsr.w	#1,%d5			| rows of sky
	moveq	#48,%d7
	sub.w	%d4,%d7
	sub.w	%d5,%d7			| rows of floor
	move.w	%d4,%d6
	moveq	#0,%d0
	moveq	#0,%d1
	bra.s	3f
2:	clr.b	(%a1)
	lea	80(%a1),%a1
3:	dbra	%d5,2b
wall:	move.l	%d2,%d3
	swap	%d3
	bra.s	5f
4:	move.b	(%a0,%d0.w),(%a1)
	lea	80(%a1),%a1
	add.w	%d2,%d1
	addx.w	%d3,%d0
5:	dbra	%d6,4b
	bra.s	7f
6:	clr.b	(%a1)
	lea	80(%a1),%a1
7:	dbra	%d7,6b
	movem.l	(%sp)+,%d2-%d7
	rts
tall:	move.l	%d2,%d0			| start 24 pixels above the middle texel
	lsl.l	#3,%d0
	move.l	%d0,%d1
	add.l	%d0,%d0
	add.l	%d1,%d0
	neg.l	%d0
	add.l	#0x100000,%d0
	move.w	%d0,%d1
	swap	%d0
	moveq	#0,%d7
	moveq	#48,%d6
	bra.s	wall

| void draw_spr_col(u8 *dst, const u8 *sprcol, u32 v, u32 step, u16 count)
| A scaled column where colour 0 is a hole.
	.globl draw_spr_col
draw_spr_col:
	movem.l	%d2-%d5,-(%sp)
	move.l	20(%sp),%a1
	move.l	24(%sp),%a0
	move.l	28(%sp),%d0
	move.l	32(%sp),%d2
	move.l	36(%sp),%d4
	move.w	%d0,%d1
	swap	%d0
	move.l	%d2,%d3
	swap	%d3
	bra.s	3f
1:	move.b	(%a0,%d0.w),%d5
	beq.s	2f
	move.b	%d5,(%a1)
2:	lea	80(%a1),%a1
	add.w	%d2,%d1
	addx.w	%d3,%d0
3:	dbra	%d4,1b
	movem.l	(%sp)+,%d2-%d5
	rts

| void c2p(const u8 *chunky, u8 *planes, const u8 *table)
| 80x48 one-byte pixels, row after row, into four bitplanes of 40x48 bytes.
| Two neighbours read as one word are the index: table[left<<8 | plane<<4 | right].
	.globl c2p
c2p:
	movem.l	%d7/%a2-%a6,-(%sp)
	move.l	28(%sp),%a1
	move.l	32(%sp),%a3
	move.l	36(%sp),%a2
	lea	1920(%a3),%a4
	lea	1920(%a4),%a5
	lea	1920(%a5),%a6
	move.w	#239,%d7
1:
	.rept	8
	move.w	(%a1)+,%d0
	move.b	(%a2,%d0.w),(%a3)+
	move.b	16(%a2,%d0.w),(%a4)+
	move.b	32(%a2,%d0.w),(%a5)+
	move.b	48(%a2,%d0.w),(%a6)+
	.endr
	dbra	%d7,1b
	movem.l	(%sp)+,%d7/%a2-%a6
	rts

| interrupt entries: level 3 is the vertical blank, level 2 the keyboard
	.globl irq_vbl, irq_kbd
irq_vbl:
	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	jsr	vbl_handler
	move.w	#0x0020,0xdff09c
	move.w	#0x0020,0xdff09c
	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rte
irq_kbd:
	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	jsr	kbd_handler
	move.w	#0x0008,0xdff09c
	move.w	#0x0008,0xdff09c
	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rte

| u32 __mulsi3(u32 a, u32 b): the 32 bit multiply the 68000 lacks
    .globl __mulsi3
__mulsi3:
    move.w  4(%sp),%d0
    mulu.w  10(%sp),%d0
    move.w  6(%sp),%d1
    mulu.w  8(%sp),%d1
    add.w   %d1,%d0
    swap    %d0
    clr.w   %d0
    move.w  6(%sp),%d1
    mulu.w  10(%sp),%d1
    add.l   %d1,%d0
    rts
