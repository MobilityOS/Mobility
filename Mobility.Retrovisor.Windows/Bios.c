/*
 * PROJECT:    Mobility.Retrovisor.Windows
 * FILE:       Bios.c
 * PURPOSE:    Zero-assembly C HLE System BIOS and VBIOS implementation
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#include "Bios.h"

// ============================================================================
// Section 3: Static Lookup Tables and Zero-Assembly ROM Stub Templates
// ============================================================================

static const MO_UINT8 g_BiosAsciiToScancodeTable[128] =
{
    0xFF, 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22,
    0x0E, 0x0F, 0x24, 0x25, 0x26, 0x1C, 0x31, 0x18,
    0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11,
    0x2D, 0x15, 0x2C, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x39, 0x02, 0x28, 0x04, 0x05, 0x06, 0x08, 0x28,
    0x0A, 0x0B, 0x09, 0x0D, 0x33, 0x0C, 0x34, 0x35,
    0x0B, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
    0x09, 0x0A, 0x27, 0x27, 0x33, 0x0D, 0x34, 0x35,
    0x03, 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22,
    0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18,
    0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11,
    0x2D, 0x15, 0x2C, 0x1A, 0x2B, 0x1B, 0x07, 0x0C,
    0x29, 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22,
    0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18,
    0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11,
    0x2D, 0x15, 0x2C, 0x1A, 0x2B, 0x1B, 0x29, 0x0E
};

static const MO_UINT8 g_BiosAsciiToShiftTable[128] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0
};

static const MO_UINT8 g_BiosCgaToAnsiColorTable[8] =
{
    30, 34, 32, 36, 31, 35, 33, 37
};

static const MO_UINT8 g_BiosLowAsciiPrintableTable[32] =
{
    ' ', 250, 250, 250, 250, 250, 250, 250,
    250, 250, 250, 250, 250, 250, 250, 250,
    '>', '<', '|', '!', '|', '$', 250, '|',
    '^', 'v', '>', '<', '-', '-', '^', 'v'
};

static const MO_UINT8 g_BiosUnixCursorScancodeTable[4] =
{
    0x48, 0x50, 0x4D, 0x4B
};

static const MO_UINT8 g_BiosPageNavScancodeTable[4] =
{
    0x47, 0x4F, 0x49, 0x51
};

static const BIOS_DISKETTE_PARAMETER_TABLE g_BiosDisketteTable18 =
{
    0xDF, 0x02, 0x25, 0x02, 18, 0x1B, 0xFF, 0x54, 0xF6, 0x0F, 0x08
};

static const BIOS_DISKETTE_PARAMETER_TABLE g_BiosDisketteTable9 =
{
    0xDF, 0x02, 0x25, 0x02,  9, 0x1B, 0xFF, 0x54, 0xF6, 0x0F, 0x08
};

static const BIOS_SYSTEM_CONFIGURATION_TABLE g_BiosSystemConfigTable =
{
    16,
    0xFE,
    'A',
    'C',
    { 0x20, 0x00, 0x00, 0x00, 0x00 },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }
};

// Pure-8086 INT 10h micro-stub placed at C000:0040 (77 bytes).
static const MO_UINT8 g_BiosVbiosInt10Stub[77] =
{
    0x52,                        // push dx
    0x55,                        // push bp
    0x89, 0xE5,                  // mov bp, sp
    0xBA, 0xD6, 0x03,            // mov dx, 0x03D6
    0x50,                        // push ax
    0xB0, BIOS_VBIOS_SYNC_MAGIC, // mov al, 0x5A
    0xEE,                        // out dx, al           ; sync packet index
    0x58,                        // pop ax
    0xEF,                        // out dx, ax           ; [0] AX
    0x89, 0xD8, 0xEF,            // mov ax, bx / out     ; [1] BX
    0x89, 0xC8, 0xEF,            // mov ax, cx / out     ; [2] CX
    0x8B, 0x46, 0x02, 0xEF,      // mov ax, [bp+2] / out ; [3] DX
    0x89, 0xF0, 0xEF,            // mov ax, si / out     ; [4] SI
    0x89, 0xF8, 0xEF,            // mov ax, di / out     ; [5] DI
    0x8B, 0x46, 0x00, 0xEF,      // mov ax, [bp+0] / out ; [6] BP
    0x8C, 0xD8, 0xEF,            // mov ax, ds / out     ; [7] DS
    0x8C, 0xC0, 0xEF,            // mov ax, es / out     ; [8] ES
    0x8B, 0x46, 0x08, 0xEF,      // mov ax, [bp+8] / out ; [9] FLAGS -> run C
    0xED, 0x89, 0x46, 0x08,      // in / mov [bp+8], ax  ; [0] FLAGS
    0xED, 0x8E, 0xC0,            // in / mov es, ax      ; [1] ES
    0xED, 0x8E, 0xD8,            // in / mov ds, ax      ; [2] DS
    0xED, 0x89, 0x46, 0x00,      // in / mov [bp+0], ax  ; [3] BP
    0xED, 0x89, 0xC7,            // in / mov di, ax      ; [4] DI
    0xED, 0x89, 0xC6,            // in / mov si, ax      ; [5] SI
    0xED, 0x89, 0x46, 0x02,      // in / mov [bp+2], ax  ; [6] DX
    0xED, 0x89, 0xC1,            // in / mov cx, ax      ; [7] CX
    0xED, 0x89, 0xC3,            // in / mov bx, ax      ; [8] BX
    0xED,                        // in ax, dx            ; [9] AX
    0x5D,                        // pop bp
    0x5A,                        // pop dx
    0xCF                         // iret
};

// ============================================================================
// Section 4: Internal Helper Routines
// ============================================================================

static MO_VOID BiosMemoryZero(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_UINTN ByteCount)
{
    PMO_UINT8 Bytes = (PMO_UINT8)Destination;
    MO_UINTN Index = 0;

    for (Index = 0; Index < ByteCount; ++Index)
    {
        Bytes[Index] = 0;
    }
}

static MO_VOID BiosMemoryCopy(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN ByteCount)
{
    PMO_UINT8 DestBytes = (PMO_UINT8)Destination;
    const MO_UINT8* SrcBytes = (const MO_UINT8*)Source;
    MO_UINTN Index = 0;

    for (Index = 0; Index < ByteCount; ++Index)
    {
        DestBytes[Index] = SrcBytes[Index];
    }
}

static MO_VOID BiosFillWords(
    _Mo_Out_ PMO_UINT16 Destination,
    _Mo_In_ MO_UINT16 Value,
    _Mo_In_ MO_UINTN WordCount)
{
    MO_UINTN Index = 0;

    for (Index = 0; Index < WordCount; ++Index)
    {
        Destination[Index] = Value;
    }
}

static PBIOS_DATA_AREA BiosGetBda(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    return (PBIOS_DATA_AREA)(Context->MemoryBase + BIOS_BDA_PHYSICAL_BASE);
}

static PBIOS_REAL_MODE_VECTOR BiosGetIvt(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    return (PBIOS_REAL_MODE_VECTOR)(
        Context->MemoryBase + BIOS_IVT_PHYSICAL_BASE);
}

static PMO_UINT16 BiosGetTextVram(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    return (PMO_UINT16)(Context->MemoryBase + BIOS_TEXT_VRAM_PHYSICAL_BASE);
}

static MO_UINT32 BiosMakePhysicalAddress(
    _Mo_In_ MO_UINT16 Segment,
    _Mo_In_ MO_UINT16 Offset)
{
    return (((MO_UINT32)Segment << 4) + (MO_UINT32)Offset) & 0xFFFFFU;
}

static MO_VOID BiosSetCarryFlag(
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_BOOL Carry)
{
    if (Carry)
    {
        Registers->Flags |= BIOS_FLAG_CF;
    }
    else
    {
        Registers->Flags &= (MO_UINT16)(0xFFFFU ^ BIOS_FLAG_CF);
    }
}

static MO_VOID BiosSetZeroFlag(
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_BOOL Zero)
{
    if (Zero)
    {
        Registers->Flags |= BIOS_FLAG_ZF;
    }
    else
    {
        Registers->Flags &= (MO_UINT16)(0xFFFFU ^ BIOS_FLAG_ZF);
    }
}

static MO_UINT8 BiosReadPort8(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT16 Port)
{
    if (Context->Callbacks.ReadIoPort8 != MO_NULL)
    {
        return Context->Callbacks.ReadIoPort8(
            Context->Callbacks.UserContext,
            Port);
    }
    return 0;
}

static MO_VOID BiosWritePort8(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT8 Value)
{
    if (Context->Callbacks.WriteIoPort8 != MO_NULL)
    {
        Context->Callbacks.WriteIoPort8(
            Context->Callbacks.UserContext,
            Port,
            Value);
    }
}

static MO_VOID BiosPutChar(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Character)
{
    if (Context->Callbacks.PutConsoleChar != MO_NULL)
    {
        Context->Callbacks.PutConsoleChar(
            Context->Callbacks.UserContext,
            Character);
    }
}

static MO_VOID BiosPutString(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_CONSTANT_STRING String)
{
    while (*String != '\0')
    {
        BiosPutChar(Context, (MO_UINT8)(*String));
        ++String;
    }
}

static MO_VOID BiosPutDecimalByte(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Value)
{
    MO_UINT8 Tens = (MO_UINT8)(Value / 10U);
    MO_UINT8 Ones = (MO_UINT8)(Value % 10U);

    if (Tens != 0)
    {
        BiosPutChar(Context, (MO_UINT8)('0' + Tens));
    }
    BiosPutChar(Context, (MO_UINT8)('0' + Ones));
}

static MO_VOID BiosAnsiShowCursor(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    BiosPutString(Context, "\x1B[?25h");
}

static MO_VOID BiosAnsiHideCursor(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    BiosPutString(Context, "\x1B[?25l");
}

static MO_VOID BiosAnsiSetCursorPosition(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Row,
    _Mo_In_ MO_UINT8 Column)
{
    BiosPutString(Context, "\x1B[");
    BiosPutDecimalByte(Context, (MO_UINT8)(Row + 1U));
    BiosPutChar(Context, ';');
    BiosPutDecimalByte(Context, (MO_UINT8)(Column + 1U));
    BiosPutChar(Context, 'H');
}

static MO_UINT8 BiosBinaryToBcd8(
    _Mo_In_ MO_UINT8 Value)
{
    return (MO_UINT8)((((Value / 10U) % 10U) << 4) | (Value % 10U));
}

static MO_UINT16 BiosBinaryToBcd16(
    _Mo_In_ MO_UINT16 Value)
{
    MO_UINT16 D0 = (MO_UINT16)(Value % 10U);
    MO_UINT16 D1 = (MO_UINT16)((Value / 10U) % 10U);
    MO_UINT16 D2 = (MO_UINT16)((Value / 100U) % 10U);
    MO_UINT16 D3 = (MO_UINT16)((Value / 1000U) % 10U);

    return (MO_UINT16)((D3 << 12) | (D2 << 8) | (D1 << 4) | D0);
}

static MO_VOID BiosPushGuestWord(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_UINT16 Value)
{
    MO_UINT32 Address = 0;

    Registers->Sp = (MO_UINT16)(Registers->Sp - 2U);
    Address = BiosMakePhysicalAddress(Registers->Ss, Registers->Sp);
    Context->MemoryBase[Address] = (MO_UINT8)(Value & 0xFFU);
    Context->MemoryBase[(Address + 1U) & 0xFFFFFU] =
        (MO_UINT8)((Value >> 8) & 0xFFU);
}

static MO_VOID BiosRedirectToGuestVector(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_UINT8 VectorNumber)
{
    PBIOS_REAL_MODE_VECTOR Ivt = BiosGetIvt(Context);

    Registers->Cs = Ivt[VectorNumber].Segment;
    Registers->Ip = Ivt[VectorNumber].Offset;
}

static MO_BOOL BiosIsDefaultIvtHandler(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 VectorNumber)
{
    PBIOS_REAL_MODE_VECTOR Ivt = BiosGetIvt(Context);

    return (Ivt[VectorNumber].Segment == BIOS_SYSTEM_ROM_SEGMENT &&
            Ivt[VectorNumber].Offset ==
                (MO_UINT16)(BIOS_IRET_TRAP_OFFSET + VectorNumber))
        ? MO_TRUE
        : MO_FALSE;
}

static MO_VOID BiosAdjustKeyboardBuffer(
    _Mo_InOut_ PBIOS_DATA_AREA Bda)
{
    if ((MO_INT16)Bda->KeyboardBufferHead >= (MO_INT16)Bda->KeyboardBufferEnd)
    {
        Bda->KeyboardBufferHead = Bda->KeyboardBufferStart;
    }
    if ((MO_INT16)Bda->KeyboardBufferTail >= (MO_INT16)Bda->KeyboardBufferEnd)
    {
        Bda->KeyboardBufferTail = Bda->KeyboardBufferStart;
    }
}

static MO_VOID BiosProcessStandardInt09Scancode(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Scancode)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT8 BdaBytes = (PMO_UINT8)Bda;
    MO_UINT16 TailOffset = 0;

    if (Scancode < 0x80U &&
        Scancode != 0x36U &&
        Scancode != 0x38U &&
        Scancode != 0x1DU)
    {
        TailOffset = Bda->KeyboardBufferTail;
        if (TailOffset <= 0x00FEU)
        {
            BdaBytes[TailOffset] = Bda->PendingKeystrokeAscii;
            BdaBytes[TailOffset + 1U] = Scancode;
        }
        Bda->KeyboardBufferTail = (MO_UINT16)(Bda->KeyboardBufferTail + 2U);
        BiosAdjustKeyboardBuffer(Bda);
    }

    BiosWritePort8(Context, BIOS_PORT_KBD_STATUS, 1U);
}

static MO_VOID BiosDeliverScancode(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Scancode)
{
    MO_UINT8 WriteIndex = 0;

    if (BiosIsDefaultIvtHandler(Context, 0x09U))
    {
        BiosWritePort8(Context, BIOS_PORT_KBD_STATUS, 1U);
        BiosWritePort8(Context, BIOS_PORT_KBD_DATA, Scancode);
        BiosProcessStandardInt09Scancode(Context, Scancode);
        return;
    }

    if (Context->PendingScancodeCount < BIOS_PENDING_SCANCODE_CAPACITY)
    {
        WriteIndex = (MO_UINT8)(
            (Context->PendingScancodeHead + Context->PendingScancodeCount) %
            BIOS_PENDING_SCANCODE_CAPACITY);
        Context->PendingScancodes[WriteIndex] = Scancode;
        ++Context->PendingScancodeCount;
    }
}

static MO_VOID BiosPressAndReleaseKey(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Scancode)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);

    if (Bda->KeyNowDownScancode != 0)
    {
        BiosDeliverScancode(
            Context,
            (MO_UINT8)(Bda->KeyNowDownScancode + 0x80U));
    }

    Bda->KeyNowDownScancode = Scancode;
    BiosDeliverScancode(Context, Scancode);
}

static MO_UINT32 BiosConvertChsToLba(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 DiskBackendIndex,
    _Mo_In_ MO_UINT8 CylinderLow,
    _Mo_In_ MO_UINT8 SectorAndCylinderHigh,
    _Mo_In_ MO_UINT8 Head)
{
    MO_UINT32 Track =
        (((MO_UINT32)(SectorAndCylinderHigh & 0xC0U)) << 2) |
        (MO_UINT32)CylinderLow;
    MO_UINT32 SectorZeroBased =
        (MO_UINT32)((MO_UINT8)((SectorAndCylinderHigh & 0x3FU) - 1U));
    MO_UINT32 HeadsPerCylinder = 2U;
    MO_UINT32 SectorsPerTrack = Context->FloppySectorsPerTrack;

    if (DiskBackendIndex != BIOS_DISK_BACKEND_FLOPPY)
    {
        HeadsPerCylinder = (MO_UINT32)Context->HardDiskMaxHead + 1U;
        SectorsPerTrack = (MO_UINT32)Context->HardDiskMaxSector;
    }

    return ((Track * HeadsPerCylinder + (MO_UINT32)Head) * SectorsPerTrack) +
        SectorZeroBased;
}

static MO_VOID BiosEmitAnsiBackgroundFromAttribute(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Attribute)
{
    MO_UINT8 BgIndex = (MO_UINT8)((Attribute >> 4) & 0x07U);
    MO_UINT8 AnsiBackground =
        (MO_UINT8)(g_BiosCgaToAnsiColorTable[BgIndex] + 10U);

    BiosPutString(Context, "\x1B[");
    BiosPutDecimalByte(Context, AnsiBackground);
    BiosPutChar(Context, 'm');
}

static MO_VOID BiosClearScreen(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Attribute)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT16 BlankWord = (MO_UINT16)(((MO_UINT16)Attribute) << 8);

    BiosPutString(Context, "\x1B[r\x1B[0m");
    BiosEmitAnsiBackgroundFromAttribute(Context, Attribute);

    Bda->CursorColumn = 0;
    Bda->CrtCursorColumn = 0;
    Bda->CursorRow = 0;
    Bda->CrtCursorRow = 0;

    BiosPutString(Context, "\x1B[2J\x1B[1;1H");

    BiosFillWords(TextVram, BlankWord, BIOS_TEXT_CELL_COUNT);
    BiosFillWords(Context->TextShadowBuffer, BlankWord, BIOS_TEXT_CELL_COUNT);
    BiosFillWords(Context->CursorCharBuffer, BlankWord, BIOS_TEXT_CELL_COUNT);

    Context->VramDirty = MO_TRUE;
}

static MO_VOID BiosScrollWindowVram(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_BOOL ScrollDown,
    _Mo_In_ MO_UINT8 LineCount,
    _Mo_In_ MO_UINT8 Attribute,
    _Mo_In_ MO_UINT8 TopRow,
    _Mo_In_ MO_UINT8 LeftColumn,
    _Mo_In_ MO_UINT8 BottomRow,
    _Mo_In_ MO_UINT8 RightColumn)
{
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT16 BlankWord = (MO_UINT16)(((MO_UINT16)Attribute) << 8);
    MO_UINT16 CopyColumns = 0;
    MO_UINT8 Step = 0;
    MO_UINT8 Row = 0;
    MO_UINT16 Col = 0;

    Context->VramDirty = MO_TRUE;
    if (LineCount == 0 || RightColumn < LeftColumn)
    {
        return;
    }

    CopyColumns = (MO_UINT16)((MO_UINT16)RightColumn - LeftColumn + 1U);

    for (Step = 0; Step < LineCount; ++Step)
    {
        if (!ScrollDown)
        {
            for (Row = TopRow; Row < BottomRow; ++Row)
            {
                MO_UINT32 DestBase =
                    (MO_UINT32)Row * BIOS_TEXT_COLUMNS + LeftColumn;
                MO_UINT32 SrcBase = DestBase + BIOS_TEXT_COLUMNS;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((DestBase + Col) < 0x4000U && (SrcBase + Col) < 0x4000U)
                    {
                        TextVram[DestBase + Col] = TextVram[SrcBase + Col];
                    }
                }
            }
            {
                MO_UINT32 FillRow = (TopRow >= BottomRow) ? TopRow : BottomRow;
                MO_UINT32 FillBase = FillRow * BIOS_TEXT_COLUMNS + LeftColumn;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((FillBase + Col) < 0x4000U)
                    {
                        TextVram[FillBase + Col] = BlankWord;
                    }
                }
            }
        }
        else
        {
            for (Row = BottomRow; Row > TopRow; --Row)
            {
                MO_UINT32 DestBase =
                    (MO_UINT32)Row * BIOS_TEXT_COLUMNS + LeftColumn;
                MO_UINT32 SrcBase = DestBase - BIOS_TEXT_COLUMNS;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((DestBase + Col) < 0x4000U && (SrcBase + Col) < 0x4000U)
                    {
                        TextVram[DestBase + Col] = TextVram[SrcBase + Col];
                    }
                }
            }
            {
                MO_UINT32 FillRow = (TopRow >= BottomRow) ? BottomRow : TopRow;
                MO_UINT32 FillBase = FillRow * BIOS_TEXT_COLUMNS + LeftColumn;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((FillBase + Col) < 0x4000U)
                    {
                        TextVram[FillBase + Col] = BlankWord;
                    }
                }
            }
        }
    }
}

static MO_VOID BiosUpdateTextVideoDriver(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 VramWords = BiosGetTextVram(Context);
    MO_UINT16 BaseWordOffset = Bda->VideoMemoryWordOffset;
    MO_BOOL AllBlank = MO_TRUE;
    MO_BOOL AnyDiff = MO_FALSE;
    MO_UINTN Index = 0;
    MO_UINT8 Row = 0;

    if (Context->VmemInUpdate)
    {
        return;
    }

    ++Context->VmemTickCounter;
    if (Context->VmemTickCounter != 8U)
    {
        return;
    }

    Context->VmemTickCounter = 0;
    if ((BiosReadPort8(Context, BIOS_PORT_HGC_MODE) & 0x02U) != 0)
    {
        return;
    }

    Context->VmemInUpdate = MO_TRUE;

    for (Index = 0; Index < BIOS_TEXT_CELL_COUNT; ++Index)
    {
        MO_UINT16 Cell = VramWords[(BaseWordOffset + Index) & 0x7FFFU];
        if (Cell != 0x0700U)
        {
            AllBlank = MO_FALSE;
        }
        if (Cell != Context->TextShadowBuffer[Index])
        {
            AnyDiff = MO_TRUE;
        }
    }

    if (AllBlank)
    {
        Context->VramDirty = MO_FALSE;
        Context->VmemInUpdate = MO_FALSE;
        return;
    }

    if (!Context->VramDirty && !AnyDiff)
    {
        if (Bda->CrtCursorRow != Context->LastCrtCursorY ||
            Bda->CrtCursorColumn != Context->LastCrtCursorX)
        {
            goto RestoreCursor;
        }
        Context->VramDirty = MO_FALSE;
        Context->VmemInUpdate = MO_FALSE;
        return;
    }

    Context->InternalCursorX = 0xFFU;
    Context->InternalCursorY = 0xFFU;
    if (Bda->CursorVisible != 0)
    {
        BiosAnsiHideCursor(Context);
    }
    Context->LastAttribute = 0xFFU;

    for (Row = 0; Row < BIOS_TEXT_ROWS; ++Row)
    {
        MO_UINTN RowOffset = (MO_UINTN)Row * BIOS_TEXT_COLUMNS;
        MO_UINT8 FirstChangedCol = 0;
        MO_UINT8 Col = 0;

        if (!Context->VramDirty)
        {
            FirstChangedCol = BIOS_TEXT_COLUMNS;
            for (Col = 0; Col < BIOS_TEXT_COLUMNS; ++Col)
            {
                MO_UINT16 VramCell = VramWords[
                    (BaseWordOffset + RowOffset + Col) & 0x7FFFU];
                if (VramCell != Context->TextShadowBuffer[RowOffset + Col])
                {
                    if (FirstChangedCol == BIOS_TEXT_COLUMNS)
                    {
                        FirstChangedCol = Col;
                    }
                    Context->TextShadowBuffer[RowOffset + Col] = VramCell;
                }
            }
            if (FirstChangedCol == BIOS_TEXT_COLUMNS)
            {
                continue;
            }
        }

        for (Col = FirstChangedCol; Col < BIOS_TEXT_COLUMNS; ++Col)
        {
            MO_UINT16 Cell = VramWords[
                (BaseWordOffset + RowOffset + Col) & 0x7FFFU];
            MO_UINT8 CharByte = (MO_UINT8)(Cell & 0xFFU);
            MO_UINT8 AttribByte = (MO_UINT8)((Cell >> 8) & 0xFFU);

            Context->TextShadowBuffer[RowOffset + Col] = Cell;
            if (CharByte == 0)
            {
                continue;
            }

            if (Row != Context->InternalCursorY ||
                (MO_UINT8)(Col - 1U) != Context->InternalCursorX)
            {
                BiosAnsiSetCursorPosition(Context, Row, Col);
                Context->InternalCursorY = Row;
            }
            Context->InternalCursorX = Col;

            if (AttribByte != Context->LastAttribute)
            {
                MO_UINT8 Bright = (MO_UINT8)((AttribByte >> 3) & 0x01U);
                MO_UINT8 FgAnsi =
                    g_BiosCgaToAnsiColorTable[AttribByte & 0x07U];
                MO_UINT8 BgAnsi = (MO_UINT8)(
                    g_BiosCgaToAnsiColorTable[(AttribByte >> 4) & 0x07U] + 10U);

                Context->LastAttribute = AttribByte;
                BiosPutString(Context, "\x1B[");
                BiosPutDecimalByte(Context, Bright);
                BiosPutChar(Context, ';');
                BiosPutDecimalByte(Context, FgAnsi);
                BiosPutChar(Context, ';');
                BiosPutDecimalByte(Context, BgAnsi);
                BiosPutChar(Context, 'm');
            }

            if (CharByte < 32U)
            {
                CharByte = g_BiosLowAsciiPrintableTable[CharByte];
            }
            BiosPutChar(Context, CharByte);
        }
    }

    BiosPutString(Context, "\x1B[0m");

RestoreCursor:
    Context->LastCrtCursorY = Bda->CrtCursorRow;
    Context->LastCrtCursorX = Bda->CrtCursorColumn;

    if (Bda->CrtCursorRow <= 24U && Bda->CrtCursorColumn <= 79U)
    {
        BiosAnsiSetCursorPosition(
            Context,
            Bda->CrtCursorRow,
            Bda->CrtCursorColumn);
        if (Bda->CursorVisible == 1U)
        {
            BiosAnsiShowCursor(Context);
        }
        else
        {
            BiosAnsiHideCursor(Context);
        }
    }
    else
    {
        BiosAnsiHideCursor(Context);
    }

    Context->VramDirty = MO_FALSE;
    Context->VmemInUpdate = MO_FALSE;
}

// ============================================================================
// Section 5: BIOS ROM Initialization and Interrupt Service Handlers
// ============================================================================

MO_EXTERN_C MO_VOID MOAPI BiosInitializeRom(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ PMO_UINT8 MemoryBase,
    _Mo_In_ const BIOS_HOST_CALLBACKS* Callbacks,
    _Mo_In_ MO_UINT8 BootDrive,
    _Mo_In_ MO_UINT32 HardDiskTotalSectors)
{
    PMO_UINT8 SystemRom = MemoryBase + BIOS_SYSTEM_ROM_PHYSICAL_BASE;
    PMO_UINT8 VbiosRom = MemoryBase + BIOS_VBIOS_ROM_PHYSICAL_BASE;
    PBIOS_OPTION_ROM_HEADER OptionHeader = (PBIOS_OPTION_ROM_HEADER)VbiosRom;
    PBIOS_FIXED_DISK_PARAMETER_TABLE Int41Table =
        (PBIOS_FIXED_DISK_PARAMETER_TABLE)(SystemRom + BIOS_INT41_OFFSET);
    PBIOS_RESET_FOOTER ResetFooter =
        (PBIOS_RESET_FOOTER)(SystemRom + BIOS_RESET_VECTOR_OFFSET);
    MO_UINT32 Tracks = 1U;
    MO_UINT32 Heads = 1U;
    MO_UINT32 SectorsPerTrack = 0U;
    MO_UINT8 Checksum = 0U;
    MO_UINTN Index = 0U;

    BiosMemoryZero(Context, sizeof(*Context));
    Context->MemoryBase = MemoryBase;
    if (Callbacks != MO_NULL)
    {
        Context->Callbacks = *Callbacks;
    }
    Context->BootDrive = BootDrive;
    Context->HardDiskTotalSectors = HardDiskTotalSectors;
    Context->FloppySectorsPerTrack = 18U;

    if (HardDiskTotalSectors == 0U)
    {
        Context->DiskCount = 1U;
        SectorsPerTrack = 0U;
    }
    else
    {
        Context->DiskCount = 2U;
        if (HardDiskTotalSectors <= 63U)
        {
            SectorsPerTrack = HardDiskTotalSectors;
        }
        else
        {
            SectorsPerTrack = 63U;
            Tracks = HardDiskTotalSectors / 63U;
            if (Tracks > 1024U)
            {
                Heads = Tracks / 1024U;
                Tracks = 1024U;
            }
        }
    }

    Context->HardDiskMaxSector = (MO_UINT16)SectorsPerTrack;
    Context->HardDiskMaxTrack = (MO_UINT16)(Tracks - 1U);
    Context->HardDiskMaxHead = (MO_UINT16)(Heads - 1U);

    // Populate Fake VBIOS Option ROM at C000:0000..C000:7FFF
    BiosMemoryZero(VbiosRom, BIOS_VBIOS_ROM_SIZE);
    OptionHeader->Signature = 0xAA55U;
    OptionHeader->SizeIn512ByteBlocks = (MO_UINT8)(BIOS_VBIOS_ROM_SIZE / 512U);
    OptionHeader->InitFarReturnOpcode = 0xCBU;
    VbiosRom[BIOS_VBIOS_OEM_SIGNATURE_OFFSET + 0U] = 'I';
    VbiosRom[BIOS_VBIOS_OEM_SIGNATURE_OFFSET + 1U] = 'B';
    VbiosRom[BIOS_VBIOS_OEM_SIGNATURE_OFFSET + 2U] = 'M';
    BiosMemoryCopy(
        VbiosRom + BIOS_VBIOS_INT10_STUB_OFFSET,
        g_BiosVbiosInt10Stub,
        sizeof(g_BiosVbiosInt10Stub));

    Checksum = 0U;
    for (Index = 0U; Index < (BIOS_VBIOS_ROM_SIZE - 1U); ++Index)
    {
        Checksum = (MO_UINT8)(Checksum + VbiosRom[Index]);
    }
    VbiosRom[BIOS_VBIOS_ROM_SIZE - 1U] = (MO_UINT8)(0U - Checksum);

    // Populate Fake System BIOS ROM at F000:0000..F000:FFFF
    BiosMemoryZero(SystemRom, BIOS_SYSTEM_ROM_SIZE);
    BiosMemoryCopy(
        SystemRom + BIOS_ROM_CONFIG_OFFSET,
        &g_BiosSystemConfigTable,
        sizeof(g_BiosSystemConfigTable));
    BiosMemoryCopy(
        SystemRom + BIOS_INT1E_18SPT_OFFSET,
        &g_BiosDisketteTable18,
        sizeof(g_BiosDisketteTable18));
    BiosMemoryCopy(
        SystemRom + BIOS_INT1E_9SPT_OFFSET,
        &g_BiosDisketteTable9,
        sizeof(g_BiosDisketteTable9));

    BiosMemoryZero(Int41Table, sizeof(*Int41Table));
    Int41Table->MaximumCylinders = (MO_UINT16)Tracks;
    Int41Table->MaximumHeads = (MO_UINT8)Heads;
    Int41Table->ControlByte = 0xC0U;
    Int41Table->SectorsPerTrack = (MO_UINT8)SectorsPerTrack;

    for (Index = 0U; Index < BIOS_IRET_TRAP_COUNT; ++Index)
    {
        SystemRom[BIOS_IRET_TRAP_OFFSET + Index] = 0xCFU;
    }

    BiosMemoryZero(ResetFooter, sizeof(*ResetFooter));
    ResetFooter->FarJumpOpcode = 0xEAU;
    ResetFooter->FarJumpOffset =
        (MO_UINT16)(BIOS_IRET_TRAP_OFFSET + BIOS_TRAP_SLOT_POST);
    ResetFooter->FarJumpSegment = BIOS_SYSTEM_ROM_SEGMENT;
    BiosMemoryCopy(ResetFooter->ReleaseDate, "03/08/14", 8U);
    ResetFooter->ReservedZero = 0x00U;
    ResetFooter->SystemModelId = 0xFEU;
    ResetFooter->Checksum = 0x00U;
}

static MO_VOID BiosUpdateFloppyParameterVector(
    _Mo_In_ PBIOS_CONTEXT Context)
{
    PBIOS_REAL_MODE_VECTOR Ivt = BiosGetIvt(Context);

    Ivt[0x1EU].Segment = BIOS_SYSTEM_ROM_SEGMENT;
    Ivt[0x1EU].Offset = (Context->FloppySectorsPerTrack == 9U)
        ? BIOS_INT1E_9SPT_OFFSET
        : BIOS_INT1E_18SPT_OFFSET;
}

MO_EXTERN_C MO_UINT8 MOAPI BiosPostBoot(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_REAL_MODE_VECTOR Ivt = BiosGetIvt(Context);
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    BIOS_RTC_TIME RtcTime = { 0 };
    MO_UINT16 Port = 0U;
    MO_UINT8 Vector = 0U;

    if (!Context->ColdBootCompleted)
    {
        Context->ColdBootCompleted = MO_TRUE;
        BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x00U);
        BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x01U);
        BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x2DU);
        BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x06U);
        BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x57U);
    }

    BiosMemoryZero(Ivt, BIOS_IVT_VECTOR_COUNT * sizeof(BIOS_REAL_MODE_VECTOR));
    for (Vector = 0U; Vector <= 0x1DU; ++Vector)
    {
        Ivt[Vector].Segment = BIOS_SYSTEM_ROM_SEGMENT;
        Ivt[Vector].Offset = (MO_UINT16)(BIOS_IRET_TRAP_OFFSET + Vector);
    }
    Ivt[0x10U].Segment = BIOS_VBIOS_ROM_SEGMENT;
    Ivt[0x10U].Offset = BIOS_VBIOS_INT10_STUB_OFFSET;
    BiosUpdateFloppyParameterVector(Context);
    Ivt[0x41U].Segment = BIOS_SYSTEM_ROM_SEGMENT;
    Ivt[0x41U].Offset = BIOS_INT41_OFFSET;

    BiosMemoryZero(Bda, sizeof(*Bda));
    Bda->EquipmentWord = BIOS_DEFAULT_EQUIPMENT_WORD;
    Bda->ConventionalMemoryKilobytes = BIOS_DEFAULT_CONVENTIONAL_KB;
    Bda->KeyboardBufferHead = BIOS_KEYBOARD_BUFFER_START_OFFSET;
    Bda->KeyboardBufferTail = BIOS_KEYBOARD_BUFFER_START_OFFSET;
    for (Port = 0U; Port < sizeof(Bda->KeyboardBuffer); ++Port)
    {
        Bda->KeyboardBuffer[Port] = 'X';
    }
    Bda->MotorShutoffCounter = 0x07U;
    Bda->VideoMode = 0x03U;
    Bda->VideoColumns = BIOS_TEXT_COLUMNS;
    Bda->VideoPageSize = 0x1000U;
    Bda->CursorEndScanLine = 7U;
    Bda->CursorStartScanLine = 6U;
    Bda->CrtcBasePort = 0x03D4U;
    Bda->CrtModeControlValue = 10U;
    Bda->SoftResetFlag = BIOS_DEFAULT_SOFT_RESET_FLAG;
    Bda->HardDiskCount = (Context->DiskCount >= 2U) ? 1U : 0U;
    Bda->KeyboardBufferStart = BIOS_KEYBOARD_BUFFER_START_OFFSET;
    Bda->KeyboardBufferEnd = BIOS_KEYBOARD_BUFFER_END_OFFSET;
    Bda->VideoRows = BIOS_TEXT_ROWS;
    Bda->BootDrive = Context->BootDrive;
    Bda->CursorVisible = 1U;
    Bda->PitChannel0Divisor = 0xFFFFU;

    BiosFillWords(TextVram, 0x0700U, BIOS_TEXT_CELL_COUNT);
    BiosFillWords(Context->TextShadowBuffer, 0x0700U, BIOS_TEXT_CELL_COUNT);
    BiosFillWords(Context->CursorCharBuffer, 0x0700U, BIOS_TEXT_CELL_COUNT);

    BiosWritePort8(Context, BIOS_PORT_PPI_SPEAKER, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_KBD_DATA, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_KBD_STATUS, 0x00U);

    for (Port = 0x0001U; Port < 0x0FFFU; ++Port)
    {
        if (Port == BIOS_PORT_PIT_CHANNEL0 ||
            Port == BIOS_PORT_PIT_CHANNEL2 ||
            Port == BIOS_PORT_HGC_MODE ||
            Port == BIOS_PORT_KBD_DATA ||
            Port == BIOS_PORT_PPI_SPEAKER ||
            Port == BIOS_PORT_KBD_STATUS ||
            Port == BIOS_PORT_VBIOS_PACKET)
        {
            continue;
        }
        BiosWritePort8(Context, Port, 0xFFU);
    }

    BiosWritePort8(Context, BIOS_PORT_CGA_STATUS, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_HGC_STATUS, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_LPT1_DATA, 0x00U);
    BiosWritePort8(Context, BIOS_PORT_PPI_PARITY, 0x00U);

    if (Context->Callbacks.QueryRtcTime != MO_NULL)
    {
        Context->Callbacks.QueryRtcTime(
            Context->Callbacks.UserContext,
            &RtcTime);
        Context->LastInt8Milliseconds = RtcTime.Milliseconds;
    }

    if (Context->Callbacks.ReadDiskBytes != MO_NULL)
    {
        MO_UINT8 BackendIndex = (MO_UINT8)(
            (Context->BootDrive == BIOS_DRIVE_NUMBER_HARD_DISK)
                ? BIOS_DISK_BACKEND_HARD_DISK
                : BIOS_DISK_BACKEND_FLOPPY);
        PMO_UINT8 BootSector =
            Context->MemoryBase + BIOS_BOOT_SECTOR_PHYSICAL_BASE;
        MO_UINT32 BytesRead = Context->Callbacks.ReadDiskBytes(
            Context->Callbacks.UserContext,
            BackendIndex,
            0ULL,
            BootSector,
            BIOS_SECTOR_SIZE);

        if (BytesRead > 0U && BackendIndex == BIOS_DISK_BACKEND_FLOPPY)
        {
            MO_UINT8 BpbSpt = BootSector[24];
            if (BpbSpt == 9U || BpbSpt == 18U)
            {
                Context->FloppySectorsPerTrack = BpbSpt;
                BiosUpdateFloppyParameterVector(Context);
            }
        }
        Bda->DiskLastStatus = (BytesRead > 0U) ? 0x00U : 0x04U;
    }

    Registers->Flags = 0x0000U;
    Registers->Ax = (Bda->DiskLastStatus == 0U) ? 0x0001U : 0x0400U;
    Registers->Bx = BIOS_BOOT_SECTOR_OFFSET;
    Registers->Cx = 0x0001U;
    Registers->Dh = 0x00U;
    Registers->Dl = Context->BootDrive;
    Registers->Ds = BIOS_BOOT_SECTOR_SEGMENT;
    Registers->Es = BIOS_BOOT_SECTOR_SEGMENT;
    Registers->Ss = BIOS_BOOT_SECTOR_SEGMENT;
    Registers->Sp = BIOS_BOOT_SECTOR_OFFSET;
    Registers->Cs = BIOS_BOOT_SECTOR_SEGMENT;
    Registers->Ip = BIOS_BOOT_SECTOR_OFFSET;

    return BIOS_ACTION_JUMP;
}

static MO_UINT8 BiosFlushPendingGuestHooks(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    if (Context->PendingScancodeCount > 0U &&
        !BiosIsDefaultIvtHandler(Context, 0x09U))
    {
        MO_UINT8 Scancode =
            Context->PendingScancodes[Context->PendingScancodeHead];
        Context->PendingScancodeHead = (MO_UINT8)(
            (Context->PendingScancodeHead + 1U) %
            BIOS_PENDING_SCANCODE_CAPACITY);
        --Context->PendingScancodeCount;

        BiosWritePort8(Context, BIOS_PORT_KBD_STATUS, 1U);
        BiosWritePort8(Context, BIOS_PORT_KBD_DATA, Scancode);

        if (Context->PendingScancodeCount > 0U)
        {
            BiosPushGuestWord(Context, Registers, Registers->Flags);
            BiosPushGuestWord(Context, Registers, BIOS_SYSTEM_ROM_SEGMENT);
            BiosPushGuestWord(
                Context,
                Registers,
                (MO_UINT16)(BIOS_IRET_TRAP_OFFSET + 0x0BU));
        }
        BiosRedirectToGuestVector(Context, Registers, 0x09U);
        return BIOS_ACTION_JUMP;
    }

    if (Context->PendingTimerHooks > 0U)
    {
        --Context->PendingTimerHooks;
        if (Context->PendingTimerHooks > 0U)
        {
            BiosPushGuestWord(Context, Registers, Registers->Flags);
            BiosPushGuestWord(Context, Registers, BIOS_SYSTEM_ROM_SEGMENT);
            BiosPushGuestWord(
                Context,
                Registers,
                (MO_UINT16)(BIOS_IRET_TRAP_OFFSET + 0x0BU));
        }
        if (!BiosIsDefaultIvtHandler(Context, 0x08U))
        {
            BiosRedirectToGuestVector(Context, Registers, 0x08U);
            return BIOS_ACTION_JUMP;
        }
        if (!BiosIsDefaultIvtHandler(Context, 0x1CU))
        {
            BiosRedirectToGuestVector(Context, Registers, 0x1CU);
            return BIOS_ACTION_JUMP;
        }
    }

    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt07(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    MO_UINT8 KeyAl = Bda->PendingKeystrokeAscii;
    MO_UINT8 KeyAh = Bda->PendingKeystrokeModifiers;

    Bda->PendingKeystrokeModifiers = 0U;
    Context->LastKeyFromWindow = 0U;

    if ((KeyAh & 0x04U) != 0U)
    {
        MO_UINT16 MaskedKey =
            (MO_UINT16)((((MO_UINT16)(KeyAh & 0x07U)) << 8) | KeyAl);
        MO_UINT8 Scancode = 0U;

        Bda->KeyboardFlags1 = 0U;
        Bda->KeyboardFlags2 = 0U;
        Context->LastKeyFromWindow = ((KeyAh & 0x40U) != 0U) ? 2U : 1U;

        if (MaskedKey == 0x052FU || MaskedKey == 0x0530U)
        {
            MO_UINT8 UpBit = (MO_UINT8)(KeyAh & 0x40U);
            BiosDeliverScancode(Context, (MO_UINT8)(0x36U + UpBit + UpBit));
            return BiosFlushPendingGuestHooks(Context, Registers);
        }
        if (MaskedKey == 0x0533U || MaskedKey == 0x0534U)
        {
            MO_UINT8 UpBit = (MO_UINT8)(KeyAh & 0x40U);
            BiosDeliverScancode(Context, (MO_UINT8)(0x38U + UpBit + UpBit));
            return BiosFlushPendingGuestHooks(Context, Registers);
        }
        if (MaskedKey == 0x0531U || MaskedKey == 0x0532U)
        {
            MO_UINT8 UpBit = (MO_UINT8)(KeyAh & 0x40U);
            BiosDeliverScancode(Context, (MO_UINT8)(0x1DU + UpBit + UpBit));
            return BiosFlushPendingGuestHooks(Context, Registers);
        }

        if ((KeyAh & 0x08U) != 0U)
        {
            Bda->KeyboardFlags1 = (MO_UINT8)(Bda->KeyboardFlags1 + 8U);
            Bda->KeyboardFlags2 = (MO_UINT8)(Bda->KeyboardFlags2 + 2U);
        }
        if ((KeyAh & 0x20U) != 0U)
        {
            Bda->KeyboardFlags1 = (MO_UINT8)(Bda->KeyboardFlags1 + 4U);
        }
        if ((KeyAh & 0x10U) != 0U)
        {
            Bda->KeyboardFlags1 = (MO_UINT8)(Bda->KeyboardFlags1 + 1U);
        }

        MaskedKey = (MO_UINT16)((((MO_UINT16)(KeyAh & 0x01U)) << 8) | KeyAl);
        if (MaskedKey > 0x0125U)
        {
            return BIOS_ACTION_IRET;
        }

        if (MaskedKey >= 0x011AU)
        {
            MO_UINT16 FnCode = (MO_UINT16)(MaskedKey - 0x00DFU);
            if (FnCode >= 0x0045U)
            {
                FnCode = (MO_UINT16)(FnCode + 0x0012U);
            }
            Scancode = (MO_UINT8)FnCode;
            KeyAl = 0U;
        }
        else if (MaskedKey >= 0x0116U && MaskedKey <= 0x0119U)
        {
            Scancode = g_BiosPageNavScancodeTable[MaskedKey - 0x0116U];
            KeyAl = 0U;
        }
        else if (MaskedKey >= 0x0111U)
        {
            if ((MaskedKey - 0x0111U) < 4U)
            {
                Scancode = g_BiosUnixCursorScancodeTable[MaskedKey - 0x0111U];
            }
            KeyAl = 0U;
            Bda->PendingKeystrokeAscii = 0U;
        }
        else
        {
            if (KeyAl == 0x7FU)
            {
                KeyAl = 0x08U;
            }
            Scancode = g_BiosAsciiToScancodeTable[KeyAl & 0x7FU];
        }

        if (Context->LastKeyFromWindow == 2U)
        {
            Scancode = (MO_UINT8)(Scancode + 0x80U);
        }
        else
        {
            Bda->PendingKeystrokeAscii = KeyAl;
        }

        BiosDeliverScancode(Context, Scancode);
        return BiosFlushPendingGuestHooks(Context, Registers);
    }

    if (KeyAl == 0U)
    {
        return BIOS_ACTION_IRET;
    }

    if (KeyAl == 0x7FU)
    {
        KeyAl = 0x08U;
        Bda->PendingKeystrokeAscii = 0x08U;
    }

    if (Bda->NextKeyFunctionFlag != 1U)
    {
        if (KeyAl == 0x01U)
        {
            Bda->KeyboardFlags1 = 8U;
            Bda->KeyboardFlags2 = 2U;
            BiosDeliverScancode(Context, 0x38U);
            Bda->NextKeyAltFlag = 1U;
            return BiosFlushPendingGuestHooks(Context, Registers);
        }
        if (KeyAl == 0x06U)
        {
            Bda->NextKeyFunctionFlag = 1U;
            return BIOS_ACTION_IRET;
        }

        if (Bda->NoTranslateScancodeFlag == 1U)
        {
            Bda->NoTranslateScancodeFlag = 0U;
            Bda->PendingKeystrokeAscii = 0U;
            goto FinishConsoleKey;
        }
        Bda->NoTranslateScancodeFlag = 0U;

        if (KeyAl == 0xE0U)
        {
            Bda->NoTranslateScancodeFlag = 1U;
            return BIOS_ACTION_IRET;
        }

        if (KeyAl == 0x1BU)
        {
            if (Bda->EscapeSequenceState == 1U)
            {
                Bda->PendingKeystrokeAscii = 0x1BU;
                BiosPressAndReleaseKey(Context, 0x01U);
            }
            Bda->EscapeSequenceState = 1U;
            return BiosFlushPendingGuestHooks(Context, Registers);
        }

        if (Bda->EscapeSequenceState == 1U)
        {
            if (KeyAl == '[')
            {
                Bda->EscapeSequenceState = 2U;
                return BIOS_ACTION_IRET;
            }
            Bda->PendingKeystrokeAscii = 0x1BU;
            BiosPressAndReleaseKey(Context, 0x01U);
            Bda->EscapeSequenceState = 0U;
            Bda->PendingKeystrokeAscii = KeyAl;
        }

        if (Bda->EscapeSequenceState == 2U)
        {
            Bda->KeyboardFlags1 = 0U;
            Bda->KeyboardFlags2 = 0U;
            KeyAl = g_BiosUnixCursorScancodeTable[(MO_UINT8)(KeyAl - 'A') & 3U];
            Bda->PendingKeystrokeAscii = 0U;
            goto FinishConsoleKey;
        }

        {
            MO_UINT8 ShiftFlag = g_BiosAsciiToShiftTable[KeyAl & 0x7FU];
            MO_UINT8 AltBits = (MO_UINT8)(Bda->NextKeyAltFlag << 3);
            MO_UINT8 Flags1 = (MO_UINT8)(ShiftFlag + AltBits);
            MO_UINT8 OrigAscii = Bda->PendingKeystrokeAscii;

            if (OrigAscii != 0U &&
                OrigAscii <= 0x1AU &&
                OrigAscii != 0x0DU &&
                OrigAscii != 0x0AU &&
                OrigAscii != 0x08U &&
                OrigAscii != 0x09U)
            {
                Flags1 = (MO_UINT8)(Flags1 + 4U);
                BiosDeliverScancode(Context, 0x1DU);
            }

            Bda->KeyboardFlags1 = Flags1;
            Bda->KeyboardFlags2 = (MO_UINT8)(AltBits >> 2);

            if ((ShiftFlag & 0x01U) != 0U)
            {
                BiosDeliverScancode(Context, 0x36U);
            }
        }
    }

    KeyAl = g_BiosAsciiToScancodeTable[Bda->PendingKeystrokeAscii & 0x7FU];
    if (Bda->NextKeyFunctionFlag == 1U &&
        Bda->PendingKeystrokeAscii != 1U &&
        Bda->PendingKeystrokeAscii != 6U)
    {
        Bda->PendingKeystrokeAscii = 0U;
        KeyAl = (MO_UINT8)(KeyAl + 0x39U);
    }

FinishConsoleKey:
    Bda->EscapeSequenceState = 0U;
    Bda->EscapeFlagLast = 0U;
    if (Bda->NextKeyAltFlag == 1U)
    {
        Bda->PendingKeystrokeAscii = 0U;
    }

    BiosPressAndReleaseKey(Context, KeyAl);

    if (KeyAl != 0xE0U)
    {
        if ((Bda->KeyboardFlags1 & 0x01U) != 0U)
        {
            BiosDeliverScancode(Context, 0xB6U);
        }
        if ((Bda->KeyboardFlags1 & 0x04U) != 0U)
        {
            BiosDeliverScancode(Context, 0x9DU);
        }
        {
            MO_UINT8 WasAlt = Bda->NextKeyAltFlag;
            Bda->NextKeyAltFlag = 0U;
            Bda->NextKeyFunctionFlag = 0U;
            if (WasAlt == 1U)
            {
                BiosDeliverScancode(Context, 0xB8U);
            }
        }
    }

    return BiosFlushPendingGuestHooks(Context, Registers);
}

MO_UINT8 BiosHandleInt09(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UINT8 Scancode = BiosReadPort8(Context, BIOS_PORT_KBD_DATA);

    MO_UNREFERENCED_PARAMETER(Registers);
    BiosProcessStandardInt09Scancode(Context, Scancode);
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt08(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    if (!BiosIsDefaultIvtHandler(Context, 0x1CU))
    {
        BiosRedirectToGuestVector(Context, Registers, 0x1CU);
        return BIOS_ACTION_JUMP;
    }
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt1C(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    MO_UNREFERENCED_PARAMETER(Registers);
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt0A(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    BIOS_RTC_TIME RtcTime = { 0 };
    MO_INT32 ElapsedMs = 0;
    MO_UINT32 Divisor = 0U;
    MO_UINT32 Ticks = 0U;
    MO_UINT8 HgcStatus = 0U;

    BiosUpdateTextVideoDriver(Context);

    if (Context->Callbacks.QueryRtcTime != MO_NULL)
    {
        Context->Callbacks.QueryRtcTime(
            Context->Callbacks.UserContext,
            &RtcTime);
    }

    ElapsedMs = (MO_INT32)RtcTime.Milliseconds -
        (MO_INT32)Context->LastInt8Milliseconds;
    while (ElapsedMs < 0)
    {
        ElapsedMs += 1000;
    }

    Divisor = Bda->PitChannel0Divisor;
    if (Divisor == 0U)
    {
        Divisor = 0xFFFFU;
    }

    Ticks = ((MO_UINT32)ElapsedMs * 1193U) / Divisor;
    if (Ticks > 0U)
    {
        Bda->DailyTimerCounter += Ticks;
        Context->LastInt8Milliseconds = RtcTime.Milliseconds;

        if (!BiosIsDefaultIvtHandler(Context, 0x08U) ||
            !BiosIsDefaultIvtHandler(Context, 0x1CU))
        {
            Context->PendingTimerHooks = (MO_UINT16)(
                Context->PendingTimerHooks + (MO_UINT16)Ticks);
        }

        if (Context->LastKeyFromWindow == 0U)
        {
            if (Bda->KeyNowDownScancode != 0U)
            {
                MO_UINT8 ReleaseCode =
                    (MO_UINT8)(Bda->KeyNowDownScancode + 0x80U);
                Bda->KeyNowDownScancode = 0U;
                BiosDeliverScancode(Context, ReleaseCode);
            }

            if (Bda->EscapeSequenceState == 1U)
            {
                if (Bda->EscapeFlagLast == 1U)
                {
                    Bda->EscapeSequenceState = 0U;
                    Bda->EscapeFlagLast = 0U;
                    Bda->PendingKeystrokeAscii = 0x1BU;
                    BiosPressAndReleaseKey(Context, 0x01U);
                }
                else
                {
                    ++Bda->EscapeFlagLast;
                }
            }
        }
    }

    HgcStatus = BiosReadPort8(Context, BIOS_PORT_HGC_STATUS);
    BiosWritePort8(
        Context,
        BIOS_PORT_HGC_STATUS,
        (MO_UINT8)(HgcStatus ^ 0x80U));

    return BiosFlushPendingGuestHooks(Context, Registers);
}

static MO_VOID BiosSetCursorPositionAndSyncAnsi(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Row,
    _Mo_In_ MO_UINT8 Column)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);

    Bda->CursorRow = Row;
    Bda->CrtCursorRow = Row;
    Bda->CursorColumn = Column;
    Bda->CrtCursorColumn = Column;

    if (Row > 24U || Column > 79U)
    {
        BiosAnsiHideCursor(Context);
        return;
    }

    BiosAnsiSetCursorPosition(Context, Row, Column);
    if (Bda->CursorVisible == 1U)
    {
        BiosAnsiShowCursor(Context);
    }
}

static MO_VOID BiosAdvanceCursorAfterWrite(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Character)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);

    if (Character == 0x08U)
    {
        if (Bda->CursorColumn > 0U)
        {
            --Bda->CursorColumn;
            --Bda->CrtCursorColumn;
        }
        else
        {
            Bda->CursorColumn = 0U;
            Bda->CrtCursorColumn = 0U;
        }
        return;
    }

    if (Character == 0x0DU)
    {
        Bda->CursorColumn = 0U;
        Bda->CrtCursorColumn = 0U;
        return;
    }

    if (Character != 0x0AU)
    {
        ++Bda->CursorColumn;
        ++Bda->CrtCursorColumn;
        if (Bda->CursorColumn < BIOS_TEXT_COLUMNS)
        {
            return;
        }
    }

    Bda->CursorColumn = 0U;
    Bda->CrtCursorColumn = 0U;
    ++Bda->CursorRow;
    ++Bda->CrtCursorRow;

    if (Bda->CursorRow >= BIOS_TEXT_ROWS)
    {
        Bda->CursorRow = 24U;
        Bda->CrtCursorRow = 24U;
        BiosScrollWindowVram(
            Context,
            MO_FALSE,
            1U,
            0x07U,
            0U,
            0U,
            24U,
            79U);
    }
}

MO_UINT8 BiosHandleInt10(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);

    switch (Registers->Ah)
    {
    case 0x00U: // Set video mode
    {
        MO_UINT8 Mode = Registers->Al;
        if (Mode == 4U || Mode == 5U || Mode == 6U)
        {
            Bda->VideoMode = Mode;
            Bda->CgaGraphicsModeFlag = 1U;
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x01U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x28U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x06U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x64U);
            BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x8AU);
            BiosClearScreen(Context, 0x07U);
            Registers->Ax = 0x0030U;
        }
        else
        {
            BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x00U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x01U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x2DU);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x06U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x57U);
            Bda->CgaGraphicsModeFlag = 0U;
            if (Mode == 2U || Mode == 7U)
            {
                Mode = 3U;
            }
            Bda->VideoMode = Mode;
            BiosClearScreen(Context, 0x07U);
            Registers->Al = (Mode == 6U) ? 0x3FU : 0x30U;
            BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x00U);
        }
        break;
    }

    case 0x01U: // Set cursor shape
        if ((Registers->Ch & 0x60U) == 0x20U)
        {
            Bda->CursorVisible = 0U;
            BiosAnsiHideCursor(Context);
        }
        else
        {
            Bda->CursorVisible = 1U;
            BiosAnsiShowCursor(Context);
        }
        break;

    case 0x02U: // Set cursor position
        BiosSetCursorPositionAndSyncAnsi(
            Context,
            Registers->Dh,
            Registers->Dl);
        break;

    case 0x03U: // Get cursor position and shape
        Registers->Cx = 0x0607U;
        Registers->Dl = Bda->CursorColumn;
        Registers->Dh = Bda->CursorRow;
        break;

    case 0x06U: // Scroll window up
    case 0x07U: // Scroll window down
    {
        MO_BOOL ScrollDown = (Registers->Ah == 0x07U) ? MO_TRUE : MO_FALSE;
        MO_UINT8 Lines = Registers->Al;
        MO_BOOL FullClear = MO_FALSE;

        BiosEmitAnsiBackgroundFromAttribute(Context, Registers->Bh);

        if (Lines == 0U && Registers->Cx == 0U && Registers->Dh >= 0x18U)
        {
            FullClear = ScrollDown
                ? ((Registers->Dl == 0x4FU) ? MO_TRUE : MO_FALSE)
                : ((Registers->Dl >= 0x4FU) ? MO_TRUE : MO_FALSE);
        }
        if (FullClear)
        {
            BiosClearScreen(Context, Registers->Bh);
            break;
        }

        {
            MO_UINT8 AnsiLines = (Lines == 0U) ? 25U : Lines;
            BiosPutString(Context, "\x1B[");
            if (!(Registers->Ch == 0U && Registers->Dh == 24U))
            {
                BiosPutDecimalByte(Context, (MO_UINT8)(Registers->Ch + 1U));
                BiosPutChar(Context, ';');
                BiosPutDecimalByte(Context, (MO_UINT8)(Registers->Dh + 1U));
            }
            BiosPutChar(Context, 'r');

            BiosPutString(Context, "\x1B[");
            if (AnsiLines == 1U)
            {
                BiosPutChar(Context, ScrollDown ? 'D' : 'M');
            }
            else
            {
                BiosPutDecimalByte(Context, AnsiLines);
                BiosPutChar(Context, ScrollDown ? 'T' : 'S');
            }
        }

        BiosSetCursorPositionAndSyncAnsi(
            Context,
            Bda->CursorRow,
            Bda->CursorColumn);
        BiosScrollWindowVram(
            Context,
            ScrollDown,
            Lines,
            Registers->Bh,
            Registers->Ch,
            Registers->Cl,
            Registers->Dh,
            Registers->Dl);
        break;
    }

    case 0x08U: // Read character and attribute at cursor
    {
        MO_UINT32 CellIndex =
            (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS + Bda->CursorColumn;
        Registers->Ah = 0x07U;
        Registers->Al = (CellIndex < BIOS_TEXT_CELL_COUNT)
            ? (MO_UINT8)(Context->CursorCharBuffer[CellIndex] & 0xFFU)
            : 0x00U;
        break;
    }

    case 0x09U: // Write character and attribute at cursor
    {
        MO_UINT32 CellIndex =
            (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS + Bda->CursorColumn;
        MO_UINT8 Attribute = Registers->Bl;
        MO_UINT8 Bright = (MO_UINT8)((Attribute >> 3) & 0x01U);
        MO_UINT8 FgAnsi = g_BiosCgaToAnsiColorTable[Attribute & 0x07U];
        MO_UINT8 BgAnsi = (MO_UINT8)(
            g_BiosCgaToAnsiColorTable[(Attribute >> 4) & 0x07U] + 10U);
        MO_UINT16 RepeatCount = Registers->Cx;

        if (CellIndex < BIOS_TEXT_CELL_COUNT)
        {
            Context->CursorCharBuffer[CellIndex] =
                (MO_UINT16)((((MO_UINT16)Attribute) << 8) | Registers->Al);
        }

        BiosPutString(Context, "\x1B[");
        BiosPutDecimalByte(Context, Bright);
        BiosPutChar(Context, ';');
        BiosPutDecimalByte(Context, FgAnsi);
        BiosPutChar(Context, ';');
        BiosPutDecimalByte(Context, BgAnsi);
        BiosPutChar(Context, 'm');

        do
        {
            BiosPutChar(Context, Registers->Al);
            --RepeatCount;
        } while (RepeatCount != 0U);

        BiosPutString(Context, "\x1B[0m");
        BiosAdvanceCursorAfterWrite(Context, Registers->Al);
        break;
    }

    case 0x0EU: // Teletype output
    {
        MO_UINT32 CellIndex =
            (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS + Bda->CursorColumn;
        if (CellIndex < BIOS_TEXT_CELL_COUNT)
        {
            Context->CursorCharBuffer[CellIndex] =
                (MO_UINT16)(0x0700U | Registers->Al);
        }
        BiosPutChar(Context, Registers->Al);
        BiosAdvanceCursorAfterWrite(Context, Registers->Al);
        break;
    }

    case 0x0FU: // Get current video mode
        Registers->Ah = BIOS_TEXT_COLUMNS;
        Registers->Al = Bda->VideoMode;
        Registers->Bh = 0U;
        break;

    default:
        break;
    }

    return BIOS_ACTION_IRET;
}

MO_EXTERN_C MO_VOID MOAPI BiosVbiosPortWriteByte(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Value)
{
    if (Value == BIOS_VBIOS_SYNC_MAGIC)
    {
        Context->VbiosPacketSynced = MO_TRUE;
        Context->VbiosWriteIndex = 0U;
        Context->VbiosReadIndex = 0U;
    }
    else
    {
        Context->VbiosPacketSynced = MO_FALSE;
    }
}

MO_EXTERN_C MO_VOID MOAPI BiosVbiosPortWriteWord(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT16 Value)
{
    BIOS_REGISTERS Registers = { 0 };

    if (!Context->VbiosPacketSynced ||
        Context->VbiosWriteIndex >= BIOS_VBIOS_PACKET_WORD_COUNT)
    {
        Context->VbiosPacketSynced = MO_FALSE;
        return;
    }

    Context->VbiosPacketWords[Context->VbiosWriteIndex] = Value;
    ++Context->VbiosWriteIndex;

    if (Context->VbiosWriteIndex == BIOS_VBIOS_PACKET_WORD_COUNT)
    {
        Registers.Ax = Context->VbiosPacketWords[0];
        Registers.Bx = Context->VbiosPacketWords[1];
        Registers.Cx = Context->VbiosPacketWords[2];
        Registers.Dx = Context->VbiosPacketWords[3];
        Registers.Si = Context->VbiosPacketWords[4];
        Registers.Di = Context->VbiosPacketWords[5];
        Registers.Bp = Context->VbiosPacketWords[6];
        Registers.Ds = Context->VbiosPacketWords[7];
        Registers.Es = Context->VbiosPacketWords[8];
        Registers.Flags = Context->VbiosPacketWords[9];

        BiosHandleInt10(Context, &Registers);

        Context->VbiosPacketWords[0] = Registers.Flags;
        Context->VbiosPacketWords[1] = Registers.Es;
        Context->VbiosPacketWords[2] = Registers.Ds;
        Context->VbiosPacketWords[3] = Registers.Bp;
        Context->VbiosPacketWords[4] = Registers.Di;
        Context->VbiosPacketWords[5] = Registers.Si;
        Context->VbiosPacketWords[6] = Registers.Dx;
        Context->VbiosPacketWords[7] = Registers.Cx;
        Context->VbiosPacketWords[8] = Registers.Bx;
        Context->VbiosPacketWords[9] = Registers.Ax;
        Context->VbiosReadIndex = 0U;
    }
}

MO_EXTERN_C MO_UINT16 MOAPI BiosVbiosPortReadWord(
    _Mo_InOut_ PBIOS_CONTEXT Context)
{
    MO_UINT16 Value = 0xFFFFU;

    if (Context->VbiosPacketSynced &&
        Context->VbiosWriteIndex == BIOS_VBIOS_PACKET_WORD_COUNT &&
        Context->VbiosReadIndex < BIOS_VBIOS_PACKET_WORD_COUNT)
    {
        Value = Context->VbiosPacketWords[Context->VbiosReadIndex];
        ++Context->VbiosReadIndex;
        if (Context->VbiosReadIndex == BIOS_VBIOS_PACKET_WORD_COUNT)
        {
            Context->VbiosPacketSynced = MO_FALSE;
        }
    }

    return Value;
}

MO_UINT8 BiosHandleInt11(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    Registers->Ax = BiosGetBda(Context)->EquipmentWord;
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt12(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    Registers->Ax = BiosGetBda(Context)->ConventionalMemoryKilobytes;
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt13(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);

    if (Registers->Ah == 0x00U)
    {
        BiosSetCarryFlag(Registers, MO_FALSE);
        return BIOS_ACTION_IRET;
    }

    if (Registers->Ah == 0x01U)
    {
        Registers->Ah = Bda->DiskLastStatus;
        BiosSetCarryFlag(
            Registers,
            (Registers->Ah != 0U) ? MO_TRUE : MO_FALSE);
        return BIOS_ACTION_IRET;
    }

    if (Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK &&
        Context->DiskCount < 2U)
    {
        Registers->Ah = 15U;
        BiosSetCarryFlag(Registers, MO_TRUE);
        return BIOS_ACTION_IRET;
    }

    switch (Registers->Ah)
    {
    case 0x02U: // Read disk sectors
    {
        MO_UINT8 Backend = 0U;
        MO_UINT32 Lba = 0U;
        MO_UINT32 ByteCount = (MO_UINT32)Registers->Al * BIOS_SECTOR_SIZE;
        MO_UINT32 PhysBuffer =
            BiosMakePhysicalAddress(Registers->Es, Registers->Bx);
        MO_UINT32 BytesRead = 0U;

        if (Registers->Dl == BIOS_DRIVE_NUMBER_FLOPPY)
        {
            if (Registers->Cl > Context->FloppySectorsPerTrack)
            {
                Registers->Ah = 4U;
                Bda->DiskLastStatus = Registers->Ah;
                BiosSetCarryFlag(Registers, MO_TRUE);
                break;
            }
            Backend = BIOS_DISK_BACKEND_FLOPPY;
        }
        else if (Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK)
        {
            Backend = BIOS_DISK_BACKEND_HARD_DISK;
        }
        else
        {
            Registers->Ah = 1U;
            BiosSetCarryFlag(Registers, MO_TRUE);
            break;
        }

        Lba = BiosConvertChsToLba(
            Context,
            Backend,
            Registers->Ch,
            Registers->Cl,
            Registers->Dh);

        if (Context->Callbacks.ReadDiskBytes != MO_NULL &&
            ByteCount > 0U &&
            (PhysBuffer + ByteCount) <= 0x100000U)
        {
            BytesRead = Context->Callbacks.ReadDiskBytes(
                Context->Callbacks.UserContext,
                Backend,
                (MO_UINT64)Lba * BIOS_SECTOR_SIZE,
                Context->MemoryBase + PhysBuffer,
                ByteCount);
        }

        Registers->Al = (MO_UINT8)(BytesRead >> 9);
        if (Registers->Al == 0U)
        {
            Registers->Ah = 4U;
            Bda->DiskLastStatus = Registers->Ah;
            BiosSetCarryFlag(Registers, MO_TRUE);
            break;
        }

        if (Backend == BIOS_DISK_BACKEND_FLOPPY &&
            Registers->Dh == 0U &&
            Registers->Cx == 0x0001U)
        {
            MO_UINT8 BpbSpt = Context->MemoryBase[PhysBuffer + 24U];
            if (BpbSpt == 9U || BpbSpt == 18U)
            {
                Context->FloppySectorsPerTrack = BpbSpt;
                BiosUpdateFloppyParameterVector(Context);
            }
        }

        Registers->Ah = 0U;
        Bda->DiskLastStatus = 0U;
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;
    }

    case 0x03U: // Write disk sectors
    {
        MO_UINT8 Backend = 0U;
        MO_UINT32 Lba = 0U;
        MO_UINT32 SectorCount = Registers->Al;
        MO_UINT32 ByteCount = SectorCount * BIOS_SECTOR_SIZE;
        MO_UINT32 PhysBuffer =
            BiosMakePhysicalAddress(Registers->Es, Registers->Bx);
        MO_UINT32 BytesWritten = 0U;

        if (Registers->Dl == BIOS_DRIVE_NUMBER_FLOPPY)
        {
            Backend = BIOS_DISK_BACKEND_FLOPPY;
        }
        else if (Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK)
        {
            Backend = BIOS_DISK_BACKEND_HARD_DISK;
        }
        else
        {
            Registers->Ah = 1U;
            BiosSetCarryFlag(Registers, MO_TRUE);
            break;
        }

        Lba = BiosConvertChsToLba(
            Context,
            Backend,
            Registers->Ch,
            Registers->Cl,
            Registers->Dh);

        if (Backend == BIOS_DISK_BACKEND_HARD_DISK &&
            (Lba + SectorCount) > Context->HardDiskTotalSectors)
        {
            Registers->Ah = 4U;
            Bda->DiskLastStatus = Registers->Ah;
            BiosSetCarryFlag(Registers, MO_TRUE);
            break;
        }

        if (Context->Callbacks.WriteDiskBytes != MO_NULL &&
            ByteCount > 0U &&
            (PhysBuffer + ByteCount) <= 0x100000U)
        {
            BytesWritten = Context->Callbacks.WriteDiskBytes(
                Context->Callbacks.UserContext,
                Backend,
                (MO_UINT64)Lba * BIOS_SECTOR_SIZE,
                Context->MemoryBase + PhysBuffer,
                ByteCount);
        }

        Registers->Al = (MO_UINT8)(BytesWritten >> 9);
        if (Registers->Al == 0U)
        {
            Registers->Ah = 4U;
            Bda->DiskLastStatus = Registers->Ah;
            BiosSetCarryFlag(Registers, MO_TRUE);
            break;
        }

        Registers->Ah = 0U;
        Bda->DiskLastStatus = 0U;
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;
    }

    case 0x04U: // Verify sectors
    case 0x05U: // Format track
    case 0x0CU: // Seek cylinder
    case 0x16U: // Detect disk change
        Registers->Ah = 0U;
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;

    case 0x08U: // Get drive parameters
        if (Registers->Dl == BIOS_DRIVE_NUMBER_FLOPPY)
        {
            Registers->Es = BIOS_SYSTEM_ROM_SEGMENT;
            Registers->Di = (Context->FloppySectorsPerTrack == 9U)
                ? BIOS_INT1E_9SPT_OFFSET
                : BIOS_INT1E_18SPT_OFFSET;
            Registers->Ax = 0U;
            Registers->Bx = 4U;
            Registers->Ch = 0x4FU;
            Registers->Cl = Context->FloppySectorsPerTrack;
            Registers->Dx = 0x0101U;
            Bda->DiskLastStatus = 0U;
            BiosSetCarryFlag(Registers, MO_FALSE);
        }
        else if (Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK)
        {
            Registers->Ax = 0U;
            Registers->Bx = 0U;
            Registers->Dl = 1U;
            Registers->Dh = (MO_UINT8)Context->HardDiskMaxHead;
            Registers->Ch = (MO_UINT8)(Context->HardDiskMaxTrack & 0xFFU);
            Registers->Cl = (MO_UINT8)(
                ((Context->HardDiskMaxTrack >> 2) & 0xC0U) |
                (Context->HardDiskMaxSector & 0x3FU));
            Bda->DiskLastStatus = 0U;
            BiosSetCarryFlag(Registers, MO_FALSE);
        }
        else
        {
            Registers->Ah = 1U;
            Bda->DiskLastStatus = 1U;
            BiosSetCarryFlag(Registers, MO_TRUE);
        }
        break;

    case 0x10U: // Check if hard drive ready
        if (Context->DiskCount == 2U &&
            Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK)
        {
            Registers->Ah = 0U;
            BiosSetCarryFlag(Registers, MO_FALSE);
        }
        else
        {
            BiosSetCarryFlag(Registers, MO_TRUE);
        }
        break;

    case 0x15U: // Get disk type
        if (Registers->Dl == BIOS_DRIVE_NUMBER_FLOPPY)
        {
            Registers->Ah = 1U;
            BiosSetCarryFlag(Registers, MO_FALSE);
        }
        else if (Registers->Dl == BIOS_DRIVE_NUMBER_HARD_DISK)
        {
            Registers->Ah = 3U;
            Registers->Cx =
                (MO_UINT16)(Context->HardDiskTotalSectors >> 16);
            Registers->Dx =
                (MO_UINT16)(Context->HardDiskTotalSectors & 0xFFFFU);
            BiosSetCarryFlag(Registers, MO_FALSE);
        }
        else
        {
            Registers->Ah = 15U;
            Bda->DiskLastStatus = 15U;
            BiosSetCarryFlag(Registers, MO_TRUE);
        }
        break;

    default:
        Registers->Ah = 1U;
        BiosSetCarryFlag(Registers, MO_TRUE);
        break;
    }

    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt14(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    if (Registers->Ah == 0x00U)
    {
        Registers->Ax = 0x0000U;
    }
    BiosSetCarryFlag(Registers, MO_TRUE);
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt15(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    Registers->Ah = 0x86U;
    BiosSetCarryFlag(Registers, MO_TRUE);
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt16(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT8 BdaBytes = (PMO_UINT8)Bda;

    switch (Registers->Ah)
    {
    case 0x00U: // Read keystroke (blocking)
        if (Bda->KeyboardBufferHead == Bda->KeyboardBufferTail)
        {
            Registers->Flags |= BIOS_FLAG_IF;
            return BIOS_ACTION_WAIT;
        }
        {
            MO_UINT16 Head = Bda->KeyboardBufferHead;
            if (Head <= 0x00FEU)
            {
                Registers->Al = BdaBytes[Head];
                Registers->Ah = BdaBytes[Head + 1U];
            }
            Bda->KeyboardBufferHead = (MO_UINT16)(Head + 2U);
            BiosAdjustKeyboardBuffer(Bda);
        }
        break;

    case 0x01U: // Check for keystroke (non-blocking, updates caller ZF)
        if (Bda->KeyboardBufferHead == Bda->KeyboardBufferTail)
        {
            BiosSetZeroFlag(Registers, MO_TRUE);
        }
        else
        {
            MO_UINT16 Head = Bda->KeyboardBufferHead;
            if (Head <= 0x00FEU)
            {
                Registers->Al = BdaBytes[Head];
                Registers->Ah = BdaBytes[Head + 1U];
            }
            BiosSetZeroFlag(Registers, MO_FALSE);
        }
        break;

    case 0x02U: // Get shift flags
        Registers->Al = Bda->KeyboardFlags1;
        break;

    case 0x12U: // Get extended shift flags
        Registers->Al = Bda->KeyboardFlags1;
        Registers->Ah = Bda->KeyboardFlags1;
        break;

    default:
        break;
    }

    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt17(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    if (Registers->Ah == 0x01U)
    {
        Registers->Ah = 0x01U;
    }
    BiosSetCarryFlag(Registers, MO_TRUE);
    return BIOS_ACTION_IRET;
}

MO_UINT8 BiosHandleInt19(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    return BiosPostBoot(Context, Registers);
}

MO_UINT8 BiosHandleInt1A(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    BIOS_RTC_TIME RtcTime = { 0 };

    if (Context->Callbacks.QueryRtcTime != MO_NULL)
    {
        Context->Callbacks.QueryRtcTime(
            Context->Callbacks.UserContext,
            &RtcTime);
    }

    switch (Registers->Ah)
    {
    case 0x00U: // Get system ticks since midnight
    {
        MO_UINT32 TicksMs = (182U * (MO_UINT32)RtcTime.Milliseconds) / 10000U;
        MO_UINT32 TicksSec = (182U * (MO_UINT32)RtcTime.Seconds) / 10U;
        MO_UINT32 TicksMin = 1092U * (MO_UINT32)RtcTime.Minutes;
        MO_UINT32 TicksHour = 65520U * (MO_UINT32)RtcTime.Hours;
        MO_UINT32 TotalTicks = TicksHour + TicksMin + TicksSec + TicksMs;

        Registers->Cx = (MO_UINT16)(TotalTicks >> 16);
        Registers->Dx = (MO_UINT16)(TotalTicks & 0xFFFFU);
        Registers->Al = 0U;
        break;
    }

    case 0x02U: // Get RTC time (BCD)
        Registers->Ch = BiosBinaryToBcd8(RtcTime.Hours);
        Registers->Cl = BiosBinaryToBcd8(RtcTime.Minutes);
        Registers->Dh = BiosBinaryToBcd8(RtcTime.Seconds);
        Registers->Dl = 0U;
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;

    case 0x04U: // Get RTC date (BCD)
        Registers->Cx = BiosBinaryToBcd16(RtcTime.Year);
        Registers->Dh = BiosBinaryToBcd8(RtcTime.Month);
        Registers->Dl = BiosBinaryToBcd8(RtcTime.Day);
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;

    case 0x0FU: // Initialize RTC
        BiosSetCarryFlag(Registers, MO_FALSE);
        break;

    default:
        break;
    }

    return BIOS_ACTION_IRET;
}

MO_EXTERN_C MO_UINT8 MOAPI BiosDispatchTrap(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers,
    _Mo_In_ MO_UINT8 TrapSlot)
{
    switch (TrapSlot)
    {
    case BIOS_TRAP_SLOT_POST:
        return BiosPostBoot(Context, Registers);
    case 0x07U:
        return BiosHandleInt07(Context, Registers);
    case 0x08U:
        return BiosHandleInt08(Context, Registers);
    case 0x09U:
        return BiosHandleInt09(Context, Registers);
    case 0x0AU:
        return BiosHandleInt0A(Context, Registers);
    case 0x0BU:
        return BiosFlushPendingGuestHooks(Context, Registers);
    case 0x10U:
        return BiosHandleInt10(Context, Registers);
    case 0x11U:
        return BiosHandleInt11(Context, Registers);
    case 0x12U:
        return BiosHandleInt12(Context, Registers);
    case 0x13U:
        return BiosHandleInt13(Context, Registers);
    case 0x14U:
        return BiosHandleInt14(Context, Registers);
    case 0x15U:
        return BiosHandleInt15(Context, Registers);
    case 0x16U:
        return BiosHandleInt16(Context, Registers);
    case 0x17U:
        return BiosHandleInt17(Context, Registers);
    case 0x19U:
        return BiosHandleInt19(Context, Registers);
    case 0x1AU:
        return BiosHandleInt1A(Context, Registers);
    case 0x1CU:
        return BiosHandleInt1C(Context, Registers);
    default:
        return BIOS_ACTION_IRET;
    }
}
