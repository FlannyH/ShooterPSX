#ifndef GTE_H
#define GTE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned long type                : 6;
    unsigned long                     : 4; // unused
    unsigned long lm                  : 1; // saturate IR1,IR2,IR3, 0: -0x8000 to +0x7FFF, 1: 0x0000 to 0x7FFF
    unsigned long                     : 2; // unused
    unsigned long mvma_trans_vec      : 2; // 0=TR, 1=BK, 2=FC?, 3=None
    unsigned long mvma_mul_vec        : 2; // 0=TR, 1=V1, 2=V2, 3=IR/long
    unsigned long mvma_mul_mat        : 2; // 0=rotation, 1=light, 2=color
    unsigned long shift               : 1; // 0=integer, 1= x.12 fixed point
    unsigned long fake_command_number : 5;
    unsigned long magic               : 7; // must be 0b0100101?
} gte_command_t;

typedef struct {
    union {
        int16_t val[3][3];
        uint32_t u32[5];
    };
} gte_matrix_t;

// registers
#define COP0_BPC          3
#define COP0_BDA          5
#define COP0_DCIC         7
#define COP0_BADVADDR     8
#define COP0_BDAM         9
#define COP0_BPCM         11
#define COP0_STATUS       12
#define COP0_CAUSE        13
#define COP0_EPC          14
#define COP0_PRID         15
#define GTE_DATA_VXY0     0
#define GTE_DATA_VZ0      1
#define GTE_DATA_VXY1     2
#define GTE_DATA_VZ1      3
#define GTE_DATA_VXY2     4
#define GTE_DATA_VZ2      5
#define GTE_DATA_RGBC     6
#define GTE_DATA_OTZ      7
#define GTE_DATA_IR0      8
#define GTE_DATA_IR1      9
#define GTE_DATA_IR2      10
#define GTE_DATA_IR3      11
#define GTE_DATA_SXY0     12
#define GTE_DATA_SXY1     13
#define GTE_DATA_SXY2     14
#define GTE_DATA_SXYP     15
#define GTE_DATA_SZ0      16
#define GTE_DATA_SZ1      17
#define GTE_DATA_SZ2      18
#define GTE_DATA_SZ3      19
#define GTE_DATA_RGB0     20
#define GTE_DATA_RGB1     21
#define GTE_DATA_RGB2     22
#define GTE_DATA_RES1     23
#define GTE_DATA_MAC0     24
#define GTE_DATA_MAC1     25
#define GTE_DATA_MAC2     26
#define GTE_DATA_MAC3     27
#define GTE_DATA_IRGB     28
#define GTE_DATA_ORGB     29
#define GTE_DATA_LZCS     30
#define GTE_DATA_LZCR     31
#define GTE_CTRL_RT11RT12 0  // Rotation matrix
#define GTE_CTRL_RT13RT21 1  // Rotation matrix
#define GTE_CTRL_RT22RT23 2  // Rotation matrix
#define GTE_CTRL_RT31RT32 3  // Rotation matrix
#define GTE_CTRL_RT33     4  // Rotation matrix
#define GTE_CTRL_TRX      5  // Translation vector
#define GTE_CTRL_TRY      6  // Translation vector
#define GTE_CTRL_TRZ      7  // Translation vector
#define GTE_CTRL_L11L12   8  // Light matrix
#define GTE_CTRL_L13L21   9  // Light matrix
#define GTE_CTRL_L22L23   10 // Light matrix
#define GTE_CTRL_L31L32   11 // Light matrix
#define GTE_CTRL_L33      12 // Light matrix
#define GTE_CTRL_RBK      13 // Background color
#define GTE_CTRL_GBK      14 // Background color
#define GTE_CTRL_BBK      15 // Background color
#define GTE_CTRL_LC11LC12 16 // Light color
#define GTE_CTRL_LC13LC21 17 // Light color
#define GTE_CTRL_LC22LC23 18 // Light color
#define GTE_CTRL_LC31LC32 19 // Light color
#define GTE_CTRL_LC33     20 // Light color
#define GTE_CTRL_RFC      21 // Far color red
#define GTE_CTRL_GFC      22 // Far color green
#define GTE_CTRL_BFC      23 // Far color blue
#define GTE_CTRL_OFX      24 // Screen coordinate offset
#define GTE_CTRL_OFY      25 // Screen coordinate offset
#define GTE_CTRL_H        26 // Projection plane distance
#define GTE_CTRL_DQA      27 // Depth cue scale factor
#define GTE_CTRL_DQB      28 // Depth cue base
#define GTE_CTRL_ZSF3     29 // Average Z scale factor
#define GTE_CTRL_ZSF4     30 // Average Z scale factor
#define GTE_CTRL_FLAG     31 // Error/overflow flags

