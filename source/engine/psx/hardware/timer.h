#ifndef TIMER_H
#define TIMER_H

#ifdef __cplusplus
extern "C" {
#endif

#define TIMER_COUNT(n)  (*(volatile uint16_t*)(0x1F801100 + (0x10*n)))
#define TIMER_MODE(n)   (*(volatile uint16_t*)(0x1F801104 + (0x10*n)))
#define TIMER_TARGET(n) (*(volatile uint16_t*)(0x1F801108 + (0x10*n)))

// timer mode flags
#define TIMER_SYNC_ENABLE (1 << 0)
#define TIMER_SYNC0_PAUSE (0 << 1)
#define TIMER_SYNC0_RESET (1 << 1)
#define TIMER_SYNC0_PAUSE_AND_RESET (2 << 1)
#define TIMER_SYNC0_ONCE (3 << 1)
#define TIMER_SYNC1_PAUSE (0 << 1)
#define TIMER_SYNC1_RESET (1 << 1)
#define TIMER_SYNC1_PAUSE_AND_RESET (2 << 1)
#define TIMER_SYNC1_ONCE (3 << 1)
#define TIMER_SYNC2_STOP (0 << 1)
#define TIMER_SYNC2_FREERUN (1 << 1)
#define TIMER_USE_TARGET_VALUE (1 << 3)
#define TIMER_IRQ_AFTER_TARGET_VALUE (1 << 4)
#define TIMER_IRQ_AFTER_OVERFLOW (1 << 5)
#define TIMER_IRQ_ONCE (0 << 6)
#define TIMER_IRQ_REPEAT (1 << 6)
#define TIMER_IRQ_PULSE (0 << 7)
#define TIMER_IRQ_TOGGLE (1 << 7)
#define TIMER_USE_SYSTEM_CLOCK (0 << 8)
#define TIMER_USE_DOT_CLOCK (1 << 8) // timer 0 and 1
#define TIMER_USE_HBLANK (1 << 8) // timer 0 and 1
#define TIMER_DIV_1 (0 << 9) // timer 2 only
#define TIMER_DIV_8 (1 << 9) // timer 2 only
#define TIMER_IRQ (1 << 10)
#define TIMER_REACHED_TARGET (1 << 11)
#define TIMER_OVERFLOWED (1 << 12)

#ifdef __cplusplus
}
#endif

#endif
