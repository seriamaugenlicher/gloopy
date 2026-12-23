! The printer's motor, sensors and temperature.
!
! Work RAM from 0x09000000: +0 set to 1 to cancel, +1 is 1 for a pad,
! +0x2a steps left, +0x2c and +0x2e ticks since they were last cleared, +0x30
! direction, +0x31 motor phase, +0x32 nonzero to count steps, +0x33 to +0x35
! three filtered sensors, +0x36 to +0x38 their change counters.
!
! Timer 2 samples the sensors and timer 3 steps the motor. The start and stop
! routines use only R0 (and R3), and leave the flags alone.
#include "registers.h"

! Sample the sensors every 4000 counts, the first time after 100.
.section .text.start_sensor_timer,"ax"
.global start_sensor_timer
start_sensor_timer:
  mov.b @(IO(TSR2),gbr),r0
  mov #-8,r0
  mov.b r0,@(IO(TSR2),gbr)
  mov.w 1f,r0
  mov.w r0,@(IO(GRA2),gbr)
  mov.w 2f,r0
  mov.w r0,@(IO(TCNT2),gbr)
  mov #-7,r0
  mov.b r0,@(IO(TIER2),gbr)
  mov.b @(IO(TSTR),gbr),r0
  or #0xe4,r0
  mov.b r0,@(IO(TSTR),gbr)
  rts
  mov #0,r0
.align 1
1: .word 4000
2: .word 3900

! Step the motor in direction R4 (1 or -1). R5 is 0 to run until stopped.
.section .text.start_motor_timer,"ax"
.global start_motor_timer
start_motor_timer:
  mov.l 1f,r3
  mov.b r4,@r3
  add #2,r3
  mov.b r5,@r3
  mov.w 2f,r0
  mov.w r0,@(IO(GRB3),gbr)
  mov.b @(IO(TSR3),gbr),r0
  mov #-8,r0
  mov.b r0,@(IO(TSR3),gbr)
  mov #-6,r0
  mov.b r0,@(IO(TIER3),gbr)
  mov.b @(IO(TSTR),gbr),r0
  or #0xe8,r0
  mov.b r0,@(IO(TSTR),gbr)
  rts
  mov #0,r0
.align 2
1: .long WORK_RAM + 0x30
2: .word 16000

! Stop a timer and its interrupts.
.macro timer_stop name,mask,tier
.section .text.\name,"ax"
.global \name
\name:
  mov.b @(IO(TSTR),gbr),r0
  and #\mask,r0
  mov.b r0,@(IO(TSTR),gbr)
  mov #-8,r0
  mov.b r0,@(\tier,gbr)
  rts
  extu.b r0,r0
.endm
timer_stop stop_motor_timer,0xf7,IO(TIER3)
timer_stop stop_sensor_timer,0xfb,IO(TIER2)

! Move R4 steps in direction R5 and wait, keeping the watchdog quiet.
.section .text.move_motor,"ax"
.global move_motor
move_motor:
  sts.l pr,@-r15
  mov.l r4,@-r15
  mov.l r5,@-r15
  mov.l .Lmove_count,r3
  mov.w r4,@r3
  mov r5,r4
  mov #1,r5
  mov.l .Lmove_start,r0
  jsr @r0
  nop
  mov.l .Lmove_count,r3
1: mov.w @r3,r0
  cmp/pl r0
  bf 2f
  mov.w .Lmove_watchdog,r0
  mov.w r0,@(IO(WATCHDOG),gbr)
  bra 1b
  nop
2: mov.l .Lmove_stop,r0
  jsr @r0
  nop
  mov.l @r15+,r5
  mov.l @r15+,r4
  lds.l @r15+,pr
  rts
  nop
.align 2
.Lmove_count: .long WORK_RAM + 0x2a
.Lmove_start: .long start_motor_timer
.Lmove_stop: .long stop_motor_timer
.Lmove_watchdog: .word 0x5a00

! The average of 16 readings of the head's temperature, as R0 = R4 = 0 below 580,
! 1 from 580, or 2 (too hot to print) from 670.
.section .text.head_temperature_class,"ax"
.global head_temperature_class
head_temperature_class:
  stc.l gbr,@-r15
  stc.l sr,@-r15
  mov.l r1,@-r15
  mov.l r6,@-r15
  mov.l r7,@-r15
  mov.l .Ltemp_periph,r0
  ldc r0,gbr
  mov.b @(IO(TSTR),gbr),r0
  and #0xf7,r0
  mov.b r0,@(IO(TSTR),gbr)
  mov #0xc1,r0
  mov.b r0,@(IO(TCR3),gbr)
  mov.l .Ltemp_adc,r2
  mov #0xc0,r0
  extu.b r0,r0
  mov.w r0,@r2
  mov.l .Ltemp_trigger,r1
  mov #0,r6
  mov #16,r7
