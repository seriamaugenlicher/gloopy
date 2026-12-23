! The print entry point, and the print head's idle state.
!
! There is no driver for the print head here. An emulator prints by taking over
! at 0x6d4: a print that worked goes on at the nop there, a refused one returns
! to 0xfd2 with its status in R0 (see entries.py). Status 0 is a success and 3 is
! a print that the player cancelled.
#include "registers.h"

! Copy bit 0 of R4 to the enable bit of the print head control, inside a pulse on
! bit 8 of the sensor register.
.section .text.set_print_head,"ax"
.global set_print_head
set_print_head:
  mov.l .Lhsensor,r6
  mov.l .Lhhead,r7
  mov.w @r6,r2
  extu.b r2,r2
  mov.w @r7,r0
  mov #11,r1
  and r1,r0
  mov #1,r1
  and r1,r4
  shll2 r4
  or r0,r4
  mov.w .Lhpulse,r1
  mov r2,r0
  or r1,r0
  mov.w r0,@r6
  mov.w .Lhkey,r0
  or r4,r0
  mov.w r0,@r7
  rts
  mov.w r2,@r6
.align 2
.Lhsensor: .long PRINT_SENSORS
.Lhhead: .long PRINT_HEAD_CTRL
.Lhpulse: .word 0x100
.Lhkey: .word 0xa5a0

! The end of a DMA transfer to the print head: stop the channel.
.section .text.print_dma_done_irq,"ax"
.global print_dma_done_irq
print_dma_done_irq:
  mov.l r0,@-r15
  mov.l r1,@-r15
  mov.l r2,@-r15
  mov.l .Lprinter_chcr,r1
  mov.w @r1,r0
  mov #-4,r2
  and r2,r0
  mov.w r0,@r1
  mov.l @r15+,r2
  mov.l @r15+,r1
  mov.l @r15+,r0
  rte
  nop
.align 2
.Lprinter_chcr: .long DMA_CHCR(0)

! Clear the cancel flag and note which controller can cancel: 1 for a pad, 0 for
! a mouse. A value of 0xff there is left alone.
.section .text.print_entry,"ax"
.global print_entry
print_entry:
  mov.l r1,@-r15
  mov.l r2,@-r15
  mov.l .Lprint_cancel,r1
  mov #0,r0
  mov.b r0,@r1
  mov.l .Lprint_input,r2
  mov.w @r2,r0
  tst #0x80,r0
  movt r2
  mov.b @(1,r1),r0
  cmp/eq #-1,r0
  bt 1f
  mov r2,r0
  mov.b r0,@(1,r1)
1: mov.l @r15+,r2
  mov.l @r15+,r1
  mov.l .Lprint_success,r0
  jmp @r0
  nop
.align 2
.Lprint_cancel: .long WORK_RAM
.Lprint_input: .long CONTROL_IN0
.Lprint_success: .long 0x00000fd0

! The size at R6 is two halfwords, rows first. If the rows need more than 8 bits,
! 0x55nn becomes nn and anything else 224. A success turns into status 3 if the
! cancel flag was set.
.section .text.print_return,"ax"
.global print_return
print_return:
  mov.l r1,@-r15
  mov.l r2,@-r15
  mov.l @r6,r1
  mov r1,r2
  shlr16 r2
  shlr8 r2
  tst r2,r2
  bt 3f
  mov #85,r0
  cmp/eq r0,r2
  bf 1f
  mov.l 4f,r2
  and r2,r1
  bra 2f
  nop
1: extu.w r1,r1
  mov.l 5f,r2
  or r2,r1
2: mov.l r1,@r6
3: tst r4,r4
  bf 6f
  mov.l 7f,r1
  mov.b @r1,r0
  tst r0,r0
  bt 6f
  mov #3,r4
6: mov.l @r15+,r2
  mov.l @r15+,r1
  rts
  mov r4,r0
.align 2
4: .long 0x00ffffff
5: .long 0x00e00000
7: .long WORK_RAM

