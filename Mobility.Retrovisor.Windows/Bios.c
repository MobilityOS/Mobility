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
    0x2D, 0x15, 0x2C, 0x1A, 0x2B, 0x1B, 0x29, 0x53
};

static const MO_UINT8 g_BiosCursorKeyScancodeTable[4] =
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

static MO_VOID BiosPutConsoleDebugChar(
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

static MO_BOOL BiosIsCgaGraphicsMode(
    _Mo_In_ MO_UINT8 VideoMode)
{
    return (VideoMode == 4U || VideoMode == 5U || VideoMode == 6U)
        ? MO_TRUE
        : MO_FALSE;
}

static MO_VOID BiosSampleGlyphTo8x8(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Character,
    _Mo_Out_ PMO_UINT8 OutRows8)
{
    MO_UINT8 SrcHeight = 0U;
    const MO_UINT8* SrcRows = MO_NULL;
    MO_UINT8 DestRow = 0U;

    if (Context->Callbacks.QueryFontGlyph != MO_NULL)
    {
        SrcRows = Context->Callbacks.QueryFontGlyph(Character, &SrcHeight);
    }

    for (DestRow = 0U; DestRow < 8U; ++DestRow)
    {
        MO_UINT8 Combined = 0U;
        if (SrcRows != MO_NULL && SrcHeight > 0U)
        {
            MO_UINT32 StartY = ((MO_UINT32)DestRow * SrcHeight) / 8U;
            MO_UINT32 EndY = (((MO_UINT32)DestRow + 1U) * SrcHeight) / 8U;
            MO_UINT32 SrcY = 0U;

            if (EndY <= StartY)
            {
                EndY = StartY + 1U;
            }
            for (SrcY = StartY; SrcY < EndY && SrcY < SrcHeight; ++SrcY)
            {
                Combined = (MO_UINT8)(Combined | SrcRows[SrcY]);
            }
        }
        OutRows8[DestRow] = Combined;
    }
}

MO_EXTERN_C MO_UINT32 MOAPI BiosComputeCgaCellSignature(
    _Mo_In_ const MO_UINT8* CgaVramBase,
    _Mo_In_ MO_UINT8 VideoMode,
    _Mo_In_ MO_UINT8 Row,
    _Mo_In_ MO_UINT8 Column)
{
    MO_UINT32 Hash = 2166136261U;
    MO_UINT8 BytesPerCol = (VideoMode == 6U) ? 1U : 2U;
    MO_UINT8 MaxCols = (VideoMode == 6U)
        ? BIOS_TEXT_COLUMNS
        : BIOS_CGA_MEDRES_COLUMNS;
    MO_UINT8 Scan = 0U;

    if (Row >= BIOS_TEXT_ROWS || Column >= MaxCols)
    {
        return 0U;
    }

    for (Scan = 0U; Scan < 8U; ++Scan)
    {
        MO_UINT32 Y = (MO_UINT32)Row * 8U + Scan;
        MO_UINT32 Offset = ((Y & 1U) ? 0x2000U : 0x0000U) +
            (Y >> 1) * 80U + (MO_UINT32)Column * BytesPerCol;
        Hash = (Hash ^ CgaVramBase[Offset]) * 16777619U;
        if (BytesPerCol == 2U)
        {
            Hash = (Hash ^ CgaVramBase[Offset + 1U]) * 16777619U;
        }
    }

    return Hash;
}

static MO_VOID BiosDrawCgaGraphicsChar(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 VideoMode,
    _Mo_In_ MO_UINT8 Row,
    _Mo_In_ MO_UINT8 Column,
    _Mo_In_ MO_UINT8 Character,
    _Mo_In_ MO_UINT8 Attribute,
    _Mo_In_ MO_BOOL OpaqueBackground)
{
    PMO_UINT8 CgaVram = Context->MemoryBase + BIOS_TEXT_VRAM_PHYSICAL_BASE;
    PBIOS_REAL_MODE_VECTOR Ivt = BiosGetIvt(Context);
    const MO_UINT8* Glyph8 = MO_NULL;
    MO_UINT8 MaxCols = (VideoMode == 6U)
        ? BIOS_TEXT_COLUMNS
        : BIOS_CGA_MEDRES_COLUMNS;
    MO_BOOL XorMode = ((Attribute & 0x80U) != 0U) ? MO_TRUE : MO_FALSE;
    MO_UINT8 Scan = 0U;

    if (Row >= BIOS_TEXT_ROWS || Column >= MaxCols)
    {
        return;
    }

    if (Character < 0x80U)
    {
        Glyph8 = Context->MemoryBase + BIOS_SYSTEM_ROM_PHYSICAL_BASE +
            BIOS_CGA_FONT_OFFSET + ((MO_UINT32)Character * 8U);
    }
    else
    {
        MO_UINT32 Font1F = BiosMakePhysicalAddress(
            Ivt[0x1FU].Segment,
            Ivt[0x1FU].Offset);
        Glyph8 = Context->MemoryBase +
            ((Font1F + ((MO_UINT32)(Character - 0x80U) * 8U)) & 0xFFFFFU);
    }

    for (Scan = 0U; Scan < 8U; ++Scan)
    {
        MO_UINT32 Y = (MO_UINT32)Row * 8U + Scan;
        MO_UINT32 BankBase = ((Y & 1U) ? 0x2000U : 0x0000U) + (Y >> 1) * 80U;
        MO_UINT8 Bits = Glyph8[Scan];

        if (VideoMode == 6U)
        {
            MO_UINT8 OutByte = ((Attribute & 0x01U) != 0U) ? Bits : 0x00U;
            if (XorMode)
            {
                CgaVram[BankBase + Column] ^= OutByte;
            }
            else
            {
                CgaVram[BankBase + Column] = OutByte;
            }
        }
        else
        {
            MO_UINT8 Color2 = (MO_UINT8)(Attribute & 0x03U);
            MO_UINT16 Expanded = 0U;
            MO_UINT8 BitIndex = 0U;

            for (BitIndex = 0U; BitIndex < 8U; ++BitIndex)
            {
                Expanded = (MO_UINT16)(Expanded << 2);
                if ((Bits & (MO_UINT8)(0x80U >> BitIndex)) != 0U)
                {
                    Expanded = (MO_UINT16)(Expanded | Color2);
                }
            }

            if (XorMode)
            {
                CgaVram[BankBase + (MO_UINT32)Column * 2U] ^=
                    (MO_UINT8)(Expanded >> 8);
                CgaVram[BankBase + (MO_UINT32)Column * 2U + 1U] ^=
                    (MO_UINT8)(Expanded & 0xFFU);
            }
            else
            {
                CgaVram[BankBase + (MO_UINT32)Column * 2U] =
                    (MO_UINT8)(Expanded >> 8);
                CgaVram[BankBase + (MO_UINT32)Column * 2U + 1U] =
                    (MO_UINT8)(Expanded & 0xFFU);
            }
        }
    }

    {
        PBIOS_GRAPHICS_TEXT_CELL Cell =
            &Context->GraphicsTextCells[(MO_UINT32)Row * BIOS_TEXT_COLUMNS +
                Column];
        Cell->Valid = (MO_UINT8)(XorMode ? 0U : 1U);
        Cell->Character = Character;
        Cell->Attribute = Attribute;
        Cell->OpaqueBackground = (MO_UINT8)(OpaqueBackground ? 1U : 0U);
        Cell->VramChecksum = BiosComputeCgaCellSignature(
            CgaVram,
            VideoMode,
            Row,
            Column);
    }
}

static MO_VOID BiosScrollCgaGraphicsWindow(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 VideoMode,
    _Mo_In_ MO_BOOL ScrollDown,
    _Mo_In_ MO_UINT8 LineCount,
    _Mo_In_ MO_UINT8 FillAttribute,
    _Mo_In_ MO_UINT8 TopRow,
    _Mo_In_ MO_UINT8 LeftColumn,
    _Mo_In_ MO_UINT8 BottomRow,
    _Mo_In_ MO_UINT8 RightColumn)
{
    PMO_UINT8 CgaVram = Context->MemoryBase + BIOS_TEXT_VRAM_PHYSICAL_BASE;
    MO_UINT8 MaxCols = (VideoMode == 6U)
        ? BIOS_TEXT_COLUMNS
        : BIOS_CGA_MEDRES_COLUMNS;
    MO_UINT8 BytesPerCol = (VideoMode == 6U) ? 1U : 2U;
    MO_UINT8 ClampedBottom = (BottomRow >= BIOS_TEXT_ROWS)
        ? (BIOS_TEXT_ROWS - 1U)
        : BottomRow;
    MO_UINT8 ClampedRight = (RightColumn >= MaxCols)
        ? (MO_UINT8)(MaxCols - 1U)
        : RightColumn;
    MO_UINT8 FillByte = 0U;
    MO_UINT8 Step = 0U;
    MO_UINT8 Row = 0U;
    MO_UINT8 Col = 0U;
    MO_UINT8 Scan = 0U;

    if (TopRow > ClampedBottom || LeftColumn > ClampedRight)
    {
        return;
    }

    if (VideoMode == 6U)
    {
        FillByte = ((FillAttribute & 0x01U) != 0U) ? 0xFFU : 0x00U;
    }
    else
    {
        MO_UINT8 C2 = (MO_UINT8)(FillAttribute & 0x03U);
        FillByte = (MO_UINT8)((C2 << 6) | (C2 << 4) | (C2 << 2) | C2);
    }

    if (LineCount == 0U || LineCount > (MO_UINT8)(ClampedBottom - TopRow))
    {
        for (Row = TopRow; Row <= ClampedBottom; ++Row)
        {
            for (Scan = 0U; Scan < 8U; ++Scan)
            {
                MO_UINT32 Y = (MO_UINT32)Row * 8U + Scan;
                MO_UINT32 Base = ((Y & 1U) ? 0x2000U : 0x0000U) +
                    (Y >> 1) * 80U + (MO_UINT32)LeftColumn * BytesPerCol;
                MO_UINT32 WidthBytes = (MO_UINT32)(
                    ClampedRight - LeftColumn + 1U) * BytesPerCol;
                MO_UINT32 B = 0U;
                for (B = 0U; B < WidthBytes; ++B)
                {
                    CgaVram[Base + B] = FillByte;
                }
            }
            for (Col = LeftColumn; Col <= ClampedRight; ++Col)
            {
                Context->GraphicsTextCells[
                    (MO_UINT32)Row * BIOS_TEXT_COLUMNS + Col].Valid = 0U;
            }
        }
        return;
    }

    for (Step = 0U; Step < LineCount; ++Step)
    {
        if (!ScrollDown)
        {
            for (Row = TopRow; Row < ClampedBottom; ++Row)
            {
                for (Scan = 0U; Scan < 8U; ++Scan)
                {
                    MO_UINT32 DestY = (MO_UINT32)Row * 8U + Scan;
                    MO_UINT32 SrcY = DestY + 8U;
                    MO_UINT32 DestBase = ((DestY & 1U) ? 0x2000U : 0x0000U) +
                        (DestY >> 1) * 80U +
                        (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 SrcBase = ((SrcY & 1U) ? 0x2000U : 0x0000U) +
                        (SrcY >> 1) * 80U +
                        (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 WidthBytes = (MO_UINT32)(
                        ClampedRight - LeftColumn + 1U) * BytesPerCol;
                    MO_UINT32 B = 0U;
                    for (B = 0U; B < WidthBytes; ++B)
                    {
                        CgaVram[DestBase + B] = CgaVram[SrcBase + B];
                    }
                }
                for (Col = LeftColumn; Col <= ClampedRight; ++Col)
                {
                    Context->GraphicsTextCells[
                        (MO_UINT32)Row * BIOS_TEXT_COLUMNS + Col] =
                        Context->GraphicsTextCells[
                            (MO_UINT32)(Row + 1U) * BIOS_TEXT_COLUMNS + Col];
                }
            }
            {
                MO_UINT8 FillRow = ClampedBottom;
                for (Scan = 0U; Scan < 8U; ++Scan)
                {
                    MO_UINT32 Y = (MO_UINT32)FillRow * 8U + Scan;
                    MO_UINT32 Base = ((Y & 1U) ? 0x2000U : 0x0000U) +
                        (Y >> 1) * 80U + (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 WidthBytes = (MO_UINT32)(
                        ClampedRight - LeftColumn + 1U) * BytesPerCol;
                    MO_UINT32 B = 0U;
                    for (B = 0U; B < WidthBytes; ++B)
                    {
                        CgaVram[Base + B] = FillByte;
                    }
                }
                for (Col = LeftColumn; Col <= ClampedRight; ++Col)
                {
                    Context->GraphicsTextCells[
                        (MO_UINT32)FillRow * BIOS_TEXT_COLUMNS + Col].Valid =
                            0U;
                }
            }
        }
        else
        {
            for (Row = ClampedBottom; Row > TopRow; --Row)
            {
                for (Scan = 0U; Scan < 8U; ++Scan)
                {
                    MO_UINT32 DestY = (MO_UINT32)Row * 8U + Scan;
                    MO_UINT32 SrcY = DestY - 8U;
                    MO_UINT32 DestBase = ((DestY & 1U) ? 0x2000U : 0x0000U) +
                        (DestY >> 1) * 80U +
                        (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 SrcBase = ((SrcY & 1U) ? 0x2000U : 0x0000U) +
                        (SrcY >> 1) * 80U +
                        (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 WidthBytes = (MO_UINT32)(
                        ClampedRight - LeftColumn + 1U) * BytesPerCol;
                    MO_UINT32 B = 0U;
                    for (B = 0U; B < WidthBytes; ++B)
                    {
                        CgaVram[DestBase + B] = CgaVram[SrcBase + B];
                    }
                }
                for (Col = LeftColumn; Col <= ClampedRight; ++Col)
                {
                    Context->GraphicsTextCells[
                        (MO_UINT32)Row * BIOS_TEXT_COLUMNS + Col] =
                        Context->GraphicsTextCells[
                            (MO_UINT32)(Row - 1U) * BIOS_TEXT_COLUMNS + Col];
                }
            }
            {
                MO_UINT8 FillRow = TopRow;
                for (Scan = 0U; Scan < 8U; ++Scan)
                {
                    MO_UINT32 Y = (MO_UINT32)FillRow * 8U + Scan;
                    MO_UINT32 Base = ((Y & 1U) ? 0x2000U : 0x0000U) +
                        (Y >> 1) * 80U + (MO_UINT32)LeftColumn * BytesPerCol;
                    MO_UINT32 WidthBytes = (MO_UINT32)(
                        ClampedRight - LeftColumn + 1U) * BytesPerCol;
                    MO_UINT32 B = 0U;
                    for (B = 0U; B < WidthBytes; ++B)
                    {
                        CgaVram[Base + B] = FillByte;
                    }
                }
                for (Col = LeftColumn; Col <= ClampedRight; ++Col)
                {
                    Context->GraphicsTextCells[
                        (MO_UINT32)FillRow * BIOS_TEXT_COLUMNS + Col].Valid =
                            0U;
                }
            }
        }
    }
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

static MO_VOID BiosClearScreen(
    _Mo_In_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Attribute)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT16 BlankWord = (MO_UINT16)((((MO_UINT16)Attribute) << 8) | 0x20U);

    Bda->CursorColumn = 0;
    Bda->CrtCursorColumn = 0;
    Bda->CursorRow = 0;
    Bda->CrtCursorRow = 0;

    BiosFillWords(
        TextVram + (Bda->VideoMemoryWordOffset & 0x3FFFU),
        BlankWord,
        BIOS_TEXT_CELL_COUNT);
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
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT32 PageWordBase = Bda->VideoMemoryWordOffset & 0x3FFFU;
    MO_UINT16 BlankWord = (MO_UINT16)((((MO_UINT16)Attribute) << 8) | 0x20U);
    MO_UINT8 ClampedBottom = (BottomRow >= BIOS_TEXT_ROWS)
        ? (BIOS_TEXT_ROWS - 1U)
        : BottomRow;
    MO_UINT8 ClampedRight = (RightColumn >= BIOS_TEXT_COLUMNS)
        ? (BIOS_TEXT_COLUMNS - 1U)
        : RightColumn;
    MO_UINT16 CopyColumns = 0;
    MO_UINT8 Step = 0;
    MO_UINT8 Row = 0;
    MO_UINT16 Col = 0;

    if (TopRow > ClampedBottom || LeftColumn > ClampedRight)
    {
        return;
    }

    CopyColumns = (MO_UINT16)((MO_UINT16)ClampedRight - LeftColumn + 1U);

    if (LineCount == 0U ||
        LineCount > (MO_UINT8)(ClampedBottom - TopRow))
    {
        for (Row = TopRow; Row <= ClampedBottom; ++Row)
        {
            MO_UINT32 RowBase =
                PageWordBase + (MO_UINT32)Row * BIOS_TEXT_COLUMNS + LeftColumn;
            for (Col = 0; Col < CopyColumns; ++Col)
            {
                if ((RowBase + Col) < 0x8000U)
                {
                    TextVram[RowBase + Col] = BlankWord;
                }
            }
        }
        return;
    }

    for (Step = 0; Step < LineCount; ++Step)
    {
        if (!ScrollDown)
        {
            for (Row = TopRow; Row < ClampedBottom; ++Row)
            {
                MO_UINT32 DestBase = PageWordBase +
                    (MO_UINT32)Row * BIOS_TEXT_COLUMNS + LeftColumn;
                MO_UINT32 SrcBase = DestBase + BIOS_TEXT_COLUMNS;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((DestBase + Col) < 0x8000U && (SrcBase + Col) < 0x8000U)
                    {
                        TextVram[DestBase + Col] = TextVram[SrcBase + Col];
                    }
                }
            }
            {
                MO_UINT32 FillBase = PageWordBase +
                    (MO_UINT32)ClampedBottom * BIOS_TEXT_COLUMNS + LeftColumn;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((FillBase + Col) < 0x8000U)
                    {
                        TextVram[FillBase + Col] = BlankWord;
                    }
                }
            }
        }
        else
        {
            for (Row = ClampedBottom; Row > TopRow; --Row)
            {
                MO_UINT32 DestBase = PageWordBase +
                    (MO_UINT32)Row * BIOS_TEXT_COLUMNS + LeftColumn;
                MO_UINT32 SrcBase = DestBase - BIOS_TEXT_COLUMNS;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((DestBase + Col) < 0x8000U && (SrcBase + Col) < 0x8000U)
                    {
                        TextVram[DestBase + Col] = TextVram[SrcBase + Col];
                    }
                }
            }
            {
                MO_UINT32 FillBase = PageWordBase +
                    (MO_UINT32)TopRow * BIOS_TEXT_COLUMNS + LeftColumn;
                for (Col = 0; Col < CopyColumns; ++Col)
                {
                    if ((FillBase + Col) < 0x8000U)
                    {
                        TextVram[FillBase + Col] = BlankWord;
                    }
                }
            }
        }
    }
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

    // 256-byte 0xCF (IRET) trap stub table at F000:F800..F000:F8FF
    for (Index = 0U; Index < BIOS_IRET_TRAP_COUNT; ++Index)
    {
        SystemRom[BIOS_IRET_TRAP_OFFSET + Index] = 0xCFU;
    }

    // Populate F000:FA6E (0x00..0x7F) and F000:F400 (0x80..0xFF) by sampling
    // LaffStd at runtime without embedding any third-party bitmap font blob.
    for (Index = 0U; Index < 128U; ++Index)
    {
        BiosSampleGlyphTo8x8(
            Context,
            (MO_UINT8)Index,
            SystemRom + BIOS_CGA_FONT_OFFSET + (Index * 8U));
        BiosSampleGlyphTo8x8(
            Context,
            (MO_UINT8)(0x80U + Index),
            SystemRom + BIOS_INT1F_FONT_OFFSET + (Index * 8U));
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
    Ivt[0x1FU].Segment = BIOS_SYSTEM_ROM_SEGMENT;
    Ivt[0x1FU].Offset = BIOS_INT1F_FONT_OFFSET;
    Ivt[0x41U].Segment = BIOS_SYSTEM_ROM_SEGMENT;
    Ivt[0x41U].Offset = BIOS_INT41_OFFSET;
    BiosMemoryZero(
        Context->GraphicsTextCells,
        sizeof(Context->GraphicsTextCells));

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
    Bda->VideoRows = BIOS_TEXT_ROWS - 1U;
    Bda->BootDrive = Context->BootDrive;
    Bda->CursorVisible = 1U;
    Bda->PitChannel0Divisor = 0xFFFFU;

    BiosFillWords(TextVram, 0x0720U, BIOS_TEXT_CELL_COUNT);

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

static MO_UINT8 BiosHandleInt07(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    MO_UINT8 KeyAl = Bda->PendingKeystrokeAscii;
    MO_UINT8 KeyAh = Bda->PendingKeystrokeModifiers;
    MO_BOOL KeyReleased = ((KeyAh & 0x40U) != 0U) ? MO_TRUE : MO_FALSE;
    MO_UINT16 MaskedKey = 0U;
    MO_UINT8 Scancode = 0U;

    Bda->PendingKeystrokeModifiers = 0U;
    if ((KeyAh & 0x04U) == 0U)
    {
        return BIOS_ACTION_IRET;
    }

    Bda->KeyboardFlags1 = 0U;
    Bda->KeyboardFlags2 = 0U;

    MaskedKey = (MO_UINT16)((((MO_UINT16)(KeyAh & 0x07U)) << 8) | KeyAl);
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
    else if (MaskedKey == 0x0115U)
    {
        Scancode = 0x52U; // Insert
        KeyAl = 0U;
    }
    else if (MaskedKey >= 0x0111U)
    {
        Scancode = g_BiosCursorKeyScancodeTable[MaskedKey - 0x0111U];
        KeyAl = 0U;
    }
    else if (MaskedKey == 0x010FU)
    {
        Scancode = 0x1CU; // Numpad Enter
        KeyAl = 0x0DU;
    }
    else if (MaskedKey < 0x0100U)
    {
        Scancode = g_BiosAsciiToScancodeTable[KeyAl & 0x7FU];
        if (KeyAl == 0x7FU || (KeyAh & 0x08U) != 0U)
        {
            KeyAl = 0U;
        }
    }
    else
    {
        return BIOS_ACTION_IRET;
    }

    if (KeyReleased)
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

static MO_UINT8 BiosHandleInt09(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UINT8 Scancode = BiosReadPort8(Context, BIOS_PORT_KBD_DATA);

    MO_UNREFERENCED_PARAMETER(Registers);
    BiosProcessStandardInt09Scancode(Context, Scancode);
    return BIOS_ACTION_IRET;
}

static MO_UINT8 BiosHandleInt08(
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

static MO_UINT8 BiosHandleInt1C(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    MO_UNREFERENCED_PARAMETER(Registers);
    return BIOS_ACTION_IRET;
}

static MO_UINT8 BiosHandleInt0A(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    BIOS_RTC_TIME RtcTime = { 0 };
    MO_INT32 ElapsedMs = 0;
    MO_UINT32 Divisor = 0U;
    MO_UINT32 Ticks = 0U;
    MO_UINT8 HgcStatus = 0U;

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
    }

    HgcStatus = BiosReadPort8(Context, BIOS_PORT_HGC_STATUS);
    BiosWritePort8(
        Context,
        BIOS_PORT_HGC_STATUS,
        (MO_UINT8)(HgcStatus ^ 0x80U));

    return BiosFlushPendingGuestHooks(Context, Registers);
}

static MO_VOID BiosWriteTeletypeChar(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_In_ MO_UINT8 Character,
    _Mo_In_ MO_UINT8 ForegroundColor)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT32 PageWordBase = Bda->VideoMemoryWordOffset & 0x3FFFU;
    MO_BOOL IsGraphics = BiosIsCgaGraphicsMode(Bda->VideoMode);
    MO_UINT8 MaxCols = (IsGraphics && Bda->VideoMode != 6U)
        ? BIOS_CGA_MEDRES_COLUMNS
        : BIOS_TEXT_COLUMNS;

    if (!IsGraphics)
    {
        BiosPutConsoleDebugChar(Context, Character);
    }

    if (Character == 0x07U)
    {
        return;
    }

    if (Character == 0x08U)
    {
        if (Bda->CursorColumn > 0U)
        {
            --Bda->CursorColumn;
            --Bda->CrtCursorColumn;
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
        if (IsGraphics)
        {
            MO_UINT8 Color = (ForegroundColor != 0U)
                ? ForegroundColor
                : ((Bda->VideoMode == 6U) ? 0x01U : 0x03U);
            BiosDrawCgaGraphicsChar(
                Context,
                Bda->VideoMode,
                Bda->CursorRow,
                Bda->CursorColumn,
                Character,
                Color,
                MO_TRUE);
        }
        else if (Bda->CursorRow < BIOS_TEXT_ROWS &&
            Bda->CursorColumn < BIOS_TEXT_COLUMNS)
        {
            MO_UINT32 CellOffset = PageWordBase +
                (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS +
                Bda->CursorColumn;
            if (CellOffset < 0x8000U)
            {
                MO_UINT16 ExistingAttr =
                    (MO_UINT16)(TextVram[CellOffset] & 0xFF00U);
                if (ExistingAttr == 0U)
                {
                    ExistingAttr = 0x0700U;
                }
                TextVram[CellOffset] = (MO_UINT16)(ExistingAttr | Character);
            }
        }

        ++Bda->CursorColumn;
        ++Bda->CrtCursorColumn;
        if (Bda->CursorColumn < MaxCols)
        {
            return;
        }

        Bda->CursorColumn = 0U;
        Bda->CrtCursorColumn = 0U;
    }

    ++Bda->CursorRow;
    ++Bda->CrtCursorRow;
    if (Bda->CursorRow >= BIOS_TEXT_ROWS)
    {
        Bda->CursorRow = BIOS_TEXT_ROWS - 1U;
        Bda->CrtCursorRow = BIOS_TEXT_ROWS - 1U;
        if (IsGraphics)
        {
            BiosScrollCgaGraphicsWindow(
                Context,
                Bda->VideoMode,
                MO_FALSE,
                1U,
                0x00U,
                0U,
                0U,
                BIOS_TEXT_ROWS - 1U,
                (MO_UINT8)(MaxCols - 1U));
        }
        else
        {
            BiosScrollWindowVram(
                Context,
                MO_FALSE,
                1U,
                0x07U,
                0U,
                0U,
                BIOS_TEXT_ROWS - 1U,
                BIOS_TEXT_COLUMNS - 1U);
        }
    }
}

static MO_UINT8 BiosHandleInt10(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    PBIOS_DATA_AREA Bda = BiosGetBda(Context);
    PMO_UINT16 TextVram = BiosGetTextVram(Context);
    MO_UINT32 PageWordBase = Bda->VideoMemoryWordOffset & 0x3FFFU;
    MO_BOOL IsGraphics = BiosIsCgaGraphicsMode(Bda->VideoMode);

    switch (Registers->Ah)
    {
    case 0x00U: // Set video mode
    {
        MO_UINT8 Mode = Registers->Al;
        Bda->VideoMemoryWordOffset = 0U;
        Bda->VideoRows = BIOS_TEXT_ROWS - 1U;
        BiosMemoryZero(
            Context->GraphicsTextCells,
            sizeof(Context->GraphicsTextCells));
        if (Mode == 4U || Mode == 5U || Mode == 6U)
        {
            Bda->VideoMode = Mode;
            Bda->VideoColumns = (Mode == 6U)
                ? BIOS_TEXT_COLUMNS
                : BIOS_CGA_MEDRES_COLUMNS;
            Bda->CgaGraphicsModeFlag = 1U;
            Bda->CursorColumn = 0U;
            Bda->CrtCursorColumn = 0U;
            Bda->CursorRow = 0U;
            Bda->CrtCursorRow = 0U;
            BiosFillWords(TextVram, 0x0000U, 0x4000U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x01U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x28U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x06U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x64U);
            BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x8AU);
            Registers->Ax = (Mode == 6U) ? 0x003FU : 0x0030U;
        }
        else
        {
            BiosWritePort8(Context, BIOS_PORT_HGC_MODE, 0x00U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x01U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x2DU);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_INDEX, 0x06U);
            BiosWritePort8(Context, BIOS_PORT_HGC_CRTC_DATA, 0x57U);
            Bda->CgaGraphicsModeFlag = 0U;
            Bda->VideoColumns = BIOS_TEXT_COLUMNS;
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
        Bda->CursorStartScanLine = (MO_UINT8)(Registers->Ch & 0x1FU);
        Bda->CursorEndScanLine = (MO_UINT8)(Registers->Cl & 0x1FU);
        Bda->CursorVisible = (MO_UINT8)(
            ((Registers->Ch & 0x60U) == 0x20U) ? 0U : 1U);
        break;

    case 0x02U: // Set cursor position
        Bda->CursorRow = Registers->Dh;
        Bda->CrtCursorRow = Registers->Dh;
        Bda->CursorColumn = Registers->Dl;
        Bda->CrtCursorColumn = Registers->Dl;
        break;

    case 0x03U: // Get cursor position and shape
        Registers->Ch = Bda->CursorStartScanLine;
        Registers->Cl = Bda->CursorEndScanLine;
        Registers->Dl = Bda->CursorColumn;
        Registers->Dh = Bda->CursorRow;
        break;

    case 0x06U: // Scroll window up
    case 0x07U: // Scroll window down
        if (IsGraphics)
        {
            BiosScrollCgaGraphicsWindow(
                Context,
                Bda->VideoMode,
                (Registers->Ah == 0x07U) ? MO_TRUE : MO_FALSE,
                Registers->Al,
                Registers->Bh,
                Registers->Ch,
                Registers->Cl,
                Registers->Dh,
                Registers->Dl);
        }
        else
        {
            BiosScrollWindowVram(
                Context,
                (Registers->Ah == 0x07U) ? MO_TRUE : MO_FALSE,
                Registers->Al,
                Registers->Bh,
                Registers->Ch,
                Registers->Cl,
                Registers->Dh,
                Registers->Dl);
        }
        break;

    case 0x08U: // Read character and attribute at cursor
        if (IsGraphics)
        {
            Registers->Ax = 0x0000U;
            if (Bda->CursorRow < BIOS_TEXT_ROWS &&
                Bda->CursorColumn < Bda->VideoColumns)
            {
                PBIOS_GRAPHICS_TEXT_CELL Cell = &Context->GraphicsTextCells[
                    (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS +
                    Bda->CursorColumn];
                if (Cell->Valid != 0U &&
                    Cell->VramChecksum == BiosComputeCgaCellSignature(
                        Context->MemoryBase + BIOS_TEXT_VRAM_PHYSICAL_BASE,
                        Bda->VideoMode,
                        Bda->CursorRow,
                        Bda->CursorColumn))
                {
                    Registers->Al = Cell->Character;
                    Registers->Ah = Cell->Attribute;
                }
            }
        }
        else if (Bda->CursorRow < BIOS_TEXT_ROWS &&
            Bda->CursorColumn < BIOS_TEXT_COLUMNS)
        {
            MO_UINT32 CellOffset = PageWordBase +
                (MO_UINT32)Bda->CursorRow * BIOS_TEXT_COLUMNS +
                Bda->CursorColumn;
            MO_UINT16 Cell = (CellOffset < 0x8000U)
                ? TextVram[CellOffset]
                : 0x0720U;
            Registers->Al = (MO_UINT8)(Cell & 0xFFU);
            Registers->Ah = (MO_UINT8)((Cell >> 8) & 0xFFU);
        }
        else
        {
            Registers->Ax = 0x0720U;
        }
        break;

    case 0x09U: // Write character and attribute at cursor
    case 0x0AU: // Write character only at cursor
    {
        MO_BOOL WriteAttr = (Registers->Ah == 0x09U) ? MO_TRUE : MO_FALSE;
        MO_UINT32 RepeatIndex = 0U;

        if (IsGraphics)
        {
            MO_UINT8 MaxCols = (Bda->VideoMode == 6U)
                ? BIOS_TEXT_COLUMNS
                : BIOS_CGA_MEDRES_COLUMNS;
            MO_UINT8 Row = Bda->CursorRow;
            MO_UINT8 Col = Bda->CursorColumn;

            for (RepeatIndex = 0U; RepeatIndex < Registers->Cx; ++RepeatIndex)
            {
                if (Row >= BIOS_TEXT_ROWS)
                {
                    break;
                }
                BiosDrawCgaGraphicsChar(
                    Context,
                    Bda->VideoMode,
                    Row,
                    Col,
                    Registers->Al,
                    Registers->Bl,
                    MO_TRUE);
                ++Col;
                if (Col >= MaxCols)
                {
                    Col = 0U;
                    ++Row;
                }
            }
            break;
        }

        {
            MO_UINT32 StartCell = (MO_UINT32)Bda->CursorRow *
                BIOS_TEXT_COLUMNS + Bda->CursorColumn;

            for (RepeatIndex = 0U; RepeatIndex < Registers->Cx; ++RepeatIndex)
            {
                MO_UINT32 CellOffset = PageWordBase + StartCell + RepeatIndex;
                if ((StartCell + RepeatIndex) >= BIOS_TEXT_CELL_COUNT ||
                    CellOffset >= 0x8000U)
                {
                    break;
                }
                if (WriteAttr)
                {
                    TextVram[CellOffset] = (MO_UINT16)(
                        (((MO_UINT16)Registers->Bl) << 8) | Registers->Al);
                }
                else
                {
                    TextVram[CellOffset] = (MO_UINT16)(
                        (TextVram[CellOffset] & 0xFF00U) | Registers->Al);
                }
                BiosPutConsoleDebugChar(Context, Registers->Al);
            }
        }
        break;
    }

    case 0x0EU: // Teletype output
        BiosWriteTeletypeChar(Context, Registers->Al, Registers->Bl);
        break;

    case 0x0FU: // Get current video mode
        Registers->Ah = (MO_UINT8)Bda->VideoColumns;
        Registers->Al = Bda->VideoMode;
        Registers->Bh = Bda->ActiveDisplayPage;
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

static MO_UINT8 BiosHandleInt11(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    Registers->Ax = BiosGetBda(Context)->EquipmentWord;
    return BIOS_ACTION_IRET;
}

static MO_UINT8 BiosHandleInt12(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    Registers->Ax = BiosGetBda(Context)->ConventionalMemoryKilobytes;
    return BIOS_ACTION_IRET;
}

static MO_UINT8 BiosHandleInt13(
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

static MO_UINT8 BiosHandleInt14(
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

static MO_UINT8 BiosHandleInt15(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    MO_UNREFERENCED_PARAMETER(Context);
    Registers->Ah = 0x86U;
    BiosSetCarryFlag(Registers, MO_TRUE);
    return BIOS_ACTION_IRET;
}

static MO_UINT8 BiosHandleInt16(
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

static MO_UINT8 BiosHandleInt17(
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

static MO_UINT8 BiosHandleInt19(
    _Mo_InOut_ PBIOS_CONTEXT Context,
    _Mo_InOut_ PBIOS_REGISTERS Registers)
{
    return BiosPostBoot(Context, Registers);
}

static MO_UINT8 BiosHandleInt1A(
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