1: mov #2,r0
  mov.w r0,@r1
  mov.w .Ltemp_interval,r0
  mov.w r0,@(IO(GRB3),gbr)
  mov.b @(IO(TSR3),gbr),r0
  mov #-8,r0
  mov.b r0,@(IO(TSR3),gbr)
  mov #0,r0
  mov.w r0,@(IO(TCNT3),gbr)
  mov.b @(IO(TSTR),gbr),r0
  or #0xe8,r0
  mov.b r0,@(IO(TSTR),gbr)
2: mov.b @(IO(TSR3),gbr),r0
  tst #2,r0
  bt 2b
  mov.b @(IO(TSTR),gbr),r0
  and #0xf7,r0
  mov.b r0,@(IO(TSTR),gbr)
  mov #-8,r0
  mov.b r0,@(IO(TSR3),gbr)
  mov.w .Ltemp_watchdog,r0
  mov.w r0,@(IO(WATCHDOG),gbr)
  mov.w @r2,r0
  extu.w r0,r0
  shlr2 r0
  shlr2 r0
  shlr2 r0
  add r0,r6
  add #-1,r7
  tst r7,r7
  bf 1b
  shlr2 r6
  shlr2 r6
  mov r6,r2
  mov.w .Ltemp_high,r3
  cmp/hs r3,r2
  bt 3f
  mov.w .Ltemp_low,r2
  cmp/hs r2,r6
  bt 4f
  bra 5f
  mov #0,r4
3: bra 5f
  mov #2,r4
4: mov #1,r4
5: mov #2,r5
  mov.l @r15+,r7
  mov.l @r15+,r6
  mov.l @r15+,r1
  ldc.l @r15+,sr
  ldc.l @r15+,gbr
  cmp/pl r4
  rts
  mov r4,r0
.align 2
.Ltemp_periph: .long PERIPHERALS
.Ltemp_adc: .long ANALOG_IN
.Ltemp_trigger: .long VDP_TRIGGER
.Ltemp_interval: .word 4000
.Ltemp_watchdog: .word 0x5a00
.Ltemp_high: .word 670
.Ltemp_low: .word 580

! Timer 2: a sensor has changed once 12 samples in a row say so.
.section .text.sensor_sample_irq,"ax"
.global sensor_sample_irq
sensor_sample_irq:
  mov.l r0,@-r15
  mov.l r1,@-r15
  mov.l r2,@-r15
  mov.l r3,@-r15
  mov.l r4,@-r15
  mov.l r5,@-r15
  mov.l r6,@-r15
  mov.l r7,@-r15
  mov.l r8,@-r15
  mov.l r9,@-r15
  mov.l r10,@-r15
  mov.l r11,@-r15
  mov.l r12,@-r15
  mov.l r13,@-r15
  mov.l .Lsensor_status,r1
  mov.b @r1,r0
  mov #-8,r0
  mov.b r0,@r1
  mov.l .Lsensor_trigger,r1
  mov #4,r0
  mov.w r0,@r1
  mov.l .Lsensor_port,r7
  mov.l .Lsensor_state,r1
  mov r1,r2
  add #3,r2
  mov #2,r3
  mov #3,r8
  mov #12,r6
1: mov.w @r7,r0
  and r3,r0
  mov.b @r1,r4
  extu.b r4,r4
  cmp/eq r4,r0
  bt 3f
  mov.b @r2,r5
  add #1,r5
  extu.b r5,r5
  cmp/eq r6,r5
  bf 2f
  mov.b r0,@r1
  bra 3f
  nop
2: bra 4f
  mov.b r5,@r2
3: mov #0,r5
  mov.b r5,@r2
4: add #1,r1
  add #1,r2
  shll r3
  add #-1,r8
  tst r8,r8
  bf 1b
  mov.l @r15+,r13
  mov.l @r15+,r12
  mov.l @r15+,r11
  mov.l @r15+,r10
  mov.l @r15+,r9
  mov.l @r15+,r8
  mov.l @r15+,r7
  mov.l @r15+,r6
  mov.l @r15+,r5
  mov.l @r15+,r4
  mov.l @r15+,r3
  mov.l @r15+,r2
  mov.l @r15+,r1
  mov.l @r15+,r0
  rte
  nop
