/* Start-up of the hardware, the last-resort fault handler, and the controller
   scan mode. start.S calls start_hardware before anything else. */
#include "bios.h"

/* Clear memory with DMA channel 0, which copies the zero at address 0x600 over and
   over. The CPU cannot run while the burst lasts, so there is no need to wait.
   A count of 0 is 65536. */
void clear_with_dma(u32 dst, u32 halfwords) {
  L(DMA_SAR(0)) = 0x600;
  L(DMA_DAR(0)) = dst;
  W(DMA_COUNT(0)) = halfwords;
  (void)W(DMAOR);
  W(DMAOR) = 1;
  (void)W(DMA_CHCR(0));
  W(DMA_CHCR(0)) = 0x4c19;
}

/* Pin functions, timers, memory timing and refresh, the video chip, then clear all
   memory. The order of the writes matters. On-chip RAM holds the stack, so start.S
   clears it afterwards. Without a cartridge this never returns. */
void start_hardware(void) {
  W(PACR1) = 0x0c02;
  W(PACR2) = 0xbf99;
  W(PBCR1) = 0x80;
  W(PBCR2) = 0x1000;
  W(PADR) = 0;
  W(PBDR) = 0x14;
  W(PAIOR) = 0x400;
  W(PBIOR) = 0x15;
  W(CASCR) = 0xafff;
  B(TCR2) = B(TCR3) = B(TCR4) = 0x20;
  B(TIOR2) = 9;
  B(TIOR3) = B(TIOR4) = 10;
  W(GRA2) = W(GRA3) = W(GRA4) = 1;
  B(TSTR) = 0x7c;
  while (!(B(TSR2) & 1)) {
  }
  B(TSTR) = 0x60;
  W(TCNT2) = W(TCNT3) = W(TCNT4) = 0;
  (void)B(TSR2);
  (void)B(TSR3);
  (void)B(TSR4);
  B(TSR2) = B(TSR3) = B(TSR4) = 0x78;
  W(PBCR2) = 0x1222;
  W(BCR) = 0x9000;
  W(WCR1) = 0xb9fd;
  W(WCR2) = 0xb9b9;
  W(WCR3) = 0xa800;
  (void)W(PCR);
  W(DCR) = 0x5d00;
  W(PCR) = 0;
  W(RCR) = 0x5a80;
  W(RTCOR) = 0x967a;
  W(RTCNT) = 0x6900;
  (void)W(RTCSR);
  W(RTCSR) = 0xa508;
  W(VDP_TRIGGER) = 4;
  W(VDP_MODE) = 0x20 | (!(W(PRINT_SENSORS) & 1)) | ((W(PADR) & 0x800) ? 4 : 0);
  W(INTERRUPT_CTRL) = 0xffc0;
  W(PACR1) = 0x1d02;
  W(EXP_TIMING) = 1;
  W(SYNC_CALIBRATE) = 2;
  clear_with_dma(TILE_VRAM, 0x8000);
  W(BM_FILL_MASK) = 0xffff;
  W(BM_FILL_VALUE) = 0;
  clear_with_dma(BM_FILL_TRIGGER, 0x200);
  W(BM_FILL_MASK) = 0;
  for (u32 a = OAM; a < OAM + 0x200; a += 4)
    L(a) = 0x200;
  clear_with_dma(PALETTE, 0x100);
  for (u32 a = 0x09000000; a < 0x09080000; a += 0x20000)
    clear_with_dma(a, 0);
  (void)W(DMAOR);
  W(DMAOR) = 0;
  (void)W(DMA_CHCR(0));
  W(DMA_CHCR(0)) = 0;
  B(TCR3) = 0xc1;
  W(TCNT3) = 0;
  W(VDP_TRIGGER) = 4;
  W(PRINT_MOTOR) = 0x5a50;
  W(PRINT_SENSORS) = W(PRINT_SENSORS) & 255;
  while (!(W(PADR) & 0x100)) {
  }
}

/* The handler for every exception that has no other one: no interrupts, print head
   and motor off, and stop. */
void stop_safely(void) {
  __asm__ volatile("ldc %0,sr" ::"r"(0xf0));
  W(INTERRUPT_CTRL) = 0;
  W(PRINT_SENSORS) = 0x100;
  W(PRINT_HEAD_CTRL) = 0xa5a0 | (W(PRINT_HEAD_CTRL) & 8);
  W(PRINT_MOTOR) = 0x5a50;
  W(PRINT_HEAD_DATA) = 0;
  __asm__ volatile("ldc %0,gbr" ::"r"(PERIPHERALS));
  W(PBDR) = (W(PBDR) & 0xffea) | 0x14;
  W(PBCR2) &= 0xfccc;
  for (;;) {
  }
}

/* Choose what the controller port reads: pad, mouse or both. */
u32 set_pad_scan(u32 device, u32 option) {
  return W(VDP_MODE) = (W(VDP_MODE) & 0x25) | (((device & 3) * 4 + (option & 1)) * 2);
}
