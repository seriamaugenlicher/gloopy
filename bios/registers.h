/* Hardware addresses, for C and assembly. */
#ifndef REGISTERS_H
#define REGISTERS_H

/* On-chip peripherals. GBR points at PERIPHERALS, so assembly can reach them with
   @(IO(name),gbr). */
#define PERIPHERALS      0x05ffff00
#define IO(address)      ((address) - PERIPHERALS)

/* Serial port 1 */
#define SMR1             0x05fffec8
#define BRR1             0x05fffec9
#define SCR1             0x05fffeca
#define TDR1             0x05fffecb

/* Integrated timer unit: start bits */
#define TSTR             0x05ffff00
#define TSNC             0x05ffff01
#define TMDR             0x05ffff02

/* Timer 0 */
#define TCR0             0x05ffff04
#define TIOR0            0x05ffff05
#define TIER0            0x05ffff06
#define TSR0             0x05ffff07
#define TCNT0            0x05ffff08
#define GRA0             0x05ffff0a

/* Timer 2 */
#define TCR2             0x05ffff18
#define TIOR2            0x05ffff19
#define TIER2            0x05ffff1a
#define TSR2             0x05ffff1b
#define TCNT2            0x05ffff1c
#define GRA2             0x05ffff1e

/* Timer 3 */
#define TCR3             0x05ffff22
#define TIOR3            0x05ffff23
#define TIER3            0x05ffff24
#define TSR3             0x05ffff25
#define TCNT3            0x05ffff26
#define GRA3             0x05ffff28
#define GRB3             0x05ffff2a

/* Timer 4 */
#define TCR4             0x05ffff32
#define TIOR4            0x05ffff33
#define TSR4             0x05ffff35
#define TCNT4            0x05ffff36
#define GRA4             0x05ffff38

/* DMA controller, all channels */
#define DMAOR            0x05ffff48

/* Interrupt priorities, timers 3 and 4 */
#define IPRD             0x05ffff8a

/* Bus and memory timing */
#define BCR              0x05ffffa0
#define WCR1             0x05ffffa2
#define WCR2             0x05ffffa4
#define WCR3             0x05ffffa6
#define DCR              0x05ffffa8
#define RCR              0x05ffffaa
#define PCR              0x05ffffac
#define RTCSR            0x05ffffae
#define RTCNT            0x05ffffb0
#define RTCOR            0x05ffffb2

/* Watchdog timer */
#define WATCHDOG         0x05ffffb8

/* Port data, direction and pin functions */
#define PADR             0x05ffffc0
#define PBDR             0x05ffffc2
#define PAIOR            0x05ffffc4
#define PBIOR            0x05ffffc6
#define PACR1            0x05ffffc8
#define PACR2            0x05ffffca
#define PBCR1            0x05ffffcc
#define PBCR2            0x05ffffce
#define CASCR            0x05ffffee

/* DMA channel n */
#define DMA_SAR(n)       (0x05ffff40 + (n) * 16)
#define DMA_DAR(n)       (0x05ffff44 + (n) * 16)
#define DMA_COUNT(n)     (0x05ffff4a + (n) * 16)
#define DMA_CHCR(n)      (0x05ffff4e + (n) * 16)

/* Memory */
#define WORK_RAM         0x09000000
#define CHIP_RAM         0x0f000000
#define CARTRIDGE_START  0x0e000480

/* Video chip: memory and registers. It also holds the controller port, the printer
   and the sound chip's control word. */
#define VRAM             0x0c000000
#define TILE_VRAM        0x0c040000
#define OAM              0x0c050000
#define PALETTE          0x0c051000
#define VDP_MODE         0x0c058000
#define VDP_HCOUNT       0x0c058002
#define VDP_VCOUNT       0x0c058004
#define VDP_TRIGGER      0x0c058006
#define BM_SCROLLX       0x0c059000
#define BM_SCROLLY       0x0c059008
#define BM_WIDTH         0x0c059020
#define BG_CTRL          0x0c05a000
#define CHAR_SPLIT       0x0c05a020
#define INTERRUPT_CTRL   0x0c05c000
#define ANALOG_IN        0x0c05d000
#define CONTROL_IN0      0x0c05d010
#define CONTROL_IN1      0x0c05d012
#define CONTROL_IN2      0x0c05d014
#define EXP_TIMING       0x0c05d020
#define PRINT_SENSORS    0x0c05d030
#define PRINT_HEAD_DATA  0x0c05d040
#define PRINT_MOTOR      0x0c05d042
#define PRINT_HEAD_CTRL  0x0c05d044
#define BM_MEM_CTRL      0x0c05e000
#define BM_FILL_MASK     0x0c05e002
#define BM_FILL_VALUE    0x0c05e004
#define BM_FILL_TRIGGER  0x0c05f000
#define SYNC_CALIBRATE   0x0c060000
#define SOUND_CTRL       0x0c080000

#endif
