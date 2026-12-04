#define _CRT_SECURE_NO_WARNINGS

#ifdef _MSC_VER
#pragma warning(disable:4018)
#pragma warning(disable:4146)
#pragma warning(disable:4244)
#pragma warning(disable:4389)
#endif

// 8086tiny: a tiny, highly functional, highly portable PC emulator/VM
// Copyright 2013-14, Adrian Cable (adrian.cable@gmail.com)
// - http://www.megalith.co.uk/8086tiny
//
// Revision 1.25 (with zero-assembly C HLE BIOS and VBIOS integration)
//
// This work is licensed under the MIT License. See included LICENSE.TXT.

#include <Mile.Mobility.Portable.Types.h>
#include <Mobility.Graphics.Core.h>
#include <Mobility.BitmapFont.LaffStd.h>
#include <Mobility.Unicode.Core.h>

#include "Bios.h"

MO_EXTERN_C MO_VOID MOAPI MoRvPcSpeakerSetTone(
    _Mo_In_ MO_BOOL Enabled,
    _Mo_In_ MO_UINT16 PitDivisor);

MO_EXTERN_C MO_VOID MOAPI MoRvDisplayCreate(
    _Mo_In_ MO_INT16 Width,
    _Mo_In_ MO_INT16 Height,
    _Mo_Out_ PMO_GRAPHICS_FRAMEBUFFER FrameBuffer);

MO_EXTERN_C MO_VOID MOAPI MoRvDisplayPresent(MO_VOID);

MO_EXTERN_C MO_BOOL MOAPI MoRvDisplayReadKey(
    _Mo_Out_ PMO_UINT16 KeyEvent);

MO_EXTERN_C MO_BOOL MOAPI MoRvDisplayIsClosed(MO_VOID);

MO_EXTERN_C MO_VOID MOAPI MoRvDisplayDestroy(MO_VOID);

#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/timeb.h>

#ifdef _WIN32
#include <Windows.h>
#include <fcntl.h>
#include <io.h>
#define HOST_OPEN_RDWR (_O_BINARY | _O_RDWR)
#define HOST_OPEN_RDONLY (_O_BINARY | _O_RDONLY)
static void host_sleep_one_ms(void)
{
    Sleep(1);
}
#else
#include <fcntl.h>
#include <unistd.h>
#define _open open
#define _read read
#define _write write
#define _lseek lseek
#define _close close
#define HOST_OPEN_RDWR O_RDWR
#define HOST_OPEN_RDONLY O_RDONLY
static void host_sleep_one_ms(void)
{
    (void)0;
}
#endif

// Emulator system constants
#define IO_PORT_COUNT 0x10000
#define ROM_START_ADDR 0xC0000U
#define ROM_END_ADDR 0x100000U
#define REGS_BASE 0x110000U
#define RAM_SIZE 0x110100U
#define VIDEO_RAM_SIZE 0x10000

// Graphics/timer/keyboard update delays
#ifndef GRAPHICS_UPDATE_DELAY
#define GRAPHICS_UPDATE_DELAY 360000
#endif
#define KEYBOARD_TIMER_UPDATE_DELAY 20000

// 16-bit register decodes
#define REG_AX 0
#define REG_CX 1
#define REG_DX 2
#define REG_BX 3
#define REG_SP 4
#define REG_BP 5
#define REG_SI 6
#define REG_DI 7

#define REG_ES 8
#define REG_CS 9
#define REG_SS 10
#define REG_DS 11

#define REG_ZERO 12
#define REG_SCRATCH 13

// 8-bit register decodes
#define REG_AL 0
#define REG_AH 1
#define REG_CL 2
#define REG_CH 3
#define REG_DL 4
#define REG_DH 5
#define REG_BL 6
#define REG_BH 7

// FLAGS register decodes
#define FLAG_CF 40
#define FLAG_PF 41
#define FLAG_AF 42
#define FLAG_ZF 43
#define FLAG_SF 44
#define FLAG_TF 45
#define FLAG_IF 46
#define FLAG_DF 47
#define FLAG_OF 48
#define FLAG_XF 49

// Instruction decode lookup table indices
#define TABLE_XLAT_OPCODE 8
#define TABLE_XLAT_SUBFUNCTION 9
#define TABLE_STD_FLAGS 10
#define TABLE_PARITY_FLAG 11
#define TABLE_BASE_INST_SIZE 12
#define TABLE_I_W_SIZE 13
#define TABLE_I_MOD_SIZE 14
#define TABLE_COND_JUMP_DECODE_A 15
#define TABLE_COND_JUMP_DECODE_B 16
#define TABLE_COND_JUMP_DECODE_C 17
#define TABLE_COND_JUMP_DECODE_D 18
#define TABLE_FLAGS_BITFIELDS 19

// Bitfields for TABLE_STD_FLAGS values
#define FLAGS_UPDATE_SZP 1
#define FLAGS_UPDATE_AO_ARITH 2
#define FLAGS_UPDATE_OC_LOGIC 4