// commands
#define GTE_RTPS    0x0180001 // 15 cycles
#define GTE_NCLIP   0x1400006 //  8 cycles
#define GTE_CROSS0  0x170000C //  6 cycles
#define GTE_CROSS12 0x178000C //  6 cycles
#define GTE_DPCS    0x0780010 //  8 cycles
#define GTE_INTPL   0x0980011 //  8 cycles
#define GTE_MVMVA   0x0400012 //  8 cycles
#define GTE_NCDS    0x0E80413 // 19 cycles
#define GTE_CDP     0x1280414 // 13 cycles
#define GTE_NCDT    0x0F80416 // 44 cycles
#define GTE_NCCS    0x108041B // 17 cycles
#define GTE_CC      0x138041C // 11 cycles
#define GTE_NCS     0x0C8041E // 14 cycles
#define GTE_NCT     0x0D80420 // 30 cycles
#define GTE_SQR0    0x0A00428 //  5 cycles
#define GTE_SQR12   0x0A80428 //  5 cycles
#define GTE_DCPL    0x0680029 //  8 cycles
#define GTE_DPCT    0x0F8002A // 17 cycles
#define GTE_AVSZ3   0x158002D //  5 cycles
#define GTE_AVSZ4   0x168002E //  6 cycles
#define GTE_RTPT    0x0280030 // 23 cycles
#define GTE_GPF     0x190003D //  5 cycles
#define GTE_GPL     0x1A0003E //  5 cycles
#define GTE_NCCT    0x118043F // 39 cycles

// flags
#define GTE_SF                (1 << 19) // GTE math use fixed point
#define COP0_STATUS_IE_CURR   (1 << 0)  // Current interrupt enable
#define COP0_STATUS_KU_CURR   (1 << 1)  // Current privilege level
#define COP0_STATUS_IE_PREV   (1 << 2)  // Previous interrupt enable
#define COP0_STATUS_KU_PREV   (1 << 3)  // Previous privilege level
#define COP0_STATUS_IE_OLD    (1 << 4)  // Old interrupt enable
#define COP0_STATUS_KU_OLD    (1 << 5)  // Old privilege level
#define COP0_STATUS_IRQ_MASK0 (1 << 8)  // IRQ mask 0 (software interrupt)
#define COP0_STATUS_IRQ_MASK1 (1 << 9)  // IRQ mask 1 (software interrupt)
#define COP0_STATUS_IRQ_MASK2 (1 << 10) // IRQ mask 2 (hardware interrupt)
#define COP0_STATUS_ISC       (1 << 16) // Isolate cache
#define COP0_STATUS_BEV       (1 << 22) // Boot exception vector location
#define COP0_STATUS_CU0       (1 << 28) // Coprocessor 0 privilege level
#define COP0_STATUS_CU2       (1 << 30) // Coprocessor 2 enable

#define GTE_COMMAND(cmd) __asm__ volatile("cop2 %0\n" ::"i"(cmd))

#define GTE_COMMAND_N(cmd)                                                                                                     \
    __asm__ volatile("nop\n"                                                                                                   \
                     "nop\n"                                                                                                   \
                     "cop2 %0\n" ::"i"(cmd))

// CPU -> coprocessor
#define COP0_SET_IMM(reg, value)           __asm__ volatile("mtc0 %0, $%1\n" ::"r"(value), "i"(reg))
#define GTE_CTRL_SET_IMM(reg, value)       __asm__ volatile("ctc2 %0, $%1\n" ::"r"(value), "i"(reg))
#define GTE_DATA_SET_IMM(reg, value)       __asm__ volatile("mtc2 %0, $%1\n" ::"r"(value), "i"(reg))
#define GTE_DATA_SET_PTR(reg, ptr, offset)  __asm__ volatile("lwc2 $%0, %1(%2)\n" ::"i"(reg), "i"(offset), "r"(ptr))

// coprocessor -> CPU
#define COP0_GET_IMM(reg, value)            __asm__ volatile("mfc0 %0, $%1\n" : "=r"(value) : "i"(reg))
#define GTE_CTRL_GET_IMM(reg, value)        __asm__ volatile("cfc2 %0, $%1\n" : "=r"(value) : "i"(reg))
#define GTE_DATA_GET_IMM(reg, value)        __asm__ volatile("mfc2 %0, $%1\n" : "=r"(value) : "i"(reg))
#define GTE_DATA_GET_PTR(reg, ptr, offset) __asm__ volatile("swc2 $%0, %1(%2)\n" ::"i"(reg), "i"(offset), "r"(ptr) : "memory")

#ifdef __cplusplus
}
#endif

#endif
