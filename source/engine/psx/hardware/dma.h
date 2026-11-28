#ifndef DMA_H
#define DMA_H

#ifdef __cplusplus
extern "C" {
#endif

#define DMA_BASE_ADDR(channel)       (*(volatile uint32_t*)(0x1F801080 + ((channel) * 0x10)))
#define DMA_BLOCK_CONTROL(channel)   (*(volatile uint32_t*)(0x1F801084 + ((channel) * 0x10)))
#define DMA_CHANNEL_CONTROL(channel) (*(volatile uint32_t*)(0x1F801088 + ((channel) * 0x10)))
#define DMA_CONTROL                  (*(volatile uint32_t*)0x1F8010F0)
#define DMA_INTERRUPT_CONTROL        (*(volatile uint32_t*)0x1F8010F4)
#define DMA_SET_PRIORITY(channel, enable, priority) DMA_CONTROL = (DMA_CONTROL & ~(0xF << (channel * 4))) | (((enable << 3) | (priority & 0x07)) << (4 * (channel)))
#define DMA_CHANNEL_ENABLE(channel) ((1 << 3) << (4 * (channel)))
#define DMA_MDEC_IN                 0
#define DMA_MDEC_OUT                1
#define DMA_GPU                     2
#define DMA_CDROM                   3
#define DMA_SPU                     4
#define DMA_PIO                     5
#define DMA_OTC                     6
#define DMA_CPU                     7
#define DMA_TO_RAM                  (0 << 0)
#define DMA_TO_DEVICE               (1 << 0)
#define DMA_REVERSE                 (1 << 1)
#define DMA_BURST_MODE              (0 << 9)
#define DMA_SLICE_MODE              (1 << 9)
#define DMA_LINKED_LIST_MODE        (2 << 9)
#define DMA_START                   (1 << 24)
#define DMA_BUSY                    (1 << 24)
#define DMA_FORCE_START             (1 << 28)

#ifdef __cplusplus
}
#endif

#endif