// Embedded 8086 instruction decode tables (eliminates external BIOS file)
static const uint8_t g_RmMode12Reg1[8] = { 3, 3, 5, 5, 6, 7, 5, 3 };
static const uint8_t g_RmMode012Reg2[8] = { 6, 7, 6, 7, 12, 12, 12, 12 };
static const uint8_t g_RmMode12Disp[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
static const uint8_t g_RmMode12Dfseg[8] = { 11, 11, 10, 10, 11, 11, 10, 11 };
static const uint8_t g_RmMode0Reg1[8] = { 3, 3, 5, 5, 6, 7, 12, 3 };
static const uint8_t g_RmMode0Disp[8] = { 0, 0, 0, 0, 0, 0, 1, 0 };
static const uint8_t g_RmMode0Dfseg[8] = { 11, 11, 10, 10, 11, 11, 11, 11 };

static const uint8_t g_XlatIds[256] =
{
     9,  9,  9,  9,  7,  7, 25, 26,  9,  9,  9,  9,  7,  7, 25, 53,
     9,  9,  9,  9,  7,  7, 25, 26,  9,  9,  9,  9,  7,  7, 25, 26,
     9,  9,  9,  9,  7,  7, 27, 28,  9,  9,  9,  9,  7,  7, 27, 28,
     9,  9,  9,  9,  7,  7, 27, 29,  9,  9,  9,  9,  7,  7, 27, 29,
     2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,
     3,  3,  3,  3,  3,  3,  3,  3,  4,  4,  4,  4,  4,  4,  4,  4,
    51, 54, 52, 52, 52, 52, 52, 52, 55, 55, 55, 55, 52, 52, 52, 52,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     8,  8,  8,  8, 15, 15, 24, 24,  9,  9,  9,  9, 10, 10, 10, 10,
    16, 16, 16, 16, 16, 16, 16, 16, 30, 31, 32, 53, 33, 34, 35, 36,
    11, 11, 11, 11, 17, 17, 18, 18, 47, 47, 17, 17, 17, 17, 18, 18,
     1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
    12, 12, 19, 19, 37, 37, 20, 20, 49, 50, 19, 19, 38, 39, 40, 19,
    12, 12, 12, 12, 41, 42, 43, 44, 53, 53, 53, 53, 53, 53, 53, 53,
    13, 13, 13, 13, 21, 21, 22, 22, 14, 14, 14, 14, 21, 21, 22, 22,
    53,  0, 23, 23, 53, 45,  6,  6, 46, 46, 46, 46, 46, 46,  5,  5
};

static const uint8_t g_ExData[256] =
{
     0,  0,  0,  0,  0,  0,  8,  8,  1,  1,  1,  1,  1,  1,  9,  0,
     2,  2,  2,  2,  2,  2, 10, 10,  3,  3,  3,  3,  3,  3, 11, 11,
     4,  4,  4,  4,  4,  4,  8,  0,  5,  5,  5,  5,  5,  5,  9,  1,
     6,  6,  6,  6,  6,  6, 10,  2,  7,  7,  7,  7,  7,  7, 11,  0,
     0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,  1,  1,  1,  1,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     0,  0, 21, 21, 21, 21, 21, 21,  0,  0,  0,  0, 21, 21, 21, 21,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21,
     0,  0,  0,  0,  0,  0,  0,  0,  8,  8,  8,  8, 12, 12, 12, 12,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,255,  0,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  2,  2,  1,  1,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     1,  1,  0,  0, 16, 22,  0,  0,  0,  0,  1,  1,  0,255, 48,  2,
     0,  0,  0,  0,255,255, 40, 11,  3,  3,  3,  3,  3,  3,  3,  3,
    43, 43, 43, 43,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,
     1, 21,  0,  0,  2, 40, 21, 21, 80, 81, 92, 93, 94, 95,  0,  0
};

static const uint8_t g_StdFlags[256] =
{
    3, 3, 3, 3, 3, 3, 0, 0, 5, 5, 5, 5, 5, 5, 0, 0,
    1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0,
    5, 5, 5, 5, 5, 5, 0, 1, 3, 3, 3, 3, 3, 3, 0, 1,
    5, 5, 5, 5, 5, 5, 0, 1, 3, 3, 3, 3, 3, 3, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static const uint8_t g_Parity[256] =
{
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
    1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1
};

static const uint8_t g_BaseSize[256] =
{
    2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1,
    2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1,
    2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1,
    2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1,
    3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    3, 3, 0, 0, 2, 2, 2, 2, 4, 1, 0, 0, 0, 0, 0, 0,
    2, 2, 2, 2, 2, 2, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 1, 1, 1, 1,
    1, 2, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2
};

static const uint8_t g_IWAdder[256] =
{
    0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0,
    0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0,
    0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0,
    0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static const uint8_t g_IModAdder[256] =
{
    1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1
};

static const uint8_t g_JxxDecA[8] = { 48, 40, 43, 40, 44, 41, 49, 49 };
static const uint8_t g_JxxDecB[8] = { 49, 49, 49, 43, 49, 49, 49, 43 };
static const uint8_t g_JxxDecC[8] = { 49, 49, 49, 49, 49, 49, 44, 44 };
static const uint8_t g_JxxDecD[8] = { 49, 49, 49, 49, 49, 49, 48, 48 };
static const uint8_t g_FlagsMult[9] = { 0, 2, 4, 6, 7, 8, 9, 10, 11 };

// Global variable definitions
uint8_t mem[RAM_SIZE];
uint8_t io_ports[IO_PORT_COUNT];
uint8_t* opcode_stream;
uint8_t* regs8;

uint8_t i_rm;
uint8_t i_w;
uint8_t i_reg;
uint8_t i_mod;
uint8_t i_mod_size;
uint8_t i_d;
uint8_t i_reg4bit;
uint8_t raw_opcode_id;
uint8_t xlat_opcode_id;
uint8_t extra;
uint8_t rep_mode;
uint8_t seg_override_en;
uint8_t rep_override_en;
uint8_t trap_flag;
uint8_t int8_asap;
uint8_t scratch_uchar;
uint8_t io_hi_lo;
uint8_t pc_speaker_mode_enabled;

uint8_t* vid_mem_base;
uint8_t bios_table_lookup[20][256];

uint16_t* regs16;
uint16_t reg_ip;
uint16_t seg_override;

uint32_t op_source;
uint32_t op_dest;
uint32_t rm_addr;
uint32_t op_to_addr;
uint32_t op_from_addr;
uint32_t i_data0;
uint32_t i_data1;
uint32_t i_data2;
uint32_t scratch_uint;
uint32_t scratch2_uint;
uint32_t inst_counter;
uint32_t set_flags_type;
uint32_t GRAPHICS_X;
uint32_t GRAPHICS_Y;

int32_t op_result;
int disk[2] = { -1, -1 };
int32_t scratch_int;

MO_GRAPHICS_FRAMEBUFFER display_frame_buffer;
BIOS_CONTEXT g_BiosContext;

static uint16_t rom_sink16;
static uint8_t rom_sink8;

// Read-preserving ROM write protection for guest 0xC0000..0xFFFFF
static MO_FORCEINLINE uint16_t* writable_dest16(void* addr)
{
    uintptr_t off = (uintptr_t)addr - (uintptr_t)mem;
    if (off >= (ROM_START_ADDR - 1U) && off < ROM_END_ADDR)
    {
        rom_sink16 = *(uint16_t*)addr;
        return &rom_sink16;
    }
    return (uint16_t*)addr;
}

static MO_FORCEINLINE uint8_t* writable_dest8(void* addr)
{
    uintptr_t off = (uintptr_t)addr - (uintptr_t)mem;
    if (off >= ROM_START_ADDR && off < ROM_END_ADDR)
    {
        rom_sink8 = *(uint8_t*)addr;
        return &rom_sink8;
    }
    return (uint8_t*)addr;
}

// Reinterpretation cast
#define CAST(a) *(a*)&

// Decode mod, r_m and reg fields in instruction
#define DECODE_RM_REG \
    scratch2_uint = 4 * !i_mod, \
    op_to_addr = rm_addr = i_mod < 3 \
        ? SEGREG( \
            seg_override_en \
                ? seg_override \
                : bios_table_lookup[scratch2_uint + 3][i_rm], \
            bios_table_lookup[scratch2_uint][i_rm], \
            regs16[bios_table_lookup[scratch2_uint + 1][i_rm]] + \
                bios_table_lookup[scratch2_uint + 2][i_rm] * i_data1 +) \
        : GET_REG_ADDR(i_rm), \
    op_from_addr = GET_REG_ADDR(i_reg), \
    i_d && ( \
        scratch_uint = op_from_addr, \
        op_from_addr = rm_addr, \
        op_to_addr = scratch_uint)

#define GET_REG_ADDR(reg_id) \
    (REGS_BASE + (i_w \
        ? 2 * reg_id \
        : (2 * reg_id + reg_id / 4) & 7))

#define TOP_BIT 8*(i_w + 1)

#define OPCODE ;break; case
#define OPCODE_CHAIN ; case

#define MUL_MACRO(op_data_type, out_regs) \
    (set_opcode(0x10), \
        out_regs[i_w + 1] = ( \
            op_result = CAST(op_data_type)mem[rm_addr] * \
                (op_data_type)*out_regs) >> 16, \
        regs16[REG_AX] = op_result, \
        set_OF(set_CF(op_result - (op_data_type)op_result)))

#define DIV_MACRO(out_data_type, in_data_type, out_regs) \
    (scratch_int = CAST(out_data_type)mem[rm_addr]) && \
        !( \
            scratch2_uint = (in_data_type)(scratch_uint = \
                (out_regs[i_w + 1] << 16) + regs16[REG_AX]) / scratch_int, \
            scratch2_uint - (out_data_type)scratch2_uint) \
        ? out_regs[i_w + 1] = \
            scratch_uint - scratch_int * (*out_regs = scratch2_uint) \
        : pc_interrupt(0)

#define DAA_DAS(op1, op2, mask, min) \
    set_AF( \
        (((scratch2_uint = regs8[REG_AL]) & 0x0F) > 9) || \
        regs8[FLAG_AF]) && \
        (op_result = regs8[REG_AL] op1 6, \
            set_CF( \
                regs8[FLAG_CF] || \
                (regs8[REG_AL] op2 scratch2_uint))), \
    set_CF( \
        (((mask & 1 ? scratch2_uint : regs8[REG_AL]) & mask) > min) || \
        regs8[FLAG_CF]) && \
        (op_result = regs8[REG_AL] op1 0x60)

#define ADC_SBB_MACRO(a) \
    OP(a##= regs8[FLAG_CF] +), \
    set_CF( \
        (regs8[FLAG_CF] && (op_result == op_dest)) || \
        (a op_result < a(int32_t)op_dest)), \
    set_AF_OF_arith()

#define R_M_OP(dest, op, src) \
    (i_w \
        ? (op_dest = CAST(uint16_t)dest, \
            op_result = (*writable_dest16(&(dest))) op \
                (op_source = CAST(uint16_t)src)) \
        : (op_dest = dest, \
            op_result = (*writable_dest8(&(dest))) op \
                (op_source = CAST(uint8_t)src)))

#define MEM_OP(dest, op, src) R_M_OP(mem[dest], op, mem[src])
#define OP(op) MEM_OP(op_to_addr, op, op_from_addr)

#define INDEX_INC(reg_id) \
    (regs16[reg_id] -= (2 * regs8[FLAG_DF] - 1) * (i_w + 1))

#define R_M_PUSH(a) \
    (i_w = 1, \
        R_M_OP(mem[SEGREG(REG_SS, REG_SP, --)], =, a))

#define R_M_POP(a) \
    (i_w = 1, \
        regs16[REG_SP] += 2, \
        R_M_OP(a, =, mem[SEGREG(REG_SS, REG_SP, -2 +)]))

#define SEGREG(reg_seg, reg_ofs, op) \
    16 * regs16[reg_seg] + (uint16_t)(op regs16[reg_ofs])

#define SIGN_OF(a) (1 & (i_w ? CAST(int16_t)a : a) >> (TOP_BIT - 1))

// Helper functions

uint8_t set_CF(int32_t new_CF)
{
    return regs8[FLAG_CF] = !!new_CF;
}

uint8_t set_AF(int32_t new_AF)
{
    return regs8[FLAG_AF] = !!new_AF;
}

uint8_t set_OF(int32_t new_OF)
{
    return regs8[FLAG_OF] = !!new_OF;
}

uint8_t set_AF_OF_arith(void)
{
    set_AF((op_source ^= op_dest ^ op_result) & 0x10);
    if (op_result == op_dest)
        return set_OF(0);
    else
        return set_OF(1 & (regs8[FLAG_CF] ^ op_source >> (TOP_BIT - 1)));
}

void make_flags(void)
{
    scratch_uint = 0xF002;
    for (int i = 9; i--;)
        scratch_uint +=
            regs8[FLAG_CF + i] << bios_table_lookup[TABLE_FLAGS_BITFIELDS][i];
}

void set_flags(int32_t new_flags)
{
    for (int i = 9; i--;)
        regs8[FLAG_CF + i] =
            !!(1 << bios_table_lookup[TABLE_FLAGS_BITFIELDS][i] & new_flags);
}

void set_opcode(uint8_t opcode)
{
    xlat_opcode_id =
        bios_table_lookup[TABLE_XLAT_OPCODE][raw_opcode_id = opcode];
    extra = bios_table_lookup[TABLE_XLAT_SUBFUNCTION][opcode];
    i_mod_size = bios_table_lookup[TABLE_I_MOD_SIZE][opcode];
    set_flags_type = bios_table_lookup[TABLE_STD_FLAGS][opcode];
}

uint8_t pc_interrupt(uint8_t interrupt_num)
{
    set_opcode(0xCD);

    make_flags();
    R_M_PUSH(scratch_uint);
    R_M_PUSH(regs16[REG_CS]);
    R_M_PUSH(reg_ip);
    MEM_OP(REGS_BASE + 2 * REG_CS, =, 4 * interrupt_num + 2);
    R_M_OP(reg_ip, =, mem[4 * interrupt_num]);

    return regs8[FLAG_TF] = regs8[FLAG_IF] = 0;
}

int32_t AAA_AAS(int8_t which_operation)
{
    return (
        regs16[REG_AX] += 262 * which_operation *
            set_AF(set_CF(((regs8[REG_AL] & 0x0F) > 9) || regs8[FLAG_AF])),
        regs8[REG_AL] &= 0x0F);
}

static void update_pc_speaker(void)
{
    MO_BOOL enabled = pc_speaker_mode_enabled && ((io_ports[0x61] & 3) == 3)
        ? MO_TRUE
        : MO_FALSE;

    MoRvPcSpeakerSetTone(enabled, CAST(uint16_t)mem[0x4AA]);
}

static void init_instruction_tables(void)
{
    memset(bios_table_lookup, 0, sizeof(bios_table_lookup));
    memcpy(bios_table_lookup[0], g_RmMode12Reg1, sizeof(g_RmMode12Reg1));
    memcpy(bios_table_lookup[1], g_RmMode012Reg2, sizeof(g_RmMode012Reg2));
    memcpy(bios_table_lookup[2], g_RmMode12Disp, sizeof(g_RmMode12Disp));
    memcpy(bios_table_lookup[3], g_RmMode12Dfseg, sizeof(g_RmMode12Dfseg));
    memcpy(bios_table_lookup[4], g_RmMode0Reg1, sizeof(g_RmMode0Reg1));
    memcpy(bios_table_lookup[5], g_RmMode012Reg2, sizeof(g_RmMode012Reg2));
    memcpy(bios_table_lookup[6], g_RmMode0Disp, sizeof(g_RmMode0Disp));
    memcpy(bios_table_lookup[7], g_RmMode0Dfseg, sizeof(g_RmMode0Dfseg));
    memcpy(bios_table_lookup[8], g_XlatIds, sizeof(g_XlatIds));
    memcpy(bios_table_lookup[9], g_ExData, sizeof(g_ExData));
    memcpy(bios_table_lookup[10], g_StdFlags, sizeof(g_StdFlags));
    memcpy(bios_table_lookup[11], g_Parity, sizeof(g_Parity));
    memcpy(bios_table_lookup[12], g_BaseSize, sizeof(g_BaseSize));
    memcpy(bios_table_lookup[13], g_IWAdder, sizeof(g_IWAdder));
    memcpy(bios_table_lookup[14], g_IModAdder, sizeof(g_IModAdder));
    memcpy(bios_table_lookup[15], g_JxxDecA, sizeof(g_JxxDecA));
    memcpy(bios_table_lookup[16], g_JxxDecB, sizeof(g_JxxDecB));
    memcpy(bios_table_lookup[17], g_JxxDecC, sizeof(g_JxxDecC));
    memcpy(bios_table_lookup[18], g_JxxDecD, sizeof(g_JxxDecD));
    memcpy(bios_table_lookup[19], g_FlagsMult, sizeof(g_FlagsMult));
}

static const MO_UINT32 g_CgaTextPalette[16] =
{
    0xFF000000U, 0xFF0000AAU, 0xFF00AA00U, 0xFF00AAAAU,
    0xFFAA0000U, 0xFFAA00AAU, 0xFFAA5500U, 0xFFAAAAAAU,
    0xFF555555U, 0xFF5555FFU, 0xFF55FF55U, 0xFF55FFFFU,
    0xFFFF5555U, 0xFFFF55FFU, 0xFFFFFF55U, 0xFFFFFFFFU
};

// CP437 to LaffStd UCS-2 mapping with EDK II-style glyph approximations for
// characters outside the UEFI Simple Text Output narrow glyph repertoire.
static const MO_WIDE_CHAR g_Cp437ToUnicode[256] =
{
    // 0x00..0x1F: CP437 control-range graphic symbols
    MO_UNICODE_SPACE,                            // 0x00
    L'¤',                                        // 0x01: White smiling face
    '@',                                         // 0x02: Black smiling face
    '*',                                         // 0x03: Black heart suit
    L'¤',                                        // 0x04: Black diamond suit
    '+',                                         // 0x05: Black club suit
    MO_UNICODE_BLACK_UP_POINTING_TRIANGLE,       // 0x06: Black spade suit
    L'·',                                        // 0x07: Bullet
    MO_UNICODE_FULL_BLOCK,                       // 0x08: Inverse bullet
    L'°',                                        // 0x09: White circle
    L'¤',                                        // 0x0A: Inverse white circle
    L'º',                                        // 0x0B: Male sign
    L'ª',                                        // 0x0C: Female sign
    L'¶',                                        // 0x0D: Eighth note
    L'§',                                        // 0x0E: Beamed eighth notes
    L'¤',                                        // 0x0F: White sun with rays
    MO_UNICODE_BLACK_RIGHT_POINTING_POINTER,     // 0x10
    MO_UNICODE_BLACK_LEFT_POINTING_POINTER,      // 0x11
    MO_UNICODE_BOX_DRAWINGS_LIGHT_VERTICAL,      // 0x12: Up-down arrow
    '!',                                         // 0x13: Double exclamation
    L'¶',                                        // 0x14: Pilcrow sign
    L'§',                                        // 0x15: Section sign
    MO_UNICODE_LOWER_ONE_EIGHTH_BLOCK,           // 0x16: Black rectangle
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_HORIZONTAL, // 0x17: Up-down arrow base
    MO_UNICODE_UPWARDS_ARROW,                    // 0x18
    MO_UNICODE_DOWNWARDS_ARROW,                  // 0x19
    MO_UNICODE_RIGHTWARDS_ARROW,                 // 0x1A
    MO_UNICODE_LEFTWARDS_ARROW,                  // 0x1B
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_RIGHT,      // 0x1C: Right angle
    MO_UNICODE_BOX_DRAWINGS_LIGHT_HORIZONTAL,    // 0x1D: Left-right arrow
    MO_UNICODE_BLACK_UP_POINTING_TRIANGLE,       // 0x1E
    MO_UNICODE_BLACK_DOWN_POINTING_TRIANGLE,     // 0x1F

    // 0x20..0x7F: Basic Latin (ASCII) and 0x7F House symbol
    MO_UNICODE_SPACE, '!', '"', '#', '$', '%', '&', '\'',
    '(', ')', '*', '+', ',', '-', '.', '/',
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', ':', ';', '<', '=', '>', '?',
    '@', 'A', 'B', 'C', 'D', 'E', 'F', 'G',
    'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
    'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W',
    'X', 'Y', 'Z', '[', '\\', ']', '^', '_',
    '`', 'a', 'b', 'c', 'd', 'e', 'f', 'g',
    'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
    'p', 'q', 'r', 's', 't', 'u', 'v', 'w',
    'x', 'y', 'z', '{', '|', '}', '~',
    MO_UNICODE_BLACK_UP_POINTING_TRIANGLE,       // 0x7F: House

    // 0x80..0xAF: Extended Latin and currency/punctuation symbols
    L'Ç', L'ü', L'é', L'â', L'ä', L'à', L'å', L'ç',
    L'ê', L'ë', L'è', L'ï', L'î', L'ì', L'Ä', L'Å',
    L'É', L'æ', L'Æ', L'ô', L'ö', L'ò', L'û', L'ù',
    L'ÿ', L'Ö', L'Ü', L'¢', L'£', L'¥', 'P',  'f',
    L'á', L'í', L'ó', L'ú', L'ñ', L'Ñ', L'ª', L'º',
    L'¿',
    MO_UNICODE_BOX_DRAWINGS_LIGHT_DOWN_RIGHT,    // 0xA9: Reversed not sign
    L'¬', L'½', L'¼', L'¡', L'«', L'»',

    // 0xB0..0xDF: Shades, box-drawing, and block elements
    MO_UNICODE_LIGHT_SHADE,                                    // 0xB0
    MO_UNICODE_LIGHT_SHADE,                                    // 0xB1
    MO_UNICODE_FULL_BLOCK,                                     // 0xB2
    MO_UNICODE_BOX_DRAWINGS_LIGHT_VERTICAL,                    // 0xB3
    MO_UNICODE_BOX_DRAWINGS_LIGHT_VERTICAL_LEFT,               // 0xB4
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_SINGLE_LEFT_DOUBLE,       // 0xB5
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_DOUBLE_LEFT_SINGLE,       // 0xB6
    MO_UNICODE_BOX_DRAWINGS_DOWN_DOUBLE_LEFT_SINGLE,           // 0xB7
    MO_UNICODE_BOX_DRAWINGS_DOWN_SINGLE_LEFT_DOUBLE,           // 0xB8
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_VERTICAL_LEFT,              // 0xB9
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_VERTICAL,                   // 0xBA
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_DOWN_LEFT,                  // 0xBB
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_UP_LEFT,                    // 0xBC
    MO_UNICODE_BOX_DRAWINGS_UP_DOUBLE_LEFT_SINGLE,             // 0xBD
    MO_UNICODE_BOX_DRAWINGS_UP_SINGLE_LEFT_DOUBLE,             // 0xBE
    MO_UNICODE_BOX_DRAWINGS_LIGHT_DOWN_LEFT,                   // 0xBF
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_RIGHT,                    // 0xC0
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_HORIZONTAL,               // 0xC1
    MO_UNICODE_BOX_DRAWINGS_LIGHT_DOWN_HORIZONTAL,             // 0xC2
    MO_UNICODE_BOX_DRAWINGS_LIGHT_VERTICAL_RIGHT,              // 0xC3
    MO_UNICODE_BOX_DRAWINGS_LIGHT_HORIZONTAL,                  // 0xC4
    MO_UNICODE_BOX_DRAWINGS_LIGHT_VERTICAL_HORIZONTAL,         // 0xC5
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_SINGLE_RIGHT_DOUBLE,      // 0xC6
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_DOUBLE_RIGHT_SINGLE,      // 0xC7
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_UP_RIGHT,                   // 0xC8
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_DOWN_RIGHT,                 // 0xC9
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_UP_HORIZONTAL,              // 0xCA
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_DOWN_HORIZONTAL,            // 0xCB
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_VERTICAL_RIGHT,             // 0xCC
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_HORIZONTAL,                 // 0xCD
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_VERTICAL_HORIZONTAL,        // 0xCE
    MO_UNICODE_BOX_DRAWINGS_UP_SINGLE_HORIZONTAL_DOUBLE,       // 0xCF
    MO_UNICODE_BOX_DRAWINGS_UP_DOUBLE_HORIZONTAL_SINGLE,       // 0xD0
    MO_UNICODE_BOX_DRAWINGS_DOWN_SINGLE_HORIZONTAL_DOUBLE,     // 0xD1
    MO_UNICODE_BOX_DRAWINGS_DOWN_DOUBLE_HORIZONTAL_SINGLE,     // 0xD2
    MO_UNICODE_BOX_DRAWINGS_UP_DOUBLE_RIGHT_SINGLE,            // 0xD3
    MO_UNICODE_BOX_DRAWINGS_UP_SINGLE_RIGHT_DOUBLE,            // 0xD4
    MO_UNICODE_BOX_DRAWINGS_DOWN_SINGLE_RIGHT_DOUBLE,          // 0xD5
    MO_UNICODE_BOX_DRAWINGS_DOWN_DOUBLE_RIGHT_SINGLE,          // 0xD6
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_DOUBLE_HORIZONTAL_SINGLE, // 0xD7
    MO_UNICODE_BOX_DRAWINGS_VERTICAL_SINGLE_HORIZONTAL_DOUBLE, // 0xD8
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_LEFT,                     // 0xD9
    MO_UNICODE_BOX_DRAWINGS_LIGHT_DOWN_RIGHT,                  // 0xDA
    MO_UNICODE_FULL_BLOCK,                                     // 0xDB
    MO_UNICODE_LOWER_ONE_EIGHTH_BLOCK,                         // 0xDC
    MO_UNICODE_FULL_BLOCK,                                     // 0xDD
    MO_UNICODE_FULL_BLOCK,                                     // 0xDE
    L'¯',                                                      // 0xDF: Macron

    // 0xE0..0xFF: Greek letters and mathematical symbols
    'a',  L'ß', 'G',  'p',  'S',  's',  L'µ', 't',
    L'Ø', L'Ø', 'O',  L'ð', '8',  L'ø', 'e',  'n',
    MO_UNICODE_BOX_DRAWINGS_DOUBLE_HORIZONTAL,                 // 0xF0
    L'±', '>',  '<',
    MO_UNICODE_BOX_DRAWINGS_LIGHT_DOWN_RIGHT,                  // 0xF4
    MO_UNICODE_BOX_DRAWINGS_LIGHT_UP_LEFT,                     // 0xF5
    L'÷', '~',
    L'°', L'·', L'·', 'v',  'n',  L'²',
    MO_UNICODE_FULL_BLOCK,                                     // 0xFE
    MO_UNICODE_NO_BREAK_SPACE                                  // 0xFF
};

static const MO_UINT32 g_CgaPaletteMode4[4] =
{
    0xFF000000U, /* Black */
    0xFF55FFFFU, /* Light Cyan */
    0xFFFF55FFU, /* Light Magenta */
    0xFFFFFFFFU  /* White */
};

static const MO_UINT32 g_CgaPaletteMode5[4] =
{
    0xFF000000U, /* Black */
    0xFF55FFFFU, /* Light Cyan */
    0xFFFF5555U, /* Light Red */
    0xFFFFFFFFU  /* White */
};

static MO_UINT32 g_GraphicsRawPixels[720 * 480];
static MO_INT16 g_ActiveDisplayWidth = 0;
static MO_INT16 g_ActiveDisplayHeight = 0;
static uint8_t g_WaitFrameDivider = 0U;

static MO_UINT32 MoRvBlendPixelsBgra32(
    _Mo_In_ MO_UINT32 FirstPixel,
    _Mo_In_ MO_UINT32 FirstWeight,
    _Mo_In_ MO_UINT32 SecondPixel,
    _Mo_In_ MO_UINT32 SecondWeight,
    _Mo_In_ MO_UINT32 TotalWeight)
{
    MO_UINT32 HalfWeight = TotalWeight >> 1;
    MO_UINT32 Blue = (
        (FirstPixel & 0xFFU) * FirstWeight +
        (SecondPixel & 0xFFU) * SecondWeight +
        HalfWeight) / TotalWeight;
    MO_UINT32 Green = (
        ((FirstPixel >> 8) & 0xFFU) * FirstWeight +
        ((SecondPixel >> 8) & 0xFFU) * SecondWeight +
        HalfWeight) / TotalWeight;
    MO_UINT32 Red = (
        ((FirstPixel >> 16) & 0xFFU) * FirstWeight +
        ((SecondPixel >> 16) & 0xFFU) * SecondWeight +
        HalfWeight) / TotalWeight;
    MO_UINT32 Alpha = (
        ((FirstPixel >> 24) & 0xFFU) * FirstWeight +
        ((SecondPixel >> 24) & 0xFFU) * SecondWeight +
        HalfWeight) / TotalWeight;

    return (Alpha << 24) | (Red << 16) | (Green << 8) | Blue;
}

static MO_UINT32 MoRvSampleRowSpanBgra32(
    _Mo_In_ const MO_UINT32* SrcRow,
    _Mo_In_ MO_UINT32 SrcW,
    _Mo_In_ MO_UINT32 DstW,
    _Mo_In_ MO_UINT32 SpanX0,
    _Mo_In_ MO_UINT32 SpanX1,
    _Mo_In_ MO_UINT32 SrcX0,
    _Mo_In_ MO_UINT32 SrcX1)
{
    MO_UINT32 HalfWeight = SrcW >> 1;
    MO_UINT32 SumBlue = 0U;
    MO_UINT32 SumGreen = 0U;
    MO_UINT32 SumRed = 0U;
    MO_UINT32 SumAlpha = 0U;
    MO_UINT32 SrcX = 0U;

    if (SrcX0 == SrcX1)
    {
        return SrcRow[SrcX0];
    }

    for (SrcX = SrcX0; SrcX <= SrcX1; ++SrcX)
    {
        MO_UINT32 CellX0 = SrcX * DstW;
        MO_UINT32 CellX1 = CellX0 + DstW;
        MO_UINT32 StartX = (CellX0 > SpanX0) ? CellX0 : SpanX0;
        MO_UINT32 EndX = (CellX1 < SpanX1) ? CellX1 : SpanX1;
        MO_UINT32 OverlapX = EndX - StartX;
        MO_UINT32 Pixel = SrcRow[SrcX];

        SumBlue += (Pixel & 0xFFU) * OverlapX;
        SumGreen += ((Pixel >> 8) & 0xFFU) * OverlapX;
        SumRed += ((Pixel >> 16) & 0xFFU) * OverlapX;
        SumAlpha += ((Pixel >> 24) & 0xFFU) * OverlapX;
    }

    return (((SumAlpha + HalfWeight) / SrcW) << 24) |
        (((SumRed + HalfWeight) / SrcW) << 16) |
        (((SumGreen + HalfWeight) / SrcW) << 8) |
        ((SumBlue + HalfWeight) / SrcW);
}

// Freestanding integer pixel-coverage scaler for BGRA32 framebuffers.
static MO_VOID MoRvStretchFramebufferBgra32(
    _Mo_InOut_ PMO_GRAPHICS_FRAMEBUFFER Destination,
    _Mo_In_ const MO_GRAPHICS_FRAMEBUFFER* Source)
{
    MO_UINT32 DstW = 0U;
    MO_UINT32 DstH = 0U;
    MO_UINT32 SrcW = 0U;
    MO_UINT32 SrcH = 0U;
    MO_UINT32 DstY = 0U;

    if (Destination == MO_NULL ||
        Source == MO_NULL ||
        Destination->Base == MO_NULL ||
        Source->Base == MO_NULL ||
        Destination->Size.Width <= 0 ||
        Destination->Size.Height <= 0 ||
        Source->Size.Width <= 0 ||
        Source->Size.Height <= 0)
    {
        return;
    }

    DstW = (MO_UINT32)Destination->Size.Width;
    DstH = (MO_UINT32)Destination->Size.Height;
    SrcW = (MO_UINT32)Source->Size.Width;
    SrcH = (MO_UINT32)Source->Size.Height;

    if (SrcW <= DstW && SrcH <= DstH)
    {
        for (DstY = 0U; DstY < DstH; ++DstY)
        {
            MO_UINT32 SpanY0 = DstY * SrcH;
            MO_UINT32 SpanY1 = SpanY0 + SrcH;
            MO_UINT32 SrcY0 = SpanY0 / DstH;
            MO_UINT32 SrcY1 = (SpanY1 - 1U) / DstH;
            PMO_UINT32 DstRow = (PMO_UINT32)(
                (PMO_UINT8)Destination->Base + DstY * Destination->Pitch);
            const MO_UINT32* SrcRow0 = (const MO_UINT32*)(
                (const MO_UINT8*)Source->Base + SrcY0 * Source->Pitch);
            const MO_UINT32* SrcRow1 = (const MO_UINT32*)(
                (const MO_UINT8*)Source->Base + SrcY1 * Source->Pitch);
            MO_UINT32 WeightY0 = SrcH;
            MO_UINT32 WeightY1 = 0U;
            MO_UINT32 DstX = 0U;

            if (SrcY0 != SrcY1)
            {
                MO_UINT32 BoundaryY = (SrcY0 + 1U) * DstH;
                WeightY0 = BoundaryY - SpanY0;
                WeightY1 = SpanY1 - BoundaryY;
            }

            if (SrcW == DstW)
            {
                if (WeightY1 == 0U)
                {
                    for (DstX = 0U; DstX < DstW; ++DstX)
                    {
                        DstRow[DstX] = SrcRow0[DstX];
                    }
                }
                else
                {
                    for (DstX = 0U; DstX < DstW; ++DstX)
                    {
                        DstRow[DstX] = MoRvBlendPixelsBgra32(
                            SrcRow0[DstX],
                            WeightY0,
                            SrcRow1[DstX],
                            WeightY1,
                            SrcH);
                    }
                }
                continue;
            }

            for (DstX = 0U; DstX < DstW; ++DstX)
            {
                MO_UINT32 SpanX0 = DstX * SrcW;
                MO_UINT32 SpanX1 = SpanX0 + SrcW;
                MO_UINT32 SrcX0 = SpanX0 / DstW;
                MO_UINT32 SrcX1 = (SpanX1 - 1U) / DstW;
                MO_UINT32 TopPixel = SrcRow0[SrcX0];

                if (SrcX0 != SrcX1)
                {
                    MO_UINT32 BoundaryX = (SrcX0 + 1U) * DstW;
                    MO_UINT32 WeightX0 = BoundaryX - SpanX0;
                    MO_UINT32 WeightX1 = SpanX1 - BoundaryX;
                    TopPixel = MoRvBlendPixelsBgra32(
                        SrcRow0[SrcX0],
                        WeightX0,
                        SrcRow0[SrcX1],
                        WeightX1,
                        SrcW);
                    if (WeightY1 != 0U)
                    {
                        MO_UINT32 BottomPixel = MoRvBlendPixelsBgra32(
                            SrcRow1[SrcX0],
                            WeightX0,
                            SrcRow1[SrcX1],
                            WeightX1,
                            SrcW);
                        TopPixel = MoRvBlendPixelsBgra32(
                            TopPixel,
                            WeightY0,
                            BottomPixel,
                            WeightY1,
                            SrcH);
                    }
                }
                else if (WeightY1 != 0U)
                {
                    TopPixel = MoRvBlendPixelsBgra32(
                        TopPixel,
                        WeightY0,
                        SrcRow1[SrcX0],
                        WeightY1,
                        SrcH);
                }

                DstRow[DstX] = TopPixel;
            }
        }
        return;
    }

    for (DstY = 0U; DstY < DstH; ++DstY)
    {
        MO_UINT32 SpanY0 = DstY * SrcH;
        MO_UINT32 SpanY1 = SpanY0 + SrcH;
        MO_UINT32 SrcY0 = SpanY0 / DstH;
        MO_UINT32 SrcY1 = (SpanY1 - 1U) / DstH;
        PMO_UINT32 DstRow = (PMO_UINT32)(
            (PMO_UINT8)Destination->Base + DstY * Destination->Pitch);
        MO_UINT32 HalfWeightY = SrcH >> 1;
        MO_UINT32 DstX = 0U;

        for (DstX = 0U; DstX < DstW; ++DstX)
        {
            MO_UINT32 SpanX0 = DstX * SrcW;
            MO_UINT32 SpanX1 = SpanX0 + SrcW;
            MO_UINT32 SrcX0 = SpanX0 / DstW;
            MO_UINT32 SrcX1 = (SpanX1 - 1U) / DstW;

            if (SrcY0 == SrcY1)
            {
                const MO_UINT32* SrcRow = (const MO_UINT32*)(
                    (const MO_UINT8*)Source->Base + SrcY0 * Source->Pitch);
                DstRow[DstX] = MoRvSampleRowSpanBgra32(
                    SrcRow,
                    SrcW,
                    DstW,
                    SpanX0,
                    SpanX1,
                    SrcX0,
                    SrcX1);
            }
            else
            {
                MO_UINT32 SumBlue = 0U;
                MO_UINT32 SumGreen = 0U;
                MO_UINT32 SumRed = 0U;
                MO_UINT32 SumAlpha = 0U;
                MO_UINT32 SrcY = 0U;

                for (SrcY = SrcY0; SrcY <= SrcY1; ++SrcY)
                {
                    MO_UINT32 CellY0 = SrcY * DstH;
                    MO_UINT32 CellY1 = CellY0 + DstH;
                    MO_UINT32 StartY = (CellY0 > SpanY0) ? CellY0 : SpanY0;
                    MO_UINT32 EndY = (CellY1 < SpanY1) ? CellY1 : SpanY1;
                    MO_UINT32 OverlapY = EndY - StartY;
                    const MO_UINT32* SrcRow = (const MO_UINT32*)(
                        (const MO_UINT8*)Source->Base + SrcY * Source->Pitch);
                    MO_UINT32 RowPixel = MoRvSampleRowSpanBgra32(
                        SrcRow,
                        SrcW,
                        DstW,
                        SpanX0,
                        SpanX1,
                        SrcX0,
                        SrcX1);

                    SumBlue += (RowPixel & 0xFFU) * OverlapY;
                    SumGreen += ((RowPixel >> 8) & 0xFFU) * OverlapY;
                    SumRed += ((RowPixel >> 16) & 0xFFU) * OverlapY;
                    SumAlpha += ((RowPixel >> 24) & 0xFFU) * OverlapY;
                }

                DstRow[DstX] =
                    (((SumAlpha + HalfWeightY) / SrcH) << 24) |
                    (((SumRed + HalfWeightY) / SrcH) << 16) |
                    (((SumGreen + HalfWeightY) / SrcH) << 8) |
                    ((SumBlue + HalfWeightY) / SrcH);
            }
        }
    }
}

static const MO_UINT8* lookup_laffstd_glyph(uint8_t cp437_char)
{
    const MO_UINT8* glyph =
        MoBitmapFontLaffStd.Query(g_Cp437ToUnicode[cp437_char]);
    if (glyph == nullptr)
    {
        glyph = (cp437_char == 0U || cp437_char == 0x20U ||
            cp437_char == 0xFFU)
            ? MoBitmapFontLaffStd.Query(MO_UNICODE_SPACE)
            : MoBitmapFontLaffStd.Query(MO_UNICODE_FULL_BLOCK);
    }
    return glyph;
}

static void ensure_display_size(MO_INT16 width, MO_INT16 height)
{
    if (!display_frame_buffer.Base ||
        g_ActiveDisplayWidth != width ||
        g_ActiveDisplayHeight != height)
    {
        MoRvDisplayCreate(width, height, &display_frame_buffer);
        g_ActiveDisplayWidth = width;
        g_ActiveDisplayHeight = height;
    }
}

static void present_display_frame(void)
{
    MO_INT16 cell_w = MoBitmapFontLaffStd.Size.Width;
    MO_INT16 cell_h = MoBitmapFontLaffStd.Size.Height;
    MO_INT16 text_w = (MO_INT16)(BIOS_TEXT_COLUMNS * cell_w);
    MO_INT16 text_h = (MO_INT16)(BIOS_TEXT_ROWS * cell_h);
    PBIOS_DATA_AREA bda = (PBIOS_DATA_AREA)(mem + BIOS_BDA_PHYSICAL_BASE);
    uint8_t is_graphics = (io_ports[0x3B8] & 2U) ? 1U : 0U;

    if (!is_graphics)
    {
        const uint16_t* vram =
            (const uint16_t*)(mem + BIOS_TEXT_VRAM_PHYSICAL_BASE);
        uint32_t page_base = bda->VideoMemoryWordOffset & 0x3FFFU;
        MO_BOOL blink_on = ((bda->DailyTimerCounter & 8U) == 0U)
            ? MO_TRUE
            : MO_FALSE;
        uint32_t cur_start = (bda->CursorStartScanLine < 8U)
            ? ((uint32_t)bda->CursorStartScanLine * (uint32_t)cell_h) / 8U
            : (uint32_t)(cell_h - 3);
        uint32_t cur_end = (bda->CursorEndScanLine < 8U)
            ? (((uint32_t)bda->CursorEndScanLine + 1U) *
                (uint32_t)cell_h - 1U) / 8U
            : (uint32_t)(cell_h - 1);

        ensure_display_size(text_w, text_h);
        if (!display_frame_buffer.Base)
        {
            return;
        }

        if (cur_end >= (uint32_t)cell_h)
        {
            cur_end = (uint32_t)(cell_h - 1);
        }

        for (uint32_t row = 0U; row < BIOS_TEXT_ROWS; ++row)
        {
            for (uint32_t col = 0U; col < BIOS_TEXT_COLUMNS; ++col)
            {
                uint16_t cell = vram[
                    (page_base + row * BIOS_TEXT_COLUMNS + col) & 0x7FFFU];
                uint8_t ch = (uint8_t)(cell & 0xFFU);
                uint8_t attr = (uint8_t)(cell >> 8);
                MO_UINT32 fg = g_CgaTextPalette[attr & 0x0FU];
                MO_UINT32 bg = g_CgaTextPalette[(attr >> 4) & 0x07U];
                const MO_UINT8* glyph = lookup_laffstd_glyph(ch);
                MO_BOOL draw_cursor = (
                    bda->CursorVisible != 0U &&
                    blink_on &&
                    row == bda->CrtCursorRow &&
                    col == bda->CrtCursorColumn &&
                    cur_start <= cur_end)
                    ? MO_TRUE
                    : MO_FALSE;

                for (uint32_t gy = 0U; gy < (uint32_t)cell_h; ++gy)
                {
                    uint8_t bits = (glyph != nullptr) ? glyph[gy] : 0U;
                    MO_BOOL invert_line = (
                        draw_cursor && gy >= cur_start && gy <= cur_end)
                        ? MO_TRUE
                        : MO_FALSE;
                    PMO_UINT32 dst = (PMO_UINT32)(
                        (PMO_UINT8)display_frame_buffer.Base +
                        (row * (uint32_t)cell_h + gy) *
                        display_frame_buffer.Pitch) +
                        col * (uint32_t)cell_w;

                    for (uint32_t gx = 0U; gx < (uint32_t)cell_w; ++gx)
                    {
                        MO_BOOL pixel_set =
                            ((bits & (uint8_t)(0x80U >> gx)) != 0U)
                                ? MO_TRUE
                                : MO_FALSE;
                        if (invert_line)
                        {
                            pixel_set = pixel_set ? MO_FALSE : MO_TRUE;
                        }
                        dst[gx] = pixel_set ? fg : bg;
                    }
                }
            }
        }

        MoRvDisplayPresent();
        return;
    }

    if (bda->CgaGraphicsModeFlag != 0U)
    {
        const uint8_t* cga_vram = mem + BIOS_TEXT_VRAM_PHYSICAL_BASE;
        const MO_UINT32* pal4 = (bda->VideoMode == 5U)
            ? g_CgaPaletteMode5
            : g_CgaPaletteMode4;
        MO_GRAPHICS_FRAMEBUFFER src_fb = { 0 };
        uint32_t max_cols = (bda->VideoMode == 6U)
            ? BIOS_TEXT_COLUMNS
            : BIOS_CGA_MEDRES_COLUMNS;
        uint32_t scale_x = (bda->VideoMode == 6U) ? 1U : 2U;

        ensure_display_size(text_w, text_h);
        if (!display_frame_buffer.Base)
        {
            return;
        }

        for (uint32_t y = 0U; y < 200U; ++y)
        {
            const uint8_t* src_line = cga_vram +
                ((y & 1U) ? 0x2000U : 0x0000U) + (y >> 1) * 80U;
            PMO_UINT32 dst_line = g_GraphicsRawPixels + y * 640U;

            if (bda->VideoMode == 6U)
            {
                for (uint32_t bx = 0U; bx < 80U; ++bx)
                {
                    uint8_t b = src_line[bx];
                    for (uint32_t bit = 0U; bit < 8U; ++bit)
                    {
                        dst_line[bx * 8U + bit] =
                            ((b & (uint8_t)(0x80U >> bit)) != 0U)
                                ? 0xFFFFFFFFU
                                : 0xFF000000U;
                    }
                }
            }
            else
            {
                for (uint32_t bx = 0U; bx < 80U; ++bx)
                {
                    uint8_t b = src_line[bx];
                    for (uint32_t px = 0U; px < 4U; ++px)
                    {
                        uint8_t idx = (uint8_t)((b >> (6U - px * 2U)) & 3U);
                        MO_UINT32 color = pal4[idx];
                        dst_line[bx * 8U + px * 2U] = color;
                        dst_line[bx * 8U + px * 2U + 1U] = color;
                    }
                }
            }
        }

        src_fb.Base = g_GraphicsRawPixels;
        src_fb.Size.Width = 640;
        src_fb.Size.Height = 200;
        src_fb.Pitch = 640U * sizeof(MO_UINT32);
        MoRvStretchFramebufferBgra32(&display_frame_buffer, &src_fb);

        // Overlay full-height LaffStd glyphs for INT 10h graphics text cells
        // that have not been overwritten in B800 VRAM.
        for (uint32_t row = 0U; row < BIOS_TEXT_ROWS; ++row)
        {
            for (uint32_t col = 0U; col < max_cols; ++col)
            {
                const BIOS_GRAPHICS_TEXT_CELL* gcell =
                    &g_BiosContext.GraphicsTextCells[
                        row * BIOS_TEXT_COLUMNS + col];
                const MO_UINT8* glyph = nullptr;
                MO_UINT32 fg = 0U;

                if (gcell->Valid == 0U ||
                    gcell->VramChecksum != BiosComputeCgaCellSignature(
                        cga_vram,
                        bda->VideoMode,
                        (MO_UINT8)row,
                        (MO_UINT8)col))
                {
                    continue;
                }

                glyph = lookup_laffstd_glyph(gcell->Character);
                fg = (bda->VideoMode == 6U)
                    ? (((gcell->Attribute & 1U) != 0U)
                        ? 0xFFFFFFFFU
                        : 0xFF000000U)
                    : pal4[gcell->Attribute & 3U];

                for (uint32_t gy = 0U; gy < (uint32_t)cell_h; ++gy)
                {
                    uint8_t bits = (glyph != nullptr) ? glyph[gy] : 0U;
                    PMO_UINT32 dst = (PMO_UINT32)(
                        (PMO_UINT8)display_frame_buffer.Base +
                        (row * (uint32_t)cell_h + gy) *
                        display_frame_buffer.Pitch) +
                        col * (uint32_t)cell_w * scale_x;

                    for (uint32_t gx = 0U; gx < (uint32_t)cell_w; ++gx)
                    {
                        MO_BOOL set = ((bits & (uint8_t)(0x80U >> gx)) != 0U)
                            ? MO_TRUE
                            : MO_FALSE;
                        MO_UINT32 out_px = set ? fg : 0xFF000000U;
                        if (scale_x == 2U)
                        {
                            dst[gx * 2U] = out_px;
                            dst[gx * 2U + 1U] = out_px;
                        }
                        else
                        {
                            dst[gx] = out_px;
                        }
                    }
                }
            }
        }

        MoRvDisplayPresent();
        return;
    }

    if (!GRAPHICS_X || !GRAPHICS_Y || GRAPHICS_X > 720U || GRAPHICS_Y > 480U)
    {
        return;
    }

    // Hercules 720x348 graphics stretched vertically to match text height 475
    ensure_display_size((MO_INT16)GRAPHICS_X, text_h);
    if (!display_frame_buffer.Base)
    {
        return;
    }

    vid_mem_base = mem + 0xB0000 + 0x8000 * (io_ports[0x3B8] >> 7);
    for (uint32_t y = 0U; y < GRAPHICS_Y; ++y)
    {
        const uint8_t* hgc_line = vid_mem_base +
            0x2000U * (y & 3U) + (y >> 2) * (GRAPHICS_X / 8U);
        PMO_UINT32 dst_line = g_GraphicsRawPixels + y * GRAPHICS_X;
        for (uint32_t bx = 0U; bx < (GRAPHICS_X / 8U); ++bx)
        {
            uint8_t b = hgc_line[bx];
            for (uint32_t bit = 0U; bit < 8U; ++bit)
            {
                dst_line[bx * 8U + bit] =
                    ((b & (uint8_t)(0x80U >> bit)) != 0U)
                        ? 0xFFFFFFFFU
                        : 0xFF000000U;
            }
        }
    }

    {
        MO_GRAPHICS_FRAMEBUFFER src_fb = { 0 };
        src_fb.Base = g_GraphicsRawPixels;
        src_fb.Size.Width = (MO_INT16)GRAPHICS_X;
        src_fb.Size.Height = (MO_INT16)GRAPHICS_Y;
        src_fb.Pitch = GRAPHICS_X * sizeof(MO_UINT32);
        MoRvStretchFramebufferBgra32(&display_frame_buffer, &src_fb);
    }

    MoRvDisplayPresent();
}

static MO_VOID MOAPI host_bios_put_char(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 Character)
{
    MO_UNREFERENCED_PARAMETER(UserContext);
    (void)_write(1, &Character, 1);
}

static MO_CONST MO_UINT8* MOAPI host_bios_query_glyph(
    _Mo_In_ MO_UINT8 Cp437Character,
    _Mo_Out_ PMO_UINT8 GlyphHeight)
{
    *GlyphHeight = (MO_UINT8)MoBitmapFontLaffStd.Size.Height;
    return lookup_laffstd_glyph(Cp437Character);
}

static MO_VOID MOAPI host_bios_query_rtc(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_Out_ PBIOS_RTC_TIME RtcTime)
{
    time_t clock_buf = 0;
    struct timeb ms_clock;
    struct tm* local_tm = NULL;

    MO_UNREFERENCED_PARAMETER(UserContext);
    memset(RtcTime, 0, sizeof(*RtcTime));
    memset(&ms_clock, 0, sizeof(ms_clock));

    time(&clock_buf);
    ftime(&ms_clock);
    local_tm = localtime(&clock_buf);
    if (local_tm != NULL)
    {
        RtcTime->Year = (MO_UINT16)(1900 + local_tm->tm_year);
        RtcTime->Month = (MO_UINT8)(1 + local_tm->tm_mon);
        RtcTime->Day = (MO_UINT8)local_tm->tm_mday;
        RtcTime->Hours = (MO_UINT8)local_tm->tm_hour;
        RtcTime->Minutes = (MO_UINT8)local_tm->tm_min;
        RtcTime->Seconds = (MO_UINT8)local_tm->tm_sec;
    }
    RtcTime->Milliseconds = (MO_UINT16)ms_clock.millitm;
}

static MO_UINT32 MOAPI host_bios_read_disk(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 DiskBackendIndex,
    _Mo_In_ MO_UINT64 ByteOffset,
    _Mo_InOut_ PMO_UINT8 Buffer,
    _Mo_In_ MO_UINT32 ByteCount)
{
    int fd = (DiskBackendIndex < 2U) ? disk[DiskBackendIndex] : -1;
    int result = 0;

    MO_UNREFERENCED_PARAMETER(UserContext);
    if (fd < 0 || _lseek(fd, (long)ByteOffset, 0) < 0)
    {
        return 0;
    }
    result = _read(fd, Buffer, ByteCount);
    return (result > 0) ? (MO_UINT32)result : 0U;
}

static MO_UINT32 MOAPI host_bios_write_disk(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 DiskBackendIndex,
    _Mo_In_ MO_UINT64 ByteOffset,
    _Mo_InOut_ PMO_UINT8 Buffer,
    _Mo_In_ MO_UINT32 ByteCount)
{
    int fd = (DiskBackendIndex < 2U) ? disk[DiskBackendIndex] : -1;
    int result = 0;

    MO_UNREFERENCED_PARAMETER(UserContext);
    if (fd < 0 || _lseek(fd, (long)ByteOffset, 0) < 0)
    {
        return 0;
    }
    result = _write(fd, Buffer, ByteCount);
    return (result > 0) ? (MO_UINT32)result : 0U;
}

static MO_UINT8 MOAPI host_bios_read_port8(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT16 Port)
{
    MO_UNREFERENCED_PARAMETER(UserContext);
    return io_ports[Port];
}

static MO_VOID MOAPI host_bios_write_port8(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT8 Value)
{
    MO_UNREFERENCED_PARAMETER(UserContext);
    io_ports[Port] = Value;

    if (Port == BIOS_PORT_PPI_SPEAKER)
    {
        io_hi_lo = 0;
        update_pc_speaker();
    }
    else if (Port == BIOS_PORT_HGC_CRTC_DATA)
    {
        if (io_ports[BIOS_PORT_HGC_CRTC_INDEX] == 1U)
        {
            GRAPHICS_X = (uint32_t)Value * 16U;
        }
        else if (io_ports[BIOS_PORT_HGC_CRTC_INDEX] == 6U)
        {
            GRAPHICS_Y = (uint32_t)Value * 4U;
        }
    }
}

static int open_disk_image(const char* path)
{
    int fd = -1;
    if (path == NULL || *path == '\0')
    {
        return -1;
    }
    fd = _open(path, HOST_OPEN_RDWR);
    if (fd < 0)
    {
        fd = _open(path, HOST_OPEN_RDONLY);
    }
    return fd;
}

static int is_legacy_bios_arg(const char* path)
{
    const char* base = path;
    const char* p = path;
    if (path == NULL)
    {
        return 0;
    }
    while (*p != '\0')
    {
        if (*p == '/' || *p == '\\')
        {
            base = p + 1;
        }
        ++p;
    }
    return (strcmp(base, "bios") == 0 || strcmp(base, "bios.bin") == 0);
}

static uint8_t execute_bios_trap(uint8_t trap_slot)
{
    BIOS_REGISTERS bios_regs = { 0 };
    uint32_t stack_flags_addr = SEGREG(REG_SS, REG_SP, 4 +);
    uint8_t action = BIOS_ACTION_IRET;

    bios_regs.Ax = regs16[REG_AX];
    bios_regs.Bx = regs16[REG_BX];
    bios_regs.Cx = regs16[REG_CX];
    bios_regs.Dx = regs16[REG_DX];
    bios_regs.Si = regs16[REG_SI];
    bios_regs.Di = regs16[REG_DI];
    bios_regs.Bp = regs16[REG_BP];
    bios_regs.Sp = regs16[REG_SP];
    bios_regs.Cs = regs16[REG_CS];
    bios_regs.Ds = regs16[REG_DS];
    bios_regs.Es = regs16[REG_ES];
    bios_regs.Ss = regs16[REG_SS];
    bios_regs.Ip = reg_ip;

    if (trap_slot == BIOS_TRAP_SLOT_POST)
    {
        make_flags();
        bios_regs.Flags = (MO_UINT16)scratch_uint;
    }
    else
    {
        bios_regs.Flags = CAST(uint16_t)mem[stack_flags_addr];
    }

    action = BiosDispatchTrap(&g_BiosContext, &bios_regs, trap_slot);

    regs16[REG_AX] = bios_regs.Ax;
    regs16[REG_BX] = bios_regs.Bx;
    regs16[REG_CX] = bios_regs.Cx;
    regs16[REG_DX] = bios_regs.Dx;
    regs16[REG_SI] = bios_regs.Si;
    regs16[REG_DI] = bios_regs.Di;
    regs16[REG_BP] = bios_regs.Bp;
    regs16[REG_DS] = bios_regs.Ds;
    regs16[REG_ES] = bios_regs.Es;

    if (action == BIOS_ACTION_IRET)
    {
        CAST(uint16_t)mem[stack_flags_addr] = bios_regs.Flags;
    }
    else if (action == BIOS_ACTION_JUMP)
    {
        regs16[REG_SS] = bios_regs.Ss;
        regs16[REG_SP] = bios_regs.Sp;
        regs16[REG_CS] = bios_regs.Cs;
        reg_ip = bios_regs.Ip;
        if (trap_slot == BIOS_TRAP_SLOT_POST || trap_slot == 0x19U)
        {
            set_flags(bios_regs.Flags);
        }
    }
    else if (action == BIOS_ACTION_WAIT)
    {
        regs8[FLAG_IF] = 1;
        int8_asap = 1;
        if ((g_WaitFrameDivider++ & 0x0FU) == 0U)
        {
            present_display_frame();
        }
        host_sleep_one_ms();
    }

    return action;
}

int main_8086tiny(int argc, char **argv)
{
    const char* fd_path = NULL;
    const char* hd_path = NULL;
    uint8_t boot_drive = BIOS_DRIVE_NUMBER_FLOPPY;
    uint32_t hd_total_sectors = 0U;
    int arg_start = 1;
    BIOS_HOST_CALLBACKS callbacks =
    {
        nullptr,
        host_bios_put_char,
        host_bios_query_glyph,
        host_bios_query_rtc,
        host_bios_read_disk,
        host_bios_write_disk,
        host_bios_read_port8,
        host_bios_write_port8
    };

    memset(mem, 0, sizeof(mem));
    memset(io_ports, 0, sizeof(io_ports));
    disk[0] = -1;
    disk[1] = -1;
    g_ActiveDisplayWidth = 0;
    g_ActiveDisplayHeight = 0;
    g_WaitFrameDivider = 0U;

    init_instruction_tables();

    if (argc > 2 && is_legacy_bios_arg(argv[1]))
    {
        arg_start = 2;
    }
    if (argc > arg_start)
    {
        if (argv[arg_start][0] == '@' && (argc == arg_start + 1))
        {
            hd_path = argv[arg_start] + 1;
            boot_drive = BIOS_DRIVE_NUMBER_HARD_DISK;
        }
        else
        {
            fd_path = argv[arg_start];
            if (argc > arg_start + 1)
            {
                hd_path = argv[arg_start + 1];
                if (hd_path[0] == '@')
                {
                    ++hd_path;
                    boot_drive = BIOS_DRIVE_NUMBER_HARD_DISK;
                }
            }
        }
    }

    disk[BIOS_DISK_BACKEND_FLOPPY] = open_disk_image(fd_path);
    disk[BIOS_DISK_BACKEND_HARD_DISK] = open_disk_image(hd_path);
    if (disk[BIOS_DISK_BACKEND_HARD_DISK] >= 0)
    {
        long end_pos = _lseek(disk[BIOS_DISK_BACKEND_HARD_DISK], 0, 2);
        if (end_pos > 0)
        {
            hd_total_sectors = (uint32_t)((unsigned long)end_pos >> 9);
        }
    }

    BiosInitializeRom(
        &g_BiosContext,
        mem,
        &callbacks,
        boot_drive,
        hd_total_sectors);

    regs16 = (uint16_t*)(regs8 = mem + REGS_BASE);
    regs16[REG_ZERO] = 0;
    regs8[FLAG_XF] = 0;
    regs8[FLAG_TF] = 0;
    regs8[REG_DL] = boot_drive;

    regs16[REG_CS] = 0xFFFF;
    reg_ip = 0x0000;
    regs16[REG_SS] = 0x0000;
    regs16[REG_SP] = BIOS_BOOT_SECTOR_OFFSET;

    present_display_frame();

    for (;
        !MoRvDisplayIsClosed() &&
        (opcode_stream = mem + 16 * regs16[REG_CS] + reg_ip,
        opcode_stream != mem);)
    {
        set_opcode(*opcode_stream);

        i_w = (i_reg4bit = raw_opcode_id & 7) & 1;
        i_d = i_reg4bit / 2 & 1;

        i_data0 = CAST(int16_t)opcode_stream[1];
        i_data1 = CAST(int16_t)opcode_stream[2];
        i_data2 = CAST(int16_t)opcode_stream[3];

        if (seg_override_en)
            seg_override_en--;
        if (rep_override_en)
            rep_override_en--;

        if (i_mod_size)
        {
            i_mod = (i_data0 & 0xFF) >> 6;
            i_rm = i_data0 & 7;
            i_reg = i_data0 / 8 & 7;

            if ((!i_mod && i_rm == 6) || (i_mod == 2))
                i_data2 = CAST(int16_t)opcode_stream[4];
            else if (i_mod != 1)
                i_data2 = i_data1;
            else
                i_data1 = (int8_t)i_data1;

            DECODE_RM_REG;
        }

        switch (xlat_opcode_id)
        {
            OPCODE_CHAIN 0:
                scratch_uchar = raw_opcode_id / 2 & 7;
                reg_ip += (int8_t)i_data0 * (
                    i_w ^ (
                        regs8[bios_table_lookup[
                            TABLE_COND_JUMP_DECODE_A][scratch_uchar]] ||
                        regs8[bios_table_lookup[
                            TABLE_COND_JUMP_DECODE_B][scratch_uchar]] ||
                        regs8[bios_table_lookup[
                            TABLE_COND_JUMP_DECODE_C][scratch_uchar]] ^
                        regs8[bios_table_lookup[
                            TABLE_COND_JUMP_DECODE_D][scratch_uchar]]))
            OPCODE 1:
                i_w = !!(raw_opcode_id & 8);
                R_M_OP(mem[GET_REG_ADDR(i_reg4bit)], =, i_data0)
            OPCODE 3:
                R_M_PUSH(regs16[i_reg4bit])
            OPCODE 4:
                R_M_POP(regs16[i_reg4bit])
            OPCODE 2:
                i_w = 1;
                i_d = 0;
                i_reg = i_reg4bit;
                DECODE_RM_REG;
                i_reg = extra
            OPCODE_CHAIN 5:
                if (i_reg < 2)
                    MEM_OP(
                        op_from_addr,
                        += 1 - 2 * i_reg +,
                        REGS_BASE + 2 * REG_ZERO),
                    op_source = 1,
                    set_AF_OF_arith(),
                    set_OF(op_dest + 1 - i_reg == 1 << (TOP_BIT - 1)),
                    (xlat_opcode_id == 5) &&
                        (set_opcode(0x10), 0);
                else if (i_reg != 6)
                    i_reg - 3 || R_M_PUSH(regs16[REG_CS]),
                    i_reg & 2 && R_M_PUSH(
                        reg_ip + 2 +
                        i_mod * (i_mod != 3) +
                        2 * (!i_mod && i_rm == 6)),
                    i_reg & 1 && (
                        regs16[REG_CS] = CAST(int16_t)mem[
                            op_from_addr + 2]),
                    R_M_OP(reg_ip, =, mem[op_from_addr]),
                    set_opcode(0x9A);
                else
                    R_M_PUSH(mem[rm_addr])
            OPCODE 6:
                op_to_addr = op_from_addr;

                switch (i_reg)
                {
                    OPCODE_CHAIN 0:
                        set_opcode(0x20);
                        reg_ip += i_w + 1;
                        R_M_OP(mem[op_to_addr], &, i_data2)
                    OPCODE 2:
                        OP(=~)
                    OPCODE 3:
                        OP(=-);
                        op_dest = 0;
                        set_opcode(0x28);
                        set_CF(op_result > op_dest)
                    OPCODE 4:
                        i_w
                            ? MUL_MACRO(uint16_t, regs16)
                            : MUL_MACRO(uint8_t, regs8)
                    OPCODE 5:
                        i_w
                            ? MUL_MACRO(int16_t, regs16)
                            : MUL_MACRO(int8_t, regs8)
                    OPCODE 6:
                        i_w
                            ? DIV_MACRO(uint16_t, uint32_t, regs16)
                            : DIV_MACRO(uint8_t, uint16_t, regs8)
                    OPCODE 7:
                        i_w
                            ? DIV_MACRO(int16_t, int32_t, regs16)
                            : DIV_MACRO(int8_t, int16_t, regs8);
                }
            OPCODE 7:
                rm_addr = REGS_BASE;
                i_data2 = i_data0;
                i_mod = 3;
                i_reg = extra;
                reg_ip--;
            OPCODE_CHAIN 8:
                op_to_addr = rm_addr;
                regs16[REG_SCRATCH] = (i_d |= !i_w) ? (int8_t)i_data2 : i_data2;
                op_from_addr = REGS_BASE + 2 * REG_SCRATCH;
                reg_ip += !i_d + 1;
                set_opcode(0x08 * (extra = i_reg));
            OPCODE_CHAIN 9:
                switch (extra)
                {
                    OPCODE_CHAIN 0:
                        OP(+=),
                        set_CF(op_result < op_dest)
                    OPCODE 1:
                        OP(|=)
                    OPCODE 2:
                        ADC_SBB_MACRO(+)
                    OPCODE 3:
                        ADC_SBB_MACRO(-)
                    OPCODE 4:
                        OP(&=)
                    OPCODE 5:
                        OP(-=),
                        set_CF(op_result > op_dest)
                    OPCODE 6:
                        OP(^=)
                    OPCODE 7:
                        OP(-),
                        set_CF(op_result > op_dest)
                    OPCODE 8:
                        OP(=);
                }
            OPCODE 10:
                if (!i_w)
                    i_w = 1,
                    i_reg += 8,
                    DECODE_RM_REG,
                    OP(=);
                else if (!i_d)
                    seg_override_en = 1,
                    seg_override = REG_ZERO,
                    DECODE_RM_REG,
                    R_M_OP(mem[op_from_addr], =, rm_addr);
                else
                    R_M_POP(mem[rm_addr])
            OPCODE 11:
                i_mod = i_reg = 0;
                i_rm = 6;
                i_data1 = i_data0;
                DECODE_RM_REG;
                MEM_OP(op_from_addr, =, op_to_addr)
            OPCODE 12:
                scratch2_uint = SIGN_OF(mem[rm_addr]),
                scratch_uint = extra
                    ? ++reg_ip, (int8_t)i_data1
                    : i_d
                        ? 31 & regs8[REG_CL]
                        : 1;
                if (scratch_uint)
                {
                    if (i_reg < 4)
                        scratch_uint %= i_reg / 2 + TOP_BIT,
                        R_M_OP(scratch2_uint, =, mem[rm_addr]);
                    if (i_reg & 1)
                        R_M_OP(mem[rm_addr], >>=, scratch_uint);
                    else
                        R_M_OP(mem[rm_addr], <<=, scratch_uint);
                    if (i_reg > 3)
                        set_opcode(0x10);
                    if (i_reg > 4)
                        set_CF(op_dest >> (scratch_uint - 1) & 1);
                }

                switch (i_reg)
                {
                    OPCODE_CHAIN 0:
                        R_M_OP(
                            mem[rm_addr],
                            += ,
                            scratch2_uint >> (TOP_BIT - scratch_uint));
                        set_OF(SIGN_OF(op_result) ^ set_CF(op_result & 1))
                    OPCODE 1:
                        scratch2_uint &= (1 << scratch_uint) - 1,
                        R_M_OP(
                            mem[rm_addr],
                            += ,
                            scratch2_uint << (TOP_BIT - scratch_uint));
                        set_OF(
                            SIGN_OF(op_result * 2) ^ set_CF(SIGN_OF(op_result)))
                    OPCODE 2:
                        R_M_OP(
                            mem[rm_addr],
                            += (regs8[FLAG_CF] << (scratch_uint - 1)) + ,
                            scratch2_uint >> (1 + TOP_BIT - scratch_uint));
                        set_OF(
                            SIGN_OF(op_result) ^ set_CF(
                                scratch2_uint & 1 << (TOP_BIT - scratch_uint)))
                    OPCODE 3:
                        R_M_OP(
                            mem[rm_addr],
                            += (regs8[FLAG_CF] << (TOP_BIT - scratch_uint)) + ,
                            scratch2_uint << (1 + TOP_BIT - scratch_uint));
                        set_CF(scratch2_uint & 1 << (scratch_uint - 1));
                        set_OF(SIGN_OF(op_result) ^ SIGN_OF(op_result * 2))
                    OPCODE 4:
                        set_OF(
                            SIGN_OF(op_result) ^ set_CF(
                                SIGN_OF(op_dest << (scratch_uint - 1))))
                    OPCODE 5:
                        set_OF(SIGN_OF(op_dest))
                    OPCODE 7:
                        scratch_uint < TOP_BIT || set_CF(scratch2_uint);
                        set_OF(0);
                        R_M_OP(
                            mem[rm_addr],
                            +=,
                            scratch2_uint *=
                                ~(((1 << TOP_BIT) - 1) >> scratch_uint));
                }
            OPCODE 13:
                scratch_uint = !!--regs16[REG_CX];

                switch (i_reg4bit)
                {
                    OPCODE_CHAIN 0:
                        scratch_uint &= !regs8[FLAG_ZF]
                    OPCODE 1:
                        scratch_uint &= regs8[FLAG_ZF]
                    OPCODE 3:
                        scratch_uint = !++regs16[REG_CX];
                }
                reg_ip += scratch_uint * (int8_t)i_data0
            OPCODE 14:
                reg_ip += 3 - i_d;
                if (!i_w)
                {
                    if (i_d)
                        reg_ip = 0,
                        regs16[REG_CS] = i_data2;
                    else
                        R_M_PUSH(reg_ip);
                }
                reg_ip += i_d && i_w ? (int8_t)i_data0 : i_data0
            OPCODE 15:
                MEM_OP(op_from_addr, &, op_to_addr)
            OPCODE 16:
                i_w = 1;
                op_to_addr = REGS_BASE;
                op_from_addr = GET_REG_ADDR(i_reg4bit);
            OPCODE_CHAIN 24:
                if (op_to_addr != op_from_addr)
                    OP(^=),
                    MEM_OP(op_from_addr, ^=, op_to_addr),
                    OP(^=)
            OPCODE 17:
                scratch2_uint = seg_override_en ? seg_override : REG_DS;

                for (scratch_uint = rep_override_en ? regs16[REG_CX] : 1;
                    scratch_uint;
                    scratch_uint--)
                {
                    MEM_OP(
                        extra < 2 ? SEGREG(REG_ES, REG_DI,) : REGS_BASE,
                        =,
                        extra & 1 ? REGS_BASE : SEGREG(scratch2_uint, REG_SI,)),
                    extra & 1 || INDEX_INC(REG_SI),
                    extra & 2 || INDEX_INC(REG_DI);
                }

                if (rep_override_en)
                    regs16[REG_CX] = 0
            OPCODE 18:
                scratch2_uint = seg_override_en ? seg_override : REG_DS;

                if ((scratch_uint = rep_override_en ? regs16[REG_CX] : 1))
                {
                    for (; scratch_uint; rep_override_en || scratch_uint--)
                    {
                        MEM_OP(
                            extra ? REGS_BASE : SEGREG(scratch2_uint, REG_SI,),
                            -,
                            SEGREG(REG_ES, REG_DI,)),
                        extra || INDEX_INC(REG_SI),
                        INDEX_INC(REG_DI),
                        rep_override_en &&
                            !(--regs16[REG_CX] &&
                                (!op_result == rep_mode)) && (scratch_uint = 0);
                    }

                    set_flags_type = FLAGS_UPDATE_SZP | FLAGS_UPDATE_AO_ARITH;
                    set_CF(op_result > op_dest);
                }
            OPCODE 19: // RET|RETF|IRET
                if (extra & 2)
                {
                    uint32_t phys_ip = 16U * regs16[REG_CS] + reg_ip;
                    if (phys_ip >= BIOS_IRET_TRAP_PHYSICAL_BASE &&
                        phys_ip < (BIOS_IRET_TRAP_PHYSICAL_BASE +
                            BIOS_IRET_TRAP_COUNT))
                    {
                        uint8_t action = execute_bios_trap(
                            (uint8_t)(phys_ip - BIOS_IRET_TRAP_PHYSICAL_BASE));
                        if (action != BIOS_ACTION_IRET)
                        {
                            break;
                        }
                    }
                }
                i_d = i_w;
                R_M_POP(reg_ip);
                if (extra)
                    R_M_POP(regs16[REG_CS]);
                if (extra & 2)
                    set_flags(R_M_POP(scratch_uint));
                else if (!i_d)
                    regs16[REG_SP] += i_data0
            OPCODE 20: // MOV r/m, immed
                R_M_OP(mem[op_from_addr], =, i_data2)
            OPCODE 21: // IN AL/AX, DX/imm8
                io_ports[0x20] = 0; // PIC EOI
                io_ports[0x42] = --io_ports[0x40];
                io_ports[0x3DA] ^= 9; // CGA refresh
                scratch_uint = extra ? regs16[REG_DX] : (uint8_t)i_data0;
                scratch_uint == 0x60 && (io_ports[0x64] = 0);
                scratch_uint == 0x3D5
                    && (io_ports[0x3D4] >> 1 == 7)
                    && (io_ports[0x3D5] = (
                        (mem[0x49E] * 80 + mem[0x49D] + CAST(int16_t)mem[0x4AD])
                        & (io_ports[0x3D4] & 1 ? 0xFF : 0xFF00))
                        >> (io_ports[0x3D4] & 1 ? 0 : 8));
                if (scratch_uint == BIOS_PORT_VBIOS_PACKET && i_w)
                {
                    regs16[REG_AX] = BiosVbiosPortReadWord(&g_BiosContext);
                }
                else
                {
                    R_M_OP(regs8[REG_AL], =, io_ports[scratch_uint]);
                }
            OPCODE 22: // OUT DX/imm8, AL/AX
                scratch_uint = extra ? regs16[REG_DX] : (uint8_t)i_data0;
                if (scratch_uint == BIOS_PORT_VBIOS_PACKET)
                {
                    if (i_w)
                    {
                        BiosVbiosPortWriteWord(&g_BiosContext, regs16[REG_AX]);
                    }
                    else
                    {
                        BiosVbiosPortWriteByte(&g_BiosContext, regs8[REG_AL]);
                    }
                    break;
                }

                R_M_OP(io_ports[scratch_uint], =, regs8[REG_AL]);

                if (scratch_uint == 0x61)
                {
                    io_hi_lo = 0;
                    update_pc_speaker();
                }

                if ((scratch_uint == 0x40 || scratch_uint == 0x42) &&
                    (io_ports[0x43] & 6))
                {
                    io_hi_lo ^= 1;
                    mem[0x469 + scratch_uint - io_hi_lo] = regs8[REG_AL];

                    if (scratch_uint == 0x42 && !io_hi_lo)
                        update_pc_speaker();
                }

                if (scratch_uint == 0x43)
                {
                    io_hi_lo = 0;

                    if (regs8[REG_AL] >> 6 == 2)
                    {
                        pc_speaker_mode_enabled =
                            ((regs8[REG_AL] & 0xF7) == 0xB6);

                        update_pc_speaker();
                    }
                }

                scratch_uint == 0x3D5
                    && (io_ports[0x3D4] >> 1 == 6)
                    && (mem[0x4AD + !(io_ports[0x3D4] & 1)] = regs8[REG_AL]);
                scratch_uint == 0x3D5
                    && (io_ports[0x3D4] >> 1 == 7)
                    && (scratch2_uint = (
                        (mem[0x49E] * 80 + mem[0x49D] + CAST(int16_t)mem[0x4AD])
                        & (io_ports[0x3D4] & 1 ? 0xFF00 : 0xFF))
                        + (regs8[REG_AL] << (io_ports[0x3D4] & 1 ? 0 : 8))
                        - CAST(int16_t)mem[0x4AD],
                        mem[0x49D] = scratch2_uint % 80,
                        mem[0x49E] = scratch2_uint / 80);
                scratch_uint == 0x3B5
                    && io_ports[0x3B4] == 1
                    && (GRAPHICS_X = regs8[REG_AL] * 16);
                scratch_uint == 0x3B5
                    && io_ports[0x3B4] == 6
                    && (GRAPHICS_Y = regs8[REG_AL] * 4);
            OPCODE 23: // REPxx
                rep_override_en = 2;
                rep_mode = i_w;
                seg_override_en && seg_override_en++
            OPCODE 25: // PUSH reg
                R_M_PUSH(regs16[extra])
            OPCODE 26: // POP reg
                R_M_POP(regs16[extra])
            OPCODE 27: // xS: segment overrides
                seg_override_en = 2;
                seg_override = extra;
                rep_override_en && rep_override_en++
            OPCODE 28: // DAA/DAS
                i_w = 0;
                extra ? DAA_DAS(-=, >=, 0xFF, 0x99) : DAA_DAS(+=, <, 0xF0, 0x90)
            OPCODE 29: // AAA/AAS
                op_result = AAA_AAS(extra - 1)
            OPCODE 30: // CBW
                regs8[REG_AH] = -SIGN_OF(regs8[REG_AL])
            OPCODE 31: // CWD
                regs16[REG_DX] = -SIGN_OF(regs16[REG_AX])
            OPCODE 32: // CALL FAR imm16:imm16
                R_M_PUSH(regs16[REG_CS]);
                R_M_PUSH(reg_ip + 5);
                regs16[REG_CS] = i_data2;
                reg_ip = i_data0
            OPCODE 33: // PUSHF
                make_flags();
                R_M_PUSH(scratch_uint)
            OPCODE 34: // POPF
                set_flags(R_M_POP(scratch_uint))
            OPCODE 35: // SAHF
                make_flags();
                set_flags((scratch_uint & 0xFF00) + regs8[REG_AH])
            OPCODE 36: // LAHF
                make_flags(),
                regs8[REG_AH] = scratch_uint
            OPCODE 37: // LES|LDS reg, r/m
                i_w = i_d = 1;
                DECODE_RM_REG;
                OP(=);
                MEM_OP(REGS_BASE + extra, =, rm_addr + 2)
            OPCODE 38: // INT 3
                ++reg_ip;
                pc_interrupt(3)
            OPCODE 39: // INT imm8
                reg_ip += 2;
                pc_interrupt(i_data0)
            OPCODE 40: // INTO
                ++reg_ip;
                regs8[FLAG_OF] && pc_interrupt(4)
            OPCODE 41: // AAM
                if (i_data0 &= 0xFF)
                    regs8[REG_AH] = regs8[REG_AL] / i_data0,
                    op_result = regs8[REG_AL] %= i_data0;
                else
                    pc_interrupt(0)
            OPCODE 42: // AAD
                i_w = 0;
                regs16[REG_AX] =
                    op_result = 0xFF & (regs8[REG_AL] + i_data0 * regs8[REG_AH])
            OPCODE 43: // SALC
                regs8[REG_AL] = -regs8[FLAG_CF]
            OPCODE 44: // XLAT
                regs8[REG_AL] = mem[SEGREG(
                    seg_override_en ? seg_override : REG_DS,
                    REG_BX,
                    regs8[REG_AL] +)]
            OPCODE 45: // CMC
                regs8[FLAG_CF] ^= 1
            OPCODE 46: // CLC|STC|CLI|STI|CLD|STD
                regs8[extra / 2] = extra & 1
            OPCODE 47: // TEST AL/AX, immed
                R_M_OP(regs8[REG_AL], &, i_data0);
        }

        reg_ip += (i_mod * (i_mod != 3) + 2 * (!i_mod && i_rm == 6))
            * i_mod_size
            + bios_table_lookup[TABLE_BASE_INST_SIZE][raw_opcode_id]
            + bios_table_lookup[TABLE_I_W_SIZE][raw_opcode_id] * (i_w + 1);

        if (set_flags_type & FLAGS_UPDATE_SZP)
        {
            regs8[FLAG_SF] = SIGN_OF(op_result);
            regs8[FLAG_ZF] = !op_result;
            regs8[FLAG_PF] = bios_table_lookup[
                TABLE_PARITY_FLAG][(uint8_t)op_result];

            if (set_flags_type & FLAGS_UPDATE_AO_ARITH)
                set_AF_OF_arith();
            if (set_flags_type & FLAGS_UPDATE_OC_LOGIC)
                set_CF(0), set_OF(0);
        }

        if (!(++inst_counter % KEYBOARD_TIMER_UPDATE_DELAY))
            int8_asap = 1;

        if (!(inst_counter % GRAPHICS_UPDATE_DELAY))
        {
            present_display_frame();
        }

        if (trap_flag)
            pc_interrupt(1);

        trap_flag = regs8[FLAG_TF];

        if (int8_asap &&
            !seg_override_en &&
            !rep_override_en &&
            regs8[FLAG_IF] &&
            !regs8[FLAG_TF])
        {
            MO_UINT16 key_event = 0;

            pc_interrupt(0xA);
            int8_asap = 0;

            if (MoRvDisplayReadKey(&key_event))
            {
                CAST(uint16_t)mem[0x4A6] = key_event;
                pc_interrupt(7);
            }
        }
    }

    if (display_frame_buffer.Base)
    {
        MoRvDisplayDestroy();
        display_frame_buffer.Base = nullptr;
    }

    for (int i = 0; i < 2; ++i)
    {
        if (disk[i] >= 0)
        {
            _close(disk[i]);
            disk[i] = -1;
        }
    }

    return 0;
}
