! The first code to run. start_hardware does the work; what is left here is what
! C cannot do: clear the RAM that holds its own stack, and enter the cartridge
! with every register at the value programs have always started with.
#include "registers.h"

.section .text.reset,"ax"
.global reset
reset:
  mov.l .Lperiph,r0
  ldc r0,gbr
  mov.l .Lboot,r0
  jsr @r0
  nop
  ! Clear on-chip RAM with DMA channel 0. Nothing is on the stack now.
  mov.l .Ldma,r7
  mov.l .Lzeroaddr,r0
  mov.l r0,@r7
  mov.l .Loram,r0
  mov.l r0,@(4,r7)
  mov.w .Lcount,r0
  mov.w r0,@(10,r7)
  mov.l .Ldmaor,r2
  mov #1,r0
  mov.w r0,@r2
  mov.w @(14,r7),r0
  mov.w .Ldmactrl,r0
  mov.w r0,@(14,r7)
  mov.w @r2,r0
  mov #0,r0
  mov.w r0,@r2
  mov.w @(14,r7),r0
  mov #0,r0
  mov.w r0,@(14,r7)
  ! Two words of the old stack are not zero when a cartridge starts.
  mov.l .Ltail,r0
  mov.l .Ltailvalue,r1
  mov.l r1,@r0
  mov.l .Ltailword,r0
  mov.w .Lreturnword,r1
  mov.w r1,@r0
  ! Turn the print head on, as set_print_head does.
  mov.l .Lsensors,r6
  mov.l .Lhead,r7
  mov.w @r6,r2
  extu.b r2,r2
  mov.w @r7,r4
  mov #11,r0
  and r0,r4
  mov #4,r0
  or r0,r4
  mov.w .Lkey,r0
  or r4,r0
  mov.w .Lpulse,r1
  mov r2,r5
  or r1,r5
  mov.w r5,@r6
  mov.w r0,@r7
  mov.w r2,@r6
  ! Start every cartridge at the same place in the picture: line 197, right half.
  mov.l .Lvcount,r8
  mov.l .Lhcount,r10
  mov.w .Lvcvalue,r9
  mov #65,r11
2: mov.w @r8,r0
  cmp/eq r9,r0
  bt 2b
3: mov.w @r8,r0
  cmp/eq r9,r0
  bf 3b
4: mov.w @r10,r0
  tst r1,r0
  bf 4b
5: mov.w @r10,r0
  cmp/ge r11,r0
  bf 5b
  ! The registers a cartridge starts with.
  mov #0,r8
  mov #0,r9
  mov #0,r10
  mov #0,r11
  mov.l .Lstride,r12
  mov.l .Lwramend,r13
  mov #-1,r14
  mov #0,r15
  mov #0,r0
  lds r0,mach
  lds r0,macl
  mov.l .Lpr,r0
  lds r0,pr
  mov.l .Lsr,r0
  ldc r0,sr
  mov #-1,r5
  mov.l .Lmask,r3
  mov.l .Lcart,r0
  jmp @r0
  nop
.align 2
.Lperiph: .long PERIPHERALS
.Lboot: .long _start_hardware
.Loram: .long CHIP_RAM
.Ldma: .long DMA_SAR(0)
.Ldmaor: .long DMAOR
.Lzeroaddr: .long 0x600
.Lcount: .word 0x200
.Ldmactrl: .word 0x4c19
.align 2
.Ltail: .long CHIP_RAM + 0x3fc
.Ltailvalue: .long 0xffffffff
.Ltailword: .long CHIP_RAM + 0x3fa
.Lreturnword: .word 0x05b2
.Lkey: .word 0xa5a0
.Lpulse: .word 0x0100
.align 2
.Lsensors: .long PRINT_SENSORS
.Lhead: .long PRINT_HEAD_CTRL
.Lstride: .long 0x00020000
.Lwramend: .long 0x09080000
.Lpr: .long 0x000005c2
.Lsr: .long 0x000000f1
.Lmask: .long 0xffffff0f
.Lcart: .long CARTRIDGE_START
.Lvcount: .long VDP_VCOUNT
.Lhcount: .long VDP_HCOUNT
.Lvcvalue: .word 197

