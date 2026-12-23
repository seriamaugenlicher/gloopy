! Routines that promise more about registers than C can.
#include "registers.h"

! wait_frame for programs: it changes R1, R2, R6 and R7 only.
.section .text.wait_frame_regs,"ax"
.global wait_frame_regs
wait_frame_regs:
  mov.l .Lwait_vcount,r6
  mov.w .Lwait_mask,r1
1: mov.w @r6,r2
  tst r1,r2
  bf 1b
2: mov.w @r6,r2
  tst r1,r2
  bt 2b
  mov.l .Lwait_input,r6
  mov.l .Lwait_latch,r7
  mov.w @r6,r2
  mov.w r2,@r7
  add #2,r6
  add #2,r7
  mov.w @r6,r2
  mov.w r2,@r7
  add #2,r6
  add #2,r7
  mov.w @r6,r2
  rts
  mov.w r2,@r7
.align 2
.Lwait_vcount: .long VDP_VCOUNT
.Lwait_input: .long CONTROL_IN0
.Lwait_latch: .long WORK_RAM + 0x40
.Lwait_mask: .word 0x100

! paint_layers with its last three arguments in R1, R2 and R3.
.section .text.paint_layers_regs,"ax"
.global paint_layers_regs
paint_layers_regs:
  sts.l pr,@-r15
  mov.l r3,@-r15
  mov.l r2,@-r15
  mov.l r1,@-r15
  mov.l .Lresolve,r0
  jsr @r0
  nop
  add #12,r15
  lds.l @r15+,pr
  rts
  nop
.align 2
.Lresolve: .long _paint_layers

! blit_4_to_4bpp with its last three arguments in memory at R1.
.section .text.blit_4_to_4bpp_regs,"ax"
.global blit_4_to_4bpp_regs
blit_4_to_4bpp_regs:
  sts.l pr,@-r15
  sts.l mach,@-r15
  sts.l macl,@-r15
  mov.l @(8,r1),r0
  mov.l r0,@-r15
  mov.l @(4,r1),r0
  mov.l r0,@-r15
  mov.l @r1,r0
  mov.l r0,@-r15
  mov.l .Lblit,r0
  jsr @r0
  nop
  add #12,r15
  lds.l @r15+,macl
  lds.l @r15+,mach
  lds.l @r15+,pr
  rts
  nop
.align 2
.Lblit: .long _blit_4_to_4bpp

! extract_channel with the bias in R3.
.section .text.extract_channel_regs,"ax"
.global extract_channel_regs
extract_channel_regs:
  sts.l mach,@-r15
  sts.l macl,@-r15
  sts.l pr,@-r15
  mov.l r3,@-r15
  mov.l @(20,r15),r0
  mov.l r0,@-r15
  mov.l r3,@-r15
  mov.l .Lextract,r0
  jsr @r0
  nop
  add #8,r15
  mov.l @r15+,r3
  lds.l @r15+,pr
  lds.l @r15+,macl
  lds.l @r15+,mach
  mov #2,r4
  rts
  nop
.align 2
.Lextract: .long _extract_channel

! Add up R5 halfwords, R6 bytes apart, from R4. Games check saved data with it.
! R5 is tested after it is counted down, so 0 means 2^32.
.section .text.sum_halfwords,"ax"
.global sum_halfwords
sum_halfwords:
  mov #0,r0
! Two reads per loop, with an exit after either read for odd/even counts.
! Decrementing after each read also gives count zero its full 2^32 reads.
.Lchecksum_pair:
  mov.w @r4,r1
  add r6,r4
  extu.w r1,r1
  add r1,r0
  add #-1,r5
  tst r5,r5
  bt .Lchecksum_done
  mov.w @r4,r1
  add r6,r4
  add #-1,r5
  extu.w r1,r1
  add r1,r0
  tst r5,r5
  bf .Lchecksum_pair
.Lchecksum_done:
  rts
  nop

