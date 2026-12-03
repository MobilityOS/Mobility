/*
 * PROJECT:    Mobility.Retrovisor.Windows
 * FILE:       Bios.h
 * PURPOSE:    Zero-assembly C HLE System BIOS and VBIOS interface definitions
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#ifndef MOBILITY_RETROVISOR_BIOS_H
#define MOBILITY_RETROVISOR_BIOS_H

#include <Mile.Mobility.Portable.Types.h>

// ============================================================================
// Section 1: BIOS Hardware Addresses, Ports, Flags, and Action Constants
// ============================================================================

#define BIOS_IVT_PHYSICAL_BASE 0x00000U
#define BIOS_IVT_VECTOR_COUNT 256U
#define BIOS_BDA_SEGMENT 0x0040U
#define BIOS_BDA_PHYSICAL_BASE 0x00400U
#define BIOS_BOOT_SECTOR_SEGMENT 0x0000U
#define BIOS_BOOT_SECTOR_OFFSET 0x7C00U
#define BIOS_BOOT_SECTOR_PHYSICAL_BASE 0x07C00U
#define BIOS_TEXT_VRAM_SEGMENT 0xB800U
#define BIOS_TEXT_VRAM_PHYSICAL_BASE 0xB8000U
#define BIOS_VBIOS_ROM_SEGMENT 0xC000U
#define BIOS_VBIOS_ROM_PHYSICAL_BASE 0xC0000U
#define BIOS_VBIOS_ROM_SIZE 0x08000U
#define BIOS_SYSTEM_ROM_SEGMENT 0xF000U
#define BIOS_SYSTEM_ROM_PHYSICAL_BASE 0xF0000U
#define BIOS_SYSTEM_ROM_SIZE 0x10000U

#define BIOS_VBIOS_OEM_SIGNATURE_OFFSET 0x001EU
#define BIOS_VBIOS_INT10_STUB_OFFSET 0x0040U

#define BIOS_INT41_OFFSET 0xE401U
#define BIOS_ROM_CONFIG_OFFSET 0xE6F5U
#define BIOS_INT1E_18SPT_OFFSET 0xEFC7U
#define BIOS_INT1E_9SPT_OFFSET 0xEFD2U
#define BIOS_INT1F_FONT_OFFSET 0xF400U
#define BIOS_IRET_TRAP_OFFSET 0xF800U
#define BIOS_IRET_TRAP_PHYSICAL_BASE 0xFF800U
#define BIOS_IRET_TRAP_COUNT 256U
#define BIOS_TRAP_SLOT_POST 0x80U
#define BIOS_CGA_FONT_OFFSET 0xFA6EU
#define BIOS_CGA_FONT_HALF_SIZE 0x0400U
#define BIOS_RESET_VECTOR_OFFSET 0xFFF0U

#define BIOS_TEXT_COLUMNS 80U
#define BIOS_CGA_MEDRES_COLUMNS 40U
#define BIOS_TEXT_ROWS 25U
#define BIOS_TEXT_CELL_COUNT (BIOS_TEXT_COLUMNS * BIOS_TEXT_ROWS)
#define BIOS_SECTOR_SIZE 512U

#define BIOS_DEFAULT_EQUIPMENT_WORD 0x0021U
#define BIOS_DEFAULT_CONVENTIONAL_KB 0x0280U
#define BIOS_DEFAULT_SOFT_RESET_FLAG 0x1234U
#define BIOS_KEYBOARD_BUFFER_START_OFFSET 0x001EU
#define BIOS_KEYBOARD_BUFFER_END_OFFSET 0x003EU

#define BIOS_FLAG_CF 0x0001U
#define BIOS_FLAG_ZF 0x0040U
#define BIOS_FLAG_IF 0x0200U

#define BIOS_PORT_PIT_CHANNEL0 0x0040U
#define BIOS_PORT_PIT_CHANNEL2 0x0042U
#define BIOS_PORT_KBD_DATA 0x0060U
#define BIOS_PORT_PPI_SPEAKER 0x0061U
#define BIOS_PORT_PPI_PARITY 0x0062U
#define BIOS_PORT_KBD_STATUS 0x0064U
#define BIOS_PORT_HGC_CRTC_INDEX 0x03B4U
#define BIOS_PORT_HGC_CRTC_DATA 0x03B5U
#define BIOS_PORT_HGC_MODE 0x03B8U
#define BIOS_PORT_HGC_STATUS 0x03BAU
#define BIOS_PORT_LPT1_DATA 0x03BCU
#define BIOS_PORT_VBIOS_PACKET 0x03D6U
#define BIOS_PORT_CGA_STATUS 0x03DAU

#define BIOS_VBIOS_SYNC_MAGIC 0x5AU
#define BIOS_VBIOS_PACKET_WORD_COUNT 10U

#define BIOS_DRIVE_NUMBER_FLOPPY 0x00U
#define BIOS_DRIVE_NUMBER_HARD_DISK 0x80U
#define BIOS_DISK_BACKEND_HARD_DISK 0U
#define BIOS_DISK_BACKEND_FLOPPY 1U

#define BIOS_ACTION_IRET 0U
#define BIOS_ACTION_JUMP 1U
#define BIOS_ACTION_WAIT 2U

#define BIOS_PENDING_SCANCODE_CAPACITY 16U

// ============================================================================
// Section 2: Standard PC / 8086tiny BIOS Structures and Runtime Context
// ============================================================================

#pragma pack(push, 1)

typedef struct _BIOS_REAL_MODE_VECTOR
{
    MO_UINT16 Offset;
    MO_UINT16 Segment;
} BIOS_REAL_MODE_VECTOR, *PBIOS_REAL_MODE_VECTOR;
MO_C_STATIC_ASSERT(sizeof(BIOS_REAL_MODE_VECTOR) == 4);

typedef struct _BIOS_DATA_AREA
{
    MO_UINT16 ComPortAddresses[4];          // 0x00
    MO_UINT16 LptPortAddresses[4];          // 0x08
    MO_UINT16 EquipmentWord;                // 0x10
    MO_UINT8 Reserved12;                    // 0x12
    MO_UINT16 ConventionalMemoryKilobytes;  // 0x13
    MO_UINT8 Reserved15[2];                 // 0x15
    MO_UINT8 KeyboardFlags1;                // 0x17
    MO_UINT8 KeyboardFlags2;                // 0x18
    MO_UINT8 AltKeypadEntry;                // 0x19
    MO_UINT16 KeyboardBufferHead;           // 0x1A
    MO_UINT16 KeyboardBufferTail;           // 0x1C
    MO_UINT8 KeyboardBuffer[32];            // 0x1E
    MO_UINT8 FloppyRecalibrateStatus;       // 0x3E
    MO_UINT8 FloppyMotorStatus;             // 0x3F
    MO_UINT8 MotorShutoffCounter;           // 0x40
    MO_UINT8 DiskLastStatus;                // 0x41
    MO_UINT8 FloppyControllerStatus[7];     // 0x42
    MO_UINT8 VideoMode;                     // 0x49
    MO_UINT16 VideoColumns;                 // 0x4A
    MO_UINT16 VideoPageSize;                // 0x4C
    MO_UINT16 VideoPageOffset;              // 0x4E
    MO_UINT8 CursorColumn;                  // 0x50
    MO_UINT8 CursorRow;                     // 0x51
    MO_UINT16 CursorPositionsPage1To7[7];   // 0x52
    MO_UINT8 CursorEndScanLine;             // 0x60
    MO_UINT8 CursorStartScanLine;           // 0x61
    MO_UINT8 ActiveDisplayPage;             // 0x62
    MO_UINT16 CrtcBasePort;                 // 0x63
    MO_UINT8 CrtModeControlValue;           // 0x65
    MO_UINT8 CrtColorPaletteMask;           // 0x66
    MO_UINT8 Reserved67[5];                 // 0x67
    MO_UINT32 DailyTimerCounter;            // 0x6C
    MO_UINT8 DailyTimerRollover;            // 0x70
    MO_UINT8 CtrlBreakFlag;                 // 0x71
    MO_UINT16 SoftResetFlag;                // 0x72
    MO_UINT8 HardDiskLastStatus;            // 0x74
    MO_UINT8 HardDiskCount;                 // 0x75
    MO_UINT8 HardDiskControlByte;           // 0x76
    MO_UINT8 HardDiskPortOffset;            // 0x77
    MO_UINT8 ParallelTimeoutCounters[4];    // 0x78
    MO_UINT8 SerialTimeoutCounters[4];      // 0x7C
    MO_UINT16 KeyboardBufferStart;          // 0x80
    MO_UINT16 KeyboardBufferEnd;            // 0x82
    MO_UINT8 VideoRows;                     // 0x84
    MO_UINT16 CharacterHeightScanLines;     // 0x85
    MO_UINT8 VideoModeOptions[4];           // 0x87
    MO_UINT8 Reserved8B[11];                // 0x8B
    MO_UINT8 KeyboardModeState;             // 0x96
    MO_UINT8 KeyboardLedFlags;              // 0x97
    MO_UINT8 Reserved98[4];                 // 0x98
    MO_UINT8 BootDrive;                     // 0x9C
    MO_UINT8 CrtCursorColumn;               // 0x9D
    MO_UINT8 CrtCursorRow;                  // 0x9E
    MO_UINT8 KeyNowDownScancode;            // 0x9F
    MO_UINT8 NextKeyFunctionFlag;           // 0xA0
    MO_UINT8 CursorVisible;                 // 0xA1
    MO_UINT8 EscapeFlagLast;                // 0xA2
    MO_UINT8 NextKeyAltFlag;                // 0xA3
    MO_UINT8 EscapeSequenceState;           // 0xA4
    MO_UINT8 NoTranslateScancodeFlag;       // 0xA5
    MO_UINT8 PendingKeystrokeAscii;         // 0xA6
    MO_UINT8 PendingKeystrokeModifiers;     // 0xA7
    MO_UINT16 PitChannel0Divisor;           // 0xA8
    MO_UINT16 PitChannel2Divisor;           // 0xAA
    MO_UINT8 CgaGraphicsModeFlag;           // 0xAC
    MO_UINT16 VideoMemoryWordOffset;        // 0xAD
    MO_UINT8 ReservedAF[81];                // 0xAF..0xFF
} BIOS_DATA_AREA, *PBIOS_DATA_AREA;
MO_C_STATIC_ASSERT(sizeof(BIOS_DATA_AREA) == 0x0100);

typedef struct _BIOS_DISKETTE_PARAMETER_TABLE
{
    MO_UINT8 SpecifyByte1;
    MO_UINT8 SpecifyByte2;
    MO_UINT8 MotorOffDelayTicks;
    MO_UINT8 BytesPerSectorCode;
    MO_UINT8 SectorsPerTrack;
    MO_UINT8 GapLengthReadWrite;
    MO_UINT8 DataLength;
    MO_UINT8 GapLengthFormat;
    MO_UINT8 FormatFillByte;
    MO_UINT8 HeadSettleTimeMilliseconds;
    MO_UINT8 MotorStartTimeEighths;
} BIOS_DISKETTE_PARAMETER_TABLE, *PBIOS_DISKETTE_PARAMETER_TABLE;
MO_C_STATIC_ASSERT(sizeof(BIOS_DISKETTE_PARAMETER_TABLE) == 11);

typedef struct _BIOS_FIXED_DISK_PARAMETER_TABLE
{
    MO_UINT16 MaximumCylinders;
    MO_UINT8 MaximumHeads;
    MO_UINT16 ReducedWriteCurrentCylinder;
    MO_UINT16 WritePrecompCylinder;
    MO_UINT8 MaxEccBurstLength;
    MO_UINT8 ControlByte;
    MO_UINT8 StandardTimeout;
    MO_UINT8 FormattingTimeout;
    MO_UINT8 CheckDriveTimeout;
    MO_UINT16 LandingZoneCylinder;
    MO_UINT8 SectorsPerTrack;
    MO_UINT8 Reserved;
} BIOS_FIXED_DISK_PARAMETER_TABLE, *PBIOS_FIXED_DISK_PARAMETER_TABLE;
MO_C_STATIC_ASSERT(sizeof(BIOS_FIXED_DISK_PARAMETER_TABLE) == 16);

typedef struct _BIOS_SYSTEM_CONFIGURATION_TABLE
{
    MO_UINT16 ByteCount;
    MO_UINT8 Model;
    MO_UINT8 Submodel;
    MO_UINT8 BiosRevision;
    MO_UINT8 FeatureInformation[5];
    MO_UINT8 Reserved[6];
} BIOS_SYSTEM_CONFIGURATION_TABLE, *PBIOS_SYSTEM_CONFIGURATION_TABLE;
MO_C_STATIC_ASSERT(sizeof(BIOS_SYSTEM_CONFIGURATION_TABLE) == 16);

typedef struct _BIOS_RESET_FOOTER
{
    MO_UINT8 FarJumpOpcode;
    MO_UINT16 FarJumpOffset;
    MO_UINT16 FarJumpSegment;
    MO_CHAR ReleaseDate[8];
    MO_UINT8 ReservedZero;
    MO_UINT8 SystemModelId;
    MO_UINT8 Checksum;
} BIOS_RESET_FOOTER, *PBIOS_RESET_FOOTER;
MO_C_STATIC_ASSERT(sizeof(BIOS_RESET_FOOTER) == 16);

typedef struct _BIOS_OPTION_ROM_HEADER
{
    MO_UINT16 Signature;
    MO_UINT8 SizeIn512ByteBlocks;
    MO_UINT8 InitFarReturnOpcode;
} BIOS_OPTION_ROM_HEADER, *PBIOS_OPTION_ROM_HEADER;
MO_C_STATIC_ASSERT(sizeof(BIOS_OPTION_ROM_HEADER) == 4);

#pragma pack(pop)

typedef struct _BIOS_RTC_TIME
{
    MO_UINT16 Year;
    MO_UINT8 Month;
    MO_UINT8 Day;
    MO_UINT8 Hours;
    MO_UINT8 Minutes;
    MO_UINT8 Seconds;
    MO_UINT16 Milliseconds;
} BIOS_RTC_TIME, *PBIOS_RTC_TIME;

typedef struct _BIOS_REGISTERS
{
    union { MO_UINT16 Ax; struct { MO_UINT8 Al; MO_UINT8 Ah; }; };
    union { MO_UINT16 Bx; struct { MO_UINT8 Bl; MO_UINT8 Bh; }; };
    union { MO_UINT16 Cx; struct { MO_UINT8 Cl; MO_UINT8 Ch; }; };
    union { MO_UINT16 Dx; struct { MO_UINT8 Dl; MO_UINT8 Dh; }; };
    MO_UINT16 Si;
    MO_UINT16 Di;
    MO_UINT16 Bp;
    MO_UINT16 Sp;
    MO_UINT16 Cs;
    MO_UINT16 Ds;
    MO_UINT16 Es;
    MO_UINT16 Ss;
    MO_UINT16 Ip;
    MO_UINT16 Flags;
} BIOS_REGISTERS, *PBIOS_REGISTERS;

typedef struct _BIOS_GRAPHICS_TEXT_CELL
{
    MO_UINT8 Valid;
    MO_UINT8 Character;
    MO_UINT8 Attribute;
    MO_UINT8 OpaqueBackground;
    MO_UINT32 VramChecksum;
} BIOS_GRAPHICS_TEXT_CELL, *PBIOS_GRAPHICS_TEXT_CELL;

typedef MO_VOID (MOAPI *PBIOS_PUT_CONSOLE_CHAR_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 Character);

typedef MO_CONST MO_UINT8* (MOAPI *PBIOS_QUERY_FONT_GLYPH_CALLBACK)(
    _Mo_In_ MO_UINT8 Cp437Character,
    _Mo_Out_ PMO_UINT8 GlyphHeight);

typedef MO_VOID (MOAPI *PBIOS_QUERY_RTC_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_Out_ PBIOS_RTC_TIME RtcTime);

typedef MO_UINT32 (MOAPI *PBIOS_DISK_IO_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT8 DiskBackendIndex,
    _Mo_In_ MO_UINT64 ByteOffset,
    _Mo_InOut_ PMO_UINT8 Buffer,
    _Mo_In_ MO_UINT32 ByteCount);

typedef MO_UINT8 (MOAPI *PBIOS_IO_READ8_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT16 Port);

typedef MO_VOID (MOAPI *PBIOS_IO_WRITE8_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER UserContext,
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT8 Value);

typedef struct _BIOS_HOST_CALLBACKS
{
    MO_POINTER UserContext;
    PBIOS_PUT_CONSOLE_CHAR_CALLBACK PutConsoleChar;
    PBIOS_QUERY_FONT_GLYPH_CALLBACK QueryFontGlyph;
    PBIOS_QUERY_RTC_CALLBACK QueryRtcTime;
    PBIOS_DISK_IO_CALLBACK ReadDiskBytes;
    PBIOS_DISK_IO_CALLBACK WriteDiskBytes;
    PBIOS_IO_READ8_CALLBACK ReadIoPort8;
    PBIOS_IO_WRITE8_CALLBACK WriteIoPort8;
} BIOS_HOST_CALLBACKS, *PBIOS_HOST_CALLBACKS;

typedef struct _BIOS_CONTEXT
{
    PMO_UINT8 MemoryBase;
    BIOS_HOST_CALLBACKS Callbacks;
    MO_UINT8 BootDrive;
    MO_BOOL ColdBootCompleted;
    MO_UINT16 DiskCount;
    MO_UINT32 HardDiskTotalSectors;
    MO_UINT16 HardDiskMaxTrack;
    MO_UINT16 HardDiskMaxHead;
    MO_UINT16 HardDiskMaxSector;
    MO_UINT8 FloppySectorsPerTrack;
    MO_UINT16 LastInt8Milliseconds;
    MO_UINT8 PendingScancodes[BIOS_PENDING_SCANCODE_CAPACITY];
    MO_UINT8 PendingScancodeHead;
    MO_UINT8 PendingScancodeCount;
    MO_UINT16 PendingTimerHooks;
    BIOS_GRAPHICS_TEXT_CELL GraphicsTextCells[BIOS_TEXT_CELL_COUNT];
    MO_BOOL VbiosPacketSynced;
    MO_UINT8 VbiosWriteIndex;
    MO_UINT8 VbiosReadIndex;
    MO_UINT16 VbiosPacketWords[BIOS_VBIOS_PACKET_WORD_COUNT];
} BIOS_CONTEXT, *PBIOS_CONTEXT;

MO_EXTERN_C MO_UINT32 MOAPI BiosComputeCgaCellSignature(
    _Mo_In_ const MO_UINT8* CgaVramBase,
    _Mo_In_ MO_UINT8 VideoMode,
    _Mo_In_ MO_UINT8 Row,
    _Mo_In_ MO_UINT8 Column);

MO_EXTERN_C MO_VOID MOAPI BiosInitializeRom(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ PMO_UINT8 MemoryBase,
    _Mo_In_ const BIOS_HOST_CALLBACKS* Callbacks,
    _Mo_In_ MO_UINT8 BootDrive,
    _Mo_In_ MO_UINT32 HardDiskTotalSectors);

MO_EXTERN_C MO_UINT8 MOAPI BiosPostBoot(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers);

MO_EXTERN_C MO_UINT8 MOAPI BiosDispatchTrap(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_UINT8 TrapSlot);

MO_EXTERN_C MO_VOID MOAPI BiosVbiosPortWriteByte(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Value);

MO_EXTERN_C MO_VOID MOAPI BiosVbiosPortWriteWord(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT16 Value);

MO_EXTERN_C MO_UINT16 MOAPI BiosVbiosPortReadWord(
    _Mo_InOut_ PBIOS_CONTEXT Context);

#endif // !MOBILITY_RETROVISOR_BIOS_H
