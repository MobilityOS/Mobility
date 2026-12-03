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

MO_EXTERN_C MO_VOID MOAPI MoRvDisplayDestroy(MO_VOID);

#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/timeb.h>

#ifdef _WIN32
#include <Windows.h>
#include <conio.h>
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
#define _kbhit() (0)
#define _getch() (0)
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
uint32_t pixel_colors[16];
uint32_t rgb332_colors[256];

int32_t op_result;
int disk[2] = { -1, -1 };
int32_t scratch_int;

MO_GRAPHICS_FRAMEBUFFER display_frame_buffer;
BIOS_CONTEXT g_BiosContext;

uint16_t vid_addr_lookup[VIDEO_RAM_SIZE];

uint16_t cga_colors[4] =
{
    0,      /* Black */
    0x1F1F, /* Cyan */
    0xE3E3, /* Magenta */
    0xFFFF  /* White */
};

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

static MO_VOID MOAPI host_bios_put_char(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 Character)
{
    MO_UNREFERENCED_PARAMETER(UserContext);
    (void)_write(1, &Character, 1);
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
    else if (Port == BIOS_PORT_HGC_MODE &&
        (Value & 2U) == 0U &&
        display_frame_buffer.Base != nullptr)
    {
        MoRvDisplayDestroy();
        display_frame_buffer.Base = nullptr;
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

    for (;
        opcode_stream = mem + 16 * regs16[REG_CS] + reg_ip,
        opcode_stream != mem;)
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
            if (io_ports[0x3B8] & 2)
            {
                if (!display_frame_buffer.Base)
                {
                    for (uint32_t i = 0; i < 256; ++i)
                    {
                        uint8_t red = (uint8_t)((i >> 5) & 7);
                        uint8_t green = (uint8_t)((i >> 2) & 7);
                        uint8_t blue = (uint8_t)(i & 3);

                        red = (uint8_t)((red << 5) | (red << 2) | (red >> 1));
                        green = (uint8_t)(
                            (green << 5) | (green << 2) | (green >> 1));
                        blue = (uint8_t)(blue * 85);

                        rgb332_colors[i] =
                            (MO_UINT32_C(0xFF) << 24) |
                            ((MO_UINT32)red << 16) |
                            ((MO_UINT32)green << 8) |
                            (MO_UINT32)blue;
                    }

                    for (uint32_t i = 0; i < 16; ++i)
                    {
                        pixel_colors[i] = mem[0x4AC]
                            ? (uint32_t)cga_colors[(i & 12) >> 2] +
                            ((uint32_t)cga_colors[i & 3] << 16)
                            : UINT32_C(0xFF) * (
                                ((uint32_t)(i & 1) << 24) +
                                ((uint32_t)(i & 2) << 15) +
                                ((uint32_t)(i & 4) << 6) +
                                ((uint32_t)(i & 8) >> 3));
                    }

                    for (uint32_t i = 0;
                        i < GRAPHICS_X * GRAPHICS_Y / 4;
                        ++i)
                    {
                        vid_addr_lookup[i] =
                            i / GRAPHICS_X * (GRAPHICS_X / 8) +
                            (i / 2) % (GRAPHICS_X / 8) +
                            0x2000 * (
                                mem[0x4AC]
                                ? (2 * i / GRAPHICS_X) % 2
                                : (4 * i / GRAPHICS_X) % 4);
                    }

                    MoRvDisplayCreate(
                        (MO_INT16)GRAPHICS_X,
                        (MO_INT16)GRAPHICS_Y,
                        &display_frame_buffer);
                }

                vid_mem_base =
                    mem +
                    0xB0000 +
                    0x8000 * (
                        mem[0x4AC]
                        ? 1
                        : io_ports[0x3B8] >> 7);

                uint32_t pixel_group_count = GRAPHICS_X * GRAPHICS_Y / 4;
                uint32_t pixel_groups_per_line = GRAPHICS_X / 4;

                for (uint32_t i = 0; i < pixel_group_count; ++i)
                {
                    uint32_t packed_colors =
                        pixel_colors[
                            15 & (
                                vid_mem_base[vid_addr_lookup[i]] >>
                                (4 * !(i & 1)))];

                    PMO_UINT32 destination =
                        (PMO_UINT32)(
                            (PMO_UINT8)display_frame_buffer.Base +
                            (i / pixel_groups_per_line) *
                            display_frame_buffer.Pitch) +
                        (i % pixel_groups_per_line) * 4;

                    destination[0] =
                        rgb332_colors[(uint8_t)(packed_colors >> 0)];
                    destination[1] =
                        rgb332_colors[(uint8_t)(packed_colors >> 8)];
                    destination[2] =
                        rgb332_colors[(uint8_t)(packed_colors >> 16)];
                    destination[3] =
                        rgb332_colors[(uint8_t)(packed_colors >> 24)];
                }

                MoRvDisplayPresent();
            }
            else if (display_frame_buffer.Base)
            {
                MoRvDisplayDestroy();
                display_frame_buffer.Base = nullptr;
            }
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
            pc_interrupt(0xA);
            int8_asap = 0;

            if (display_frame_buffer.Base)
            {
                MO_UINT16 key_event = 0;

                if (MoRvDisplayReadKey(&key_event))
                {
                    CAST(uint16_t)mem[0x4A6] = key_event;
                    pc_interrupt(7);
                }
            }
            else if (_kbhit())
            {
                mem[0x4A6] = _getch();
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