.align 2
.Lsensor_status: .long TSR2
.Lsensor_trigger: .long VDP_TRIGGER
.Lsensor_port: .long PRINT_SENSORS
.Lsensor_state: .long WORK_RAM + 0x33

! Timer 3: look for a cancel button, count the tick, and step the motor unless a
! counted move has ended.
.section .text.motor_step_irq,"ax"
.global motor_step_irq
motor_step_irq:
  mov.l r0,@-r15
  mov.l r1,@-r15
  mov.l r2,@-r15
  mov.l r3,@-r15
  mov.l r4,@-r15
  mov.l r5,@-r15
  mov.l r6,@-r15
  mov.l r7,@-r15
  mov.l .Lstep_status,r1
  mov.b @r1,r0
  mov #-8,r0
  mov.b r0,@r1
  ! A pad cancels with one combination, a mouse with a button on either port.
  mov.l .Lstep_input,r1
  mov.w @r1,r2
  mov.l .Lstep_cancel,r3
  mov.b @(1,r3),r0
  cmp/eq #1,r0
  bf .Lstep_other_mode
  mov.w @(2,r1),r0
  mov r0,r4
  mov.w @(4,r1),r0
  mov r0,r5
  mov.w .Lstep_a_mask,r0
  and r2,r0
  mov.w .Lstep_a_first,r6
  cmp/eq r6,r0
  bt .Lstep_a_cancel
  mov.w .Lstep_a_second,r6
  cmp/eq r6,r0
  bf .Lstep_bd
.Lstep_a_cancel:
  mov #1,r0
  mov.b r0,@r3
.Lstep_bd:
  mov.w .Lstep_b_mask,r0
  and r4,r0
  mov.w .Lstep_b_first,r6
  cmp/eq r6,r0
  bf .Lstep_bd_second
  mov #2,r6
  cmp/eq r6,r5
  bt .Lstep_cancel_set
  bra .Lstep_counters
  nop
.Lstep_bd_second:
  mov.w .Lstep_b_second,r6
  cmp/eq r6,r0
  bf .Lstep_counters
  mov #32,r6
  cmp/eq r6,r5
  bt .Lstep_cancel_set
  bra .Lstep_counters
  nop
.Lstep_other_mode:
  mov r2,r0
  and #0xf0,r0
  mov #0x80,r6
  extu.b r6,r6
  cmp/eq r6,r0
  bf .Lstep_counters
.Lstep_cancel_set:
  mov #1,r0
  mov.b r0,@r3
.Lstep_counters:
  mov.l .Lstep_elapsed,r1
  mov.w @r1,r0
  add #1,r0
  mov.w r0,@r1
  add #-2,r1
  mov.w @r1,r0
  add #1,r0
  mov.w r0,@r1
  mov.l .Lstep_state,r1
  mov.b @(2,r1),r0
  tst r0,r0
  bt 1f
  mov.l .Lstep_count,r2
  mov.w @r2,r0
  mov r0,r3
  add #-1,r0
  mov.w r0,@r2
  cmp/pl r3
  bf 2f
1: mov.b @r1,r2
  mov.b @(1,r1),r0
  add r2,r0
  and #3,r0
  mov.b r0,@(1,r1)
  shll r0
  mov.l .Lstep_phases,r2
  mov.w @(r0,r2),r3
  mov.l .Lstep_motor,r2
  mov.w r3,@r2
2:
  mov.l @r15+,r7
  mov.l @r15+,r6
  mov.l @r15+,r5
  mov.l @r15+,r4
  mov.l @r15+,r3
  mov.l @r15+,r2
  mov.l @r15+,r1
  mov.l @r15+,r0
  rte
  nop
.align 2
.Lstep_status: .long TSR3
.Lstep_input: .long CONTROL_IN0
.Lstep_cancel: .long WORK_RAM
.Lstep_elapsed: .long WORK_RAM + 0x2e
.Lstep_count: .long WORK_RAM + 0x2a
.Lstep_state: .long WORK_RAM + 0x30
.Lstep_motor: .long PRINT_MOTOR
.Lstep_phases: .long .Lstep_values
.Lstep_values: .word 0x5a5c,0x5a56,0x5a53,0x5a59
.Lstep_a_mask: .word 0xffee
.Lstep_a_first: .word 0x2020
.Lstep_a_second: .word 0x0202
.Lstep_b_mask: .word 0xeeff
.Lstep_b_first: .word 0x0200
.Lstep_b_second: .word 0x2000

