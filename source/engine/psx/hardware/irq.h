#ifndef IRQ_H
#define IRQ_H

#ifdef __cplusplus
extern "C" {
#endif

#define IRQ_STAT       (*(volatile uint32_t*)0x1F801070)
#define IRQ_MASK       (*(volatile uint32_t*)0x1F801074)
#define IRQ_CHN_VSYNC  0
#define IRQ_CHN_GPU    1
#define IRQ_CHN_CDROM  2
#define IRQ_CHN_DMA    3
#define IRQ_CHN_TIMER0 4
#define IRQ_CHN_TIMER1 5
#define IRQ_CHN_TIMER2 6
#define IRQ_CHN_SIO0   7
#define IRQ_CHN_SIO1   8
#define IRQ_CHN_SPU    9
#define IRQ_CHN_GUN    10
#define IRQ_CHN_PIO    10

#ifdef __cplusplus
}
#endif

#endif
