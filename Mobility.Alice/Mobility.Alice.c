/*
 * PROJECT:    Mobility
 * FILE:       Mobility.Alice.c
 * PURPOSE:    Implementation for Mobility Alice
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#include "Mobility.Alice.h"

#include <Mile.Mobility.Utilities.FixedInteger.h>

// Microsoft Open Specifications wire definitions:
// - [MS-RDPBCGR]:
//   https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/
// - [MS-RDPEGDI]:
//   https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/
// - [MS-RDPECLIP]:
//   https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpeclip/
// - [MS-RDPEA]:
//   https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpea/

// ITU-T T.123 / X.224 / X.690 / T.125 framing and DomainMCSPDU constants
// referenced by [MS-RDPBCGR] 2.2.1 and 2.2.2.3.

#define TPKT_VERSION 3
#define X224_TPDU_CONNECTION_REQUEST 0xE0
#define X224_TPDU_DATA 0xF0
#define X224_TPDU_END_OF_TRANSMISSION 0x80
#define BER_TAG_BOOLEAN 0x01
#define BER_TAG_OCTET_STRING 0x04
#define BER_TAG_SEQUENCE 0x30
#define MCS_CONNECT_INITIAL 0x7F65
#define DOMAIN_MCSPDU_ERECT_DOMAIN_REQUEST 1
#define DOMAIN_MCSPDU_DISCONNECT_PROVIDER_ULTIMATUM 8
#define DOMAIN_MCSPDU_ATTACH_USER_REQUEST 10
#define DOMAIN_MCSPDU_CHANNEL_JOIN_REQUEST 14
#define DOMAIN_MCSPDU_SEND_DATA_REQUEST 25
#define DOMAIN_MCSPDU_SEND_DATA_INDICATION 26

// [MS-RDPBCGR]
// - 2.2.1.1.1 RDP Negotiation Request (RDP_NEG_REQ)
// - 2.2.1.3.1 User Data Header (TS_UD_HEADER)
// - 2.2.1.3.2 Client Core Data (TS_UD_CS_CORE)
// - 2.2.1.14.1 Synchronize PDU Data (TS_SYNCHRONIZE_PDU)
// - 2.2.1.15.1 Control PDU Data (TS_CONTROL_PDU)
// - 2.2.1.18.1 Font List PDU Data (TS_FONT_LIST_PDU)
// - 2.2.1.22.1 Font Map PDU Data (TS_FONT_MAP_PDU)
// - 2.2.6.1.1 Channel PDU Header (CHANNEL_PDU_HEADER)
// - 2.2.7 Capability Sets
// - 2.2.8.1.1.1.1 Share Control Header (TS_SHARECONTROLHEADER)
// - 2.2.8.1.1.1.2 Share Data Header (TS_SHAREDATAHEADER)
// - 2.2.8.1.1.2.1 Basic (TS_SECURITY_HEADER)
// - 2.2.9.1.1.3.1 Slow-Path Graphics Update (TS_GRAPHICS_UPDATE)
// - 2.2.9.1.1.4 Server Pointer Update PDU (TS_POINTER_PDU)
// - 2.2.9.1.1.4.3 System Pointer Update (TS_SYSTEMPOINTERATTRIBUTE)

#define TYPE_RDP_NEG_REQ 0x01
#define CS_CORE 0xC001
#define CS_NET 0xC003
#define SC_SECURITY 0x0C02
#define SC_NET 0x0C03
#define RNS_UD_COLOR_8BPP 0xCA01
#define RNS_UD_COLOR_16BPP_565 0xCA03
#define RNS_UD_COLOR_24BPP 0xCA04
#define SYNCMSGTYPE_SYNC 0x0001
#define CTRLACTION_REQUEST_CONTROL 0x0001
#define CTRLACTION_GRANTED_CONTROL 0x0002
#define CTRLACTION_COOPERATE 0x0004
#define FONTLIST_LAST 0x0002
#define FONTMAP_FIRST 0x0001
#define FONTMAP_LAST 0x0002
#define CHANNEL_FLAG_FIRST 0x00000001U
#define CHANNEL_FLAG_LAST 0x00000002U
#define CHANNEL_PACKET_COMPRESSED 0x00200000U
#define CAPSTYPE_ORDER 3
#define CAPSTYPE_POINTER 8
#define CAPSTYPE_SHARE 9
#define CAPSTYPE_SOUND 12
#define CAPSTYPE_INPUT 13
#define CAPSTYPE_FONT 14
#define NEGOTIATEORDERSUPPORT 0x0002
#define COLORINDEXSUPPORT 0x0020
#define ORDERFLAGS_EXTRA_FLAGS 0x0080
#define TS_NEG_DSTBLT_INDEX 0x00
#define TS_NEG_PATBLT_INDEX 0x01
#define TS_NEG_SCRBLT_INDEX 0x02
#define TS_NEG_LINETO_INDEX 0x08
#define TS_NEG_POLYLINE_INDEX 0x16
#define INPUT_FLAG_SCANCODES 0x0001
#define INPUT_FLAG_UNICODE 0x0010
#define SOUND_FLAG_BEEPS 0x0001
#define FONTSUPPORT_FONTLIST 0x0001
#define PDUTYPE_CONFIRMACTIVEPDU 0x3
#define PDUTYPE_DATAPDU 0x7
#define TS_PROTOCOL_VERSION 0x0010
#define STREAM_LOW 0x01
#define PDUTYPE2_UPDATE 0x02
#define PDUTYPE2_CONTROL 0x14
#define PDUTYPE2_POINTER 0x1B
#define PDUTYPE2_INPUT 0x1C
#define PDUTYPE2_SYNCHRONIZE 0x1F
#define PDUTYPE2_REFRESH_RECT 0x21
#define PDUTYPE2_PLAY_SOUND 0x22
#define PDUTYPE2_SHUTDOWN_REQUEST 0x24
#define PDUTYPE2_SHUTDOWN_DENIED 0x25
#define PDUTYPE2_FONTLIST 0x27
#define PDUTYPE2_FONTMAP 0x28
#define PACKET_COMPRESSED 0x20
#define SEC_INFO_PKT 0x0040
#define UPDATETYPE_BITMAP 0x0001
#define UPDATETYPE_PALETTE 0x0002
#define UPDATETYPE_SYNCHRONIZE 0x0003
#define TS_PTRMSGTYPE_SYSTEM 0x0001
#define TS_PTRMSGTYPE_COLOR 0x0006
#define SYSPTR_NULL 0x00000000U
#define SYSPTR_DEFAULT 0x00007F00U

// [MS-RDPEGDI]
// - 2.2.2.2.1.1.1.6 Binary Raster Operation (ROP2_OPERATION)
// - 2.2.2.2.1.1.1.7 Ternary Raster Operation Index (ROP3_OPERATION_INDEX)
// - 2.2.2.2.1.1.2 Primary Drawing Order (PRIMARY_DRAWING_ORDER)
// - 2.2.2.2.1.1.2.3 PatBlt (PATBLT_ORDER)
// - 2.2.2.2.1.1.2.11 LineTo (LINETO_ORDER)

#define R2_COPYPEN 0x0D
#define ROP3_SRCCOPY 0xCC
#define ROP3_PATCOPY 0xF0
#define TS_STANDARD 0x01
#define TS_BOUNDS 0x04
#define TS_TYPE_CHANGE 0x08
#define TS_BOUND_LEFT 0x01
#define TS_BOUND_TOP 0x02
#define TS_BOUND_RIGHT 0x04
#define TS_BOUND_BOTTOM 0x08
#define TS_ENC_DSTBLT_ORDER 0x00
#define TS_ENC_PATBLT_ORDER 0x01
#define TS_ENC_SCRBLT_ORDER 0x02
#define TS_ENC_LINETO_ORDER 0x09
#define TS_ENC_OPAQUERECT_ORDER 0x0A
#define TS_ENC_POLYLINE_ORDER 0x16
#define BS_PATTERN 0x03
#define TRANSPARENT 0x0001

// [MS-RDPECLIP]
// - 1.3.1.2 Clipboard Format
// - 2.2.1 Clipboard PDU Header (CLIPRDR_HEADER)

#define CF_UNICODETEXT 13
#define CB_MONITOR_READY 0x0001
#define CB_FORMAT_LIST 0x0002
#define CB_FORMAT_LIST_RESPONSE 0x0003
#define CB_FORMAT_DATA_REQUEST 0x0004
#define CB_FORMAT_DATA_RESPONSE 0x0005
#define CB_RESPONSE_OK 0x0001
#define CB_RESPONSE_FAIL 0x0002

// [MS-RDPEA]
// - 2.2.1 RDPSND PDU Header (SNDPROLOG)
// - 2.2.2.1.1 Audio Format (AUDIO_FORMAT)
// - 2.2.2.2 Client Audio Formats and Version PDU
//   (CLIENT_AUDIO_VERSION_AND_FORMATS)

#define SNDC_CLOSE 0x01
#define SNDC_WAVE 0x02
#define SNDC_WAVECONFIRM 0x05
#define SNDC_TRAINING 0x06
#define SNDC_FORMATS 0x07
#define WAVE_FORMAT_PCM 0x0001
#define TSSNDCAPS_ALIVE 0x00000001U

// Local connection phases; not wire PDU identifiers.

#define MO_ALICE_INTERNAL_PHASE_CONNECTION 0
#define MO_ALICE_INTERNAL_PHASE_CONNECT 1
#define MO_ALICE_INTERNAL_PHASE_ATTACH 2
#define MO_ALICE_INTERNAL_PHASE_INFORMATION 3
#define MO_ALICE_INTERNAL_PHASE_CONFIRM 4
#define MO_ALICE_INTERNAL_PHASE_FINALIZE 5
#define MO_ALICE_INTERNAL_PHASE_READY 6

// MCS I/O channel 1003 and maximum two-octet PER userData length.

#define MO_ALICE_INTERNAL_MCS_GLOBAL 1003
#define MO_ALICE_INTERNAL_MCS_MAXIMUM 16383

// Local audio negotiation stages.

#define MO_ALICE_INTERNAL_AUDIO_UNAVAILABLE 0
#define MO_ALICE_INTERNAL_AUDIO_TRAINING 1
#define MO_ALICE_INTERNAL_AUDIO_AVAILABLE 2

// Private session state flags.

#define MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE 0x0001
#define MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED 0x0002
#define MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL 0x0004
#define MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING 0x0008
#define MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED 0x0010
#define MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE 0x0020
#define MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE 0x0040
#define MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED 0x0080
#define MO_ALICE_INTERNAL_SESSION_AUDIO_OPEN 0x0100
#define MO_ALICE_INTERNAL_SESSION_BEEP 0x0200
#define MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE 0x0400

typedef struct _MO_ALICE_INTERNAL_READER
{
    MO_CONST MO_UINT8* Data;
    MO_UINTN Length;
    MO_UINTN Position;
    MO_BOOL Valid;
} MO_ALICE_INTERNAL_READER, *PMO_ALICE_INTERNAL_READER;

typedef struct _MO_ALICE_SESSION
{
    MO_ALICE_CONFIGURATION Configuration;
    MO_UINTN ReceiveCount;
    MO_UINTN ReceivePosition;
    MO_UINTN SendCount;
    MO_UINTN SendPosition;
    MO_UINTN OrderStart;
    MO_UINT32 RequestedProtocols;
    MO_RESULT Failure;
    MO_CONSTANT_WIDE_STRING ClipboardText;
    MO_UINTN ClipboardCount;
    MO_UINT32 ClipboardLimit;
    MO_UINT32 ClipboardLength;
    MO_UINT32 ClipboardPosition;
    MO_UINT32 ClipboardIdentifier;
    MO_RESULT ClipboardResult;
    MO_UINT8 ClipboardHeader[8];
    MO_UINT8 ClipboardHeaderCount;
    MO_UINT8 Reserved1[3];
    MO_UINT32 AudioPosition;
    MO_UINT16 AudioLength;
    MO_UINT16 AudioFormat;
    MO_UINT16 AudioFormatCount;
    MO_UINT16 AudioFormatIndex;
    MO_UINT16 AudioSkip;
    MO_UINT8 AudioHeader[4];
    MO_UINT8 AudioWork[20];
    MO_UINT8 AudioHeaderCount;
    MO_UINT8 AudioWorkCount;
    MO_UINT8 AudioStage;
    MO_UINT8 AudioNext;
    MO_UINT8 AudioOutstanding;
    MO_UINT8 Reserved2[1];
    MO_UINT16 Flags;
    MO_GRAPHICS_SIZE Size;
    MO_UINT16 BitsPerPixel;
    MO_UINT16 OrderCount;
    MO_UINT16 ClipboardChannel;
    MO_UINT16 AudioChannel;
    MO_UINT8 Phase;
    MO_UINT8 Reserved3[1 + 4 * (MO_POINTER_SIZE == 8)];
} MO_ALICE_SESSION, *PMO_ALICE_SESSION;

MO_C_STATIC_ASSERT(
    sizeof(MO_ALICE_SESSION) <= sizeof(MO_ALICE_SESSION_STORAGE));

#if defined(MO_ALICE_CUSTOM_MEMORY_COPY)
MO_EXTERN_C MO_VOID MOAPI MO_ALICE_CUSTOM_MEMORY_COPY(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN Length);
#endif

#if defined(MO_ALICE_CUSTOM_MEMORY_MOVE)
MO_EXTERN_C MO_VOID MOAPI MO_ALICE_CUSTOM_MEMORY_MOVE(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN Length);
#endif

#if defined(MO_ALICE_CUSTOM_MEMORY_FILL)
MO_EXTERN_C MO_VOID MOAPI MO_ALICE_CUSTOM_MEMORY_FILL(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_UINT8 Value,
    _Mo_In_ MO_UINTN Length);
#endif

static MO_VOID MoAliceInternalMemoryCopy(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN Length)
{
#if defined(MO_ALICE_CUSTOM_MEMORY_COPY)
    MO_ALICE_CUSTOM_MEMORY_COPY(Destination, Source, Length);
#else
    PMO_UINT8 Output = (PMO_UINT8)Destination;
    MO_CONST MO_UINT8* Input = (MO_CONST MO_UINT8*)Source;
    for (MO_UINTN Index = 0; Index < Length; ++Index)
    {
        Output[Index] = Input[Index];
    }
#endif
}

static MO_VOID MoAliceInternalMemoryMove(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN Length)
{
#if defined(MO_ALICE_CUSTOM_MEMORY_MOVE)
    MO_ALICE_CUSTOM_MEMORY_MOVE(Destination, Source, Length);
#else
    PMO_UINT8 Output = (PMO_UINT8)Destination;
    MO_CONST MO_UINT8* Input = (MO_CONST MO_UINT8*)Source;
    if ((MO_UINTN)Output < (MO_UINTN)Input)
    {
        for (MO_UINTN Index = 0; Index < Length; ++Index)
        {
            Output[Index] = Input[Index];
        }
    }
    else
    {
        while (Length)
        {
            --Length;
            Output[Length] = Input[Length];
        }
    }
#endif
}

static MO_VOID MoAliceInternalMemoryFill(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_UINT8 Value,
    _Mo_In_ MO_UINTN Length)
{
#if defined(MO_ALICE_CUSTOM_MEMORY_FILL)
    MO_ALICE_CUSTOM_MEMORY_FILL(Destination, Value, Length);
#else
    PMO_UINT8 Output = (PMO_UINT8)Destination;
    for (MO_UINTN Index = 0; Index < Length; ++Index)
    {
        Output[Index] = Value;
    }
#endif
}

static MO_ALICE_INTERNAL_READER MoAliceInternalView(
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length)
{
    MO_ALICE_INTERNAL_READER Reader = { 0 };
    Reader.Data = Data;
    Reader.Length = Length;
    Reader.Valid = MO_TRUE;
    return Reader;
}

static MO_CONST MO_UINT8* MoAliceInternalTake(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader,
    _Mo_In_ MO_UINTN Length)
{
    if (!Reader->Valid || Length > Reader->Length - Reader->Position)
    {
        Reader->Valid = MO_FALSE;
        return MO_NULL;
    }
    MO_CONST MO_UINT8* Data = Reader->Data + Reader->Position;
    Reader->Position += Length;
    return Data;
}

static MO_UINT16 MoAliceInternalRead16(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader)
{
    MO_CONST MO_UINT8* Data = MoAliceInternalTake(Reader, 2);
    return Data ? MoMileFixedIntegerReadLittleEndian16(Data) : 0;
}

// ITU-T X.691 Packed Encoding Rules (PER) length-prefixed octet string.
static MO_ALICE_INTERNAL_READER MoAliceInternalReadPackedEncoding(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader)
{
    MO_ALICE_INTERNAL_READER Child = { 0 };
    MO_CONST MO_UINT8* First = MoAliceInternalTake(Reader, 1);
    if (!First || *First >= 0xC0)
    {
        Reader->Valid = MO_FALSE;
        return Child;
    }
    MO_UINTN Length = *First;
    if (Length & 0x80)
    {
        MO_CONST MO_UINT8* Second = MoAliceInternalTake(Reader, 1);
        if (!Second)
        {
            return Child;
        }
        Length = ((MO_UINTN)(*First & 0x3F) << 8) | *Second;
    }
    MO_CONST MO_UINT8* Data = MoAliceInternalTake(Reader, Length);
    if (Data)
    {
        Child = MoAliceInternalView(Data, Length);
    }
    return Child;
}

// ITU-T X.690 Basic Encoding Rules (BER) definite-length element.
static MO_ALICE_INTERNAL_READER MoAliceInternalReadBasicEncoding(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader,
    _Mo_In_ MO_UINT16 Tag)
{
    MO_ALICE_INTERNAL_READER Child = { 0 };
    MO_CONST MO_UINT8* Data = MoAliceInternalTake(Reader, (Tag > 0xFF) ? 2 : 1);
    if (!Data ||
        ((Tag > 0xFF) ? MoMileFixedIntegerReadBigEndian16(Data) : Data[0]) !=
            Tag)
    {
        Reader->Valid = MO_FALSE;
        return Child;
    }
    Data = MoAliceInternalTake(Reader, 1);
    if (!Data)
    {
        return Child;
    }
    MO_UINTN Length = Data[0];
    if (Length & 0x80)
    {
        MO_UINTN Width = Length & 0x7F;
        if (1 != Width && 2 != Width)
        {
            Reader->Valid = MO_FALSE;
            return Child;
        }
        Data = MoAliceInternalTake(Reader, Width);
        if (!Data)
        {
            return Child;
        }
        Length = (1 == Width)
            ? Data[0] : MoMileFixedIntegerReadBigEndian16(Data);
    }
    Data = MoAliceInternalTake(Reader, Length);
    if (Data)
    {
        Child = MoAliceInternalView(Data, Length);
    }
    return Child;
}

static MO_VOID MoAliceInternalNotify(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_EVENT* Event)
{
    if (Session->Configuration.Event)
    {
        Session->Configuration.Event(
            Session->Configuration.EventContext,
            Session,
            Event);
    }
}

static MO_VOID MoAliceInternalSignal(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Type)
{
    MO_ALICE_EVENT Event = { 0 };
    Event.Type = Type;
    MoAliceInternalNotify(Session, &Event);
}

static MO_RESULT MoAliceInternalRequireReady(
    _Mo_In_Opt_ MO_ALICE_SESSION_HANDLE Session)
{
    return (Session &&
        !Session->Failure && MO_ALICE_INTERNAL_PHASE_READY == Session->Phase)
        ? MO_RESULT_SUCCESS_OK : MO_RESULT_ERROR_ILLEGAL_METHOD_CALL;
}

static MO_RESULT MoAliceInternalSpace(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINTN Length)
{
    if (Length > Session->Configuration.SendCapacity)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    return (Length <= Session->Configuration.SendCapacity - Session->SendCount)
        ? MO_RESULT_SUCCESS_OK : MO_RESULT_ERROR_PENDING;
}

// Encapsulates TPKT + X.224 Data + MCS Send Data Indication (choice 26).
// Reserves the two-octet PER userData length and compacts short payloads.
static MO_VOID MoAliceInternalFinishMcs(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINTN Start,
    _Mo_In_ MO_UINT16 Channel)
{
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Start;
    MO_UINTN Length = Session->SendCount - Start;
    MO_UINTN Payload = Length - 15;
    Data[0] = TPKT_VERSION;
    Data[1] = 0; // TPKT reserved
    Data[4] = 2; // X.224 length indicator
    Data[5] = X224_TPDU_DATA;
    Data[6] = X224_TPDU_END_OF_TRANSMISSION;
    Data[7] = (MO_UINT8)(DOMAIN_MCSPDU_SEND_DATA_INDICATION << 2);
    MoMileFixedIntegerWriteBigEndian16(Data + 8, 1); // initiator: 1002 - 1001
    MoMileFixedIntegerWriteBigEndian16(Data + 10, Channel);
    Data[12] = 0x70; // high priority, segmentation BEGIN | END
    if (Payload < 0x80)
    {
        MoAliceInternalMemoryMove(Data + 14, Data + 15, Payload);
        Data[13] = (MO_UINT8)Payload;
        --Length;
        --Session->SendCount;
    }
    else
    {
        MoMileFixedIntegerWriteBigEndian16(
            Data + 13,
            (MO_UINT16)(Payload | 0x8000));
    }
    MoMileFixedIntegerWriteBigEndian16(Data + 2, (MO_UINT16)Length);
}

// [MS-RDPBCGR] 2.2.8.1.1.1.1 Share Control Header (TS_SHARECONTROLHEADER)
static MO_VOID MoAliceInternalShareHeader(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT16 Type)
{
    MoMileFixedIntegerWriteLittleEndian16(Data, (MO_UINT16)Length);
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 2,
        (MO_UINT16)(Type | TS_PROTOCOL_VERSION));
    MoMileFixedIntegerWriteLittleEndian16(Data + 4, 1002); // pduSource
}

// [MS-RDPBCGR] 2.2.8.1.1.1.2 Share Data Header (TS_SHAREDATAHEADER)
static MO_VOID MoAliceInternalDataHeader(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT8 Type)
{
    MoAliceInternalMemoryFill(Data, 0, 18);
    MoAliceInternalShareHeader(Data, Length, PDUTYPE_DATAPDU);
    MoMileFixedIntegerWriteLittleEndian32(Data + 6, 0x000103EA); // shareID
    Data[11] = STREAM_LOW;
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, (MO_UINT16)(Length - 6));
    Data[14] = Type; // pduType2
}

// [MS-RDPEGDI] 2.2.2.1 Orders Update (TS_UPDATE_ORDERS_PDU_DATA)
static MO_VOID MoAliceInternalSealOrders(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    if (!Session->OrderCount)
    {
        return;
    }
    MO_UINTN Start = Session->OrderStart;
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Start;
    MoAliceInternalDataHeader(
        Data + 15,
        Session->SendCount - Start - 15,
        PDUTYPE2_UPDATE);
    // UPDATETYPE_ORDERS (0) and padding.
    MoAliceInternalMemoryFill(Data + 33, 0, 8);
    MoMileFixedIntegerWriteLittleEndian16(Data + 37, Session->OrderCount);
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    Session->OrderCount = 0;
}

static PMO_UINT8 MoAliceInternalBeginData(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Type,
    _Mo_In_ MO_UINTN Length)
{
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Session->SendCount;
    Session->SendCount += 33 + Length;
    MoAliceInternalDataHeader(Data + 15, 18 + Length, Type);
    return Data + 33;
}

static MO_RESULT MoAliceInternalSendControl(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Type,
    _Mo_In_ MO_UINT32 Value)
{
    MoAliceInternalSealOrders(Session);
    MO_UINTN Length = (PDUTYPE2_SHUTDOWN_DENIED == Type)
        ? 0
        : ((PDUTYPE2_SYNCHRONIZE == Type || PDUTYPE2_UPDATE == Type) ? 4 : 8);
    MO_RESULT Result = MoAliceInternalSpace(Session, 33 + Length);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(Session, Type, Length);
    MoAliceInternalMemoryFill(Data, 0, Length);
    switch (Type)
    {
    case PDUTYPE2_SYNCHRONIZE:
        MoMileFixedIntegerWriteLittleEndian16(Data, SYNCMSGTYPE_SYNC);
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1002); // targetUser
        break;
    case PDUTYPE2_CONTROL:
        MoMileFixedIntegerWriteLittleEndian16(Data, (MO_UINT16)Value);
        if (CTRLACTION_GRANTED_CONTROL == Value)
        {
            MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1002); // grantId
            MoMileFixedIntegerWriteLittleEndian32(Data + 4, 1002); // controlId
        }
        break;
    case PDUTYPE2_FONTMAP:
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 4,
            FONTMAP_FIRST | FONTMAP_LAST);
        MoMileFixedIntegerWriteLittleEndian16(Data + 6, 4); // entrySize
        break;
    case PDUTYPE2_UPDATE:
        MoMileFixedIntegerWriteLittleEndian16(Data, UPDATETYPE_SYNCHRONIZE);
        break;
    case PDUTYPE2_POINTER:
        MoMileFixedIntegerWriteLittleEndian16(Data, TS_PTRMSGTYPE_SYSTEM);
        MoMileFixedIntegerWriteLittleEndian32(Data + 4, Value);
        break;
    default:
        break;
    }
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.6.1 Virtual Channel PDU
// - 2.2.6.1.1 Channel PDU Header (CHANNEL_PDU_HEADER)
static PMO_UINT8 MoAliceInternalBeginChannel(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 TotalLength,
    _Mo_In_ MO_UINT32 Flags,
    _Mo_In_ MO_UINTN ChunkLength)
{
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Session->SendCount;
    Session->SendCount += 23 + ChunkLength;
    MoMileFixedIntegerWriteLittleEndian32(Data + 15, TotalLength);
    MoMileFixedIntegerWriteLittleEndian32(Data + 19, Flags);
    return Data + 23;
}

static MO_RESULT MoAliceInternalSendChannel(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT16 Channel,
    _Mo_In_ MO_CONST MO_UINT8* Message,
    _Mo_In_ MO_UINTN Length)
{
    MoAliceInternalSealOrders(Session);
    MO_RESULT Result = MoAliceInternalSpace(Session, 23 + Length);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginChannel(
        Session,
        (MO_UINT32)Length,
        CHANNEL_FLAG_FIRST | CHANNEL_FLAG_LAST,
        Length);
    MoAliceInternalMemoryCopy(Data, Message, Length);
    MoAliceInternalFinishMcs(Session, Start, Channel);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPECLIP]
// - 2.2.1 Clipboard PDU Header (CLIPRDR_HEADER)
// - 2.2.3.1.1.1 Short Format Name (CLIPRDR_SHORT_FORMAT_NAME)
// - 2.2.5.1 Format Data Request PDU (CLIPRDR_FORMAT_DATA_REQUEST)
static MO_RESULT MoAliceInternalSendClipboard(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT16 Type,
    _Mo_In_ MO_UINT16 Flags,
    _Mo_In_ MO_UINT32 Identifier,
    _Mo_In_ MO_UINTN BodyLength)
{
    MO_UINT8 Message[44] = { 0 };
    MoMileFixedIntegerWriteLittleEndian16(Message, Type);
    MoMileFixedIntegerWriteLittleEndian16(Message + 2, Flags);
    MoMileFixedIntegerWriteLittleEndian32(Message + 4, (MO_UINT32)BodyLength);
    MoMileFixedIntegerWriteLittleEndian32(Message + 8, Identifier);
    return MoAliceInternalSendChannel(
        Session,
        Session->ClipboardChannel,
        Message,
        8 + BodyLength);
}

// [MS-RDPEA]
// - 2.2.1 RDPSND PDU Header (SNDPROLOG)
// - 2.2.2.1 Server Audio Formats and Version PDU
//   (SERVER_AUDIO_VERSION_AND_FORMATS)
// - 2.2.2.1.1 Audio Format (AUDIO_FORMAT)
// - 2.2.3.1 Training PDU (SNDTRAINING)
// - 2.2.3.9 Close PDU (SNDCLOSE)
static MO_RESULT MoAliceInternalSendAudioControl(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Type)
{
    static MO_CONST MO_UINT8 ServerAudioFormats[42] =
    {
        0x07, 0x00, 0x26, 0x00, // SNDPROLOG: SNDC_FORMATS, BodySize = 38
        0x00, 0x00, 0x00, 0x00, // dwFlags
        0x00, 0x00, 0x00, 0x00, // dwVolume
        0x00, 0x00, 0x00, 0x00, // dwPitch
        0x00, 0x00, 0x01, 0x00, // wDGramPort = 0, wNumberOfFormats = 1
        0x00, 0x05, 0x00, 0x00, // cLastBlockConfirmed = 0, wVersion = 5, bPad
        0x01, 0x00, 0x02, 0x00, // WAVE_FORMAT_PCM (1), nChannels = 2
        0x44, 0xAC, 0x00, 0x00, // nSamplesPerSec = 44100
        0x10, 0xB1, 0x02, 0x00, // nAvgBytesPerSec = 176400
        0x04, 0x00, 0x10, 0x00, // nBlockAlign = 4, wBitsPerSample = 16
        0x00, 0x00 // cbSize = 0
    };
    if (SNDC_FORMATS == Type)
    {
        return MoAliceInternalSendChannel(
            Session,
            Session->AudioChannel,
            ServerAudioFormats,
            sizeof(ServerAudioFormats));
    }
    MO_UINT8 Message[8] = { 0 };
    MO_UINTN Length = (SNDC_TRAINING == Type) ? 8 : 4;
    Message[0] = Type;
    Message[2] = (MO_UINT8)(Length - 4);
    return MoAliceInternalSendChannel(
        Session,
        Session->AudioChannel,
        Message,
        Length);
}

static MO_BOOL MoAliceInternalChannelName(
    _Mo_In_ MO_CONST MO_UINT8* Name,
    _Mo_In_ PMO_CONSTANT_CHAR Expected,
    _Mo_In_ MO_UINTN Length)
{
    for (MO_UINTN Index = 0; Index < Length; ++Index)
    {
        MO_UINT8 Value = Name[Index];
        if (Value >= 'A' && Value <= 'Z')
        {
            Value += 'a' - 'A';
        }
        if (Value != (MO_UINT8)Expected[Index])
        {
            return MO_FALSE;
        }
    }
    return MO_TRUE;
}

// [MS-RDPBCGR]
// - 2.2.1.1 Client X.224 Connection Request PDU
// - 2.2.1.1.1 RDP Negotiation Request (RDP_NEG_REQ)
// - 2.2.1.2 Server X.224 Connection Confirm PDU
// - 2.2.1.2.1 RDP Negotiation Response (RDP_NEG_RSP)
static MO_RESULT MoAliceInternalConnectionRequest(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    if (Reader.Length < 11 ||
        X224_TPDU_CONNECTION_REQUEST != (Reader.Data[5] & 0xF0))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINTN Position = 11;
    if (Position < Reader.Length && TYPE_RDP_NEG_REQ != Reader.Data[Position])
    {
        while (Position + 1 < Reader.Length)
        {
            if ('\r' == Reader.Data[Position++] &&
                '\n' == Reader.Data[Position])
            {
                ++Position;
                break;
            }
        }
    }
    MO_BOOL Negotiation =
        Position < Reader.Length && TYPE_RDP_NEG_REQ == Reader.Data[Position];
    if (Negotiation)
    {
        if (Reader.Length - Position < 8)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        Session->RequestedProtocols = MoMileFixedIntegerReadLittleEndian32(
            Reader.Data + Position + 4);
    }
    static MO_CONST MO_UINT8 ConfirmTemplate[19] =
    {
        0x03, 0x00, 0x00, 0x00, // TPKT header
        0x00, 0xD0, 0x00, 0x00, // X.224 Connection Confirm, DST-REF = 0
        0x12, 0x34, 0x00, // SRC-REF = 0x1234, CLASS 0
        0x02, 0x01, 0x08, 0x00, // TYPE_RDP_NEG_RSP, EXTENDED_CLIENT_DATA, len=8
        0x00, 0x00, 0x00, 0x00 // PROTOCOL_RDP (0)
    };
    MO_UINTN Length = Negotiation ? 19 : 11;
    PMO_UINT8 Data = Session->Configuration.SendBuffer;
    MoAliceInternalMemoryCopy(Data, ConfirmTemplate, Length);
    Data[3] = (MO_UINT8)Length;
    Data[4] = (MO_UINT8)(Length - 5);
    Session->SendCount = Length;
    Session->Phase = MO_ALICE_INTERNAL_PHASE_CONNECT;
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.1.3 Client MCS Connect Initial PDU with GCC Conference Create Request
// - 2.2.1.4 Server MCS Connect Response PDU with GCC Conference Create Response
static MO_RESULT MoAliceInternalConnectInitial(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Packet)
{
    MO_ALICE_INTERNAL_READER Connect = MoAliceInternalReadBasicEncoding(
        &Packet,
        MCS_CONNECT_INITIAL);
    MoAliceInternalReadBasicEncoding(&Connect, BER_TAG_OCTET_STRING);
    MoAliceInternalReadBasicEncoding(&Connect, BER_TAG_OCTET_STRING);
    MoAliceInternalReadBasicEncoding(&Connect, BER_TAG_BOOLEAN);
    for (MO_UINTN Index = 0; Index < 3; ++Index)
    {
        // target/minimum/maximum DomainParameters.
        MoAliceInternalReadBasicEncoding(&Connect, BER_TAG_SEQUENCE);
    }
    MO_ALICE_INTERNAL_READER Gcc = MoAliceInternalReadBasicEncoding(
        &Connect,
        BER_TAG_OCTET_STRING);
    MoAliceInternalTake(&Gcc, 7); // T.124 ConnectData OID prefix
    Gcc = MoAliceInternalReadPackedEncoding(&Gcc); // ConnectData::connectPDU
    // ConferenceCreateRequest prefix and H.221 key "Duca".
    MoAliceInternalTake(&Gcc, 12);
    // [MS-RDPBCGR] 2.2.1.3.1 User Data Header (TS_UD_HEADER)
    MO_ALICE_INTERNAL_READER Blocks = MoAliceInternalReadPackedEncoding(&Gcc);
    if (!Packet.Valid || !Connect.Valid || !Blocks.Valid)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_BOOL CoreSeen = MO_FALSE;
    MO_BOOL NetworkSeen = MO_FALSE;
    MO_UINT16 ChannelCount = 0;
    while (Blocks.Length - Blocks.Position >= 4)
    {
        MO_UINT16 Type = MoAliceInternalRead16(&Blocks);
        MO_UINTN BlockSize = MoAliceInternalRead16(&Blocks);
        if (BlockSize < 4 || BlockSize - 4 > Blocks.Length - Blocks.Position)
        {
            break;
        }
        BlockSize -= 4;
        MO_CONST MO_UINT8* Body = MoAliceInternalTake(&Blocks, BlockSize);
        // [MS-RDPBCGR] 2.2.1.3.2 Client Core Data (TS_UD_CS_CORE)
        if (CS_CORE == Type && !CoreSeen && BlockSize >= 10)
        {
            CoreSeen = MO_TRUE;
            MO_UINT16 Width = MoMileFixedIntegerReadLittleEndian16(Body + 4);
            MO_UINT16 Height = MoMileFixedIntegerReadLittleEndian16(Body + 6);
            if (!Width || !Height ||
                Width > MO_INT16_MAX || Height > MO_INT16_MAX)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            Session->Size.Width = (MO_INT16)Width;
            Session->Size.Height = (MO_INT16)Height;
            MO_UINT16 Legacy = MoMileFixedIntegerReadLittleEndian16(Body + 8);
            MO_UINT16 Depth = (RNS_UD_COLOR_8BPP == Legacy) ? 8 : 0;
            if (BlockSize >= 130)
            {
                MO_UINT16 PostBeta = MoMileFixedIntegerReadLittleEndian16(
                    Body + 128);
                Depth = (RNS_UD_COLOR_8BPP == PostBeta) ? 8
                    : ((RNS_UD_COLOR_16BPP_565 == PostBeta) ? 16
                        : ((RNS_UD_COLOR_24BPP == PostBeta) ? 24 : 0));
            }
            if (BlockSize >= 138)
            {
                Depth = MoMileFixedIntegerReadLittleEndian16(Body + 136);
            }
            Session->BitsPerPixel = Depth;
        }
        // [MS-RDPBCGR]
        // - 2.2.1.3.4 Client Network Data (TS_UD_CS_NET)
        // - 2.2.1.3.4.1 Channel Definition Structure (CHANNEL_DEF)
        if (CS_NET == Type && !NetworkSeen && BlockSize >= 4)
        {
            MO_UINT32 Count = MoMileFixedIntegerReadLittleEndian32(Body);
            if (Count > 31 || Count > (BlockSize - 4) / 12)
            {
                continue;
            }
            NetworkSeen = MO_TRUE;
            ChannelCount = (MO_UINT16)Count;
            for (MO_UINT16 Index = 0; Index < ChannelCount; ++Index)
            {
                MO_CONST MO_UINT8* Name = Body + 4 + 12 * Index;
                if (!Session->ClipboardChannel &&
                    MoAliceInternalChannelName(Name, "cliprdr", 7))
                {
                    Session->ClipboardChannel = (MO_UINT16)(1004 + Index);
                }
                if (!Session->AudioChannel && !Name[6] &&
                    MoAliceInternalChannelName(Name, "rdpsnd", 6))
                {
                    Session->AudioChannel = (MO_UINT16)(1004 + Index);
                }
            }
        }
    }
    if (!CoreSeen ||
        (8 != Session->BitsPerPixel &&
        16 != Session->BitsPerPixel && 24 != Session->BitsPerPixel))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }

    // [MS-RDPBCGR] 2.2.1.4.2 Server Core Data (TS_UD_SC_CORE)
    static MO_CONST MO_UINT8 ConnectResponsePrefix[89] =
    {
        0x03, 0x00, 0x00, 0x00, // TPKT header (+2: TotalLength)
        0x02, 0xF0, 0x80, // X.224 Data TPDU
        0x7F, 0x66, 0x82, 0x00, 0x00, // MCS Connect-Response (+10: Total - 12)
        0x0A, 0x01, 0x00, // result: rt-successful (0)
        0x02, 0x01, 0x00, // calledConnectId: 0
        0x30, 0x1A, // DomainParameters SEQUENCE (26 bytes)
        0x02, 0x01, 0x22, // maxChannelIds = 34
        0x02, 0x01, 0x03, // maxUserIds = 3
        0x02, 0x01, 0x00, // maxTokenIds = 0
        0x02, 0x01, 0x01, // numPriorities = 1
        0x02, 0x01, 0x00, // minThroughput = 0
        0x02, 0x01, 0x01, // maxHeight = 1
        0x02, 0x03, 0x00, 0xFF, 0xF8, // maxMCSPDUsize = 65528
        0x02, 0x01, 0x02, // protocolVersion = 2
        0x04, 0x82, 0x00, 0x00, // userData OCTET STRING (+48: Total - 50)
        0x00, 0x05, 0x00, 0x14, 0x7C, 0x00, 0x01, // T.124 GCC OID
        0x2A, 0x14, 0x76, 0x0A, 0x01, 0x01, // ConferenceCreateResponse
        0x00, 0x01, 0xC0, 0x00, // userData set
        0x4D, 0x63, 0x44, 0x6E, // H.221 server key "McDn"
        0x00, 0x00, // PER userData length (+71: UserLength | 0x8000)
        0x01, 0x0C, 0x10, 0x00, // TS_UD_SC_CORE: type = SC_CORE, length = 16
        0x04, 0x00, 0x08, 0x00, // version = 0x00080004
        0x00, 0x00, 0x00, 0x00, // +81: clientRequestedProtocols
        0x00, 0x00, 0x00, 0x00 // earlyCapabilityFlags = 0
    };
    // [MS-RDPBCGR]
    // - 2.2.1.4.4 Server Network Data (TS_UD_SC_NET)
    // - 2.2.1.4.3 Server Security Data (TS_UD_SC_SEC1)
    MO_UINT16 NetworkLength =
        (MO_UINT16)(8U + 2U * (ChannelCount + (ChannelCount & 1U)));
    MO_UINTN UserLength = 16U + NetworkLength + 12U;
    MO_UINTN Total = 73U + UserLength;
    PMO_UINT8 Data = Session->Configuration.SendBuffer;
    MoAliceInternalMemoryFill(Data, 0, Total);
    MoAliceInternalMemoryCopy(
        Data,
        ConnectResponsePrefix,
        sizeof(ConnectResponsePrefix));
    MoMileFixedIntegerWriteBigEndian16(Data + 2, (MO_UINT16)Total);
    MoMileFixedIntegerWriteBigEndian16(Data + 10, (MO_UINT16)(Total - 12));
    MoMileFixedIntegerWriteBigEndian16(Data + 48, (MO_UINT16)(Total - 50));
    MoMileFixedIntegerWriteBigEndian16(
        Data + 71,
        (MO_UINT16)(UserLength | 0x8000));
    MoMileFixedIntegerWriteLittleEndian32(
        Data + 81,
        Session->RequestedProtocols);
    PMO_UINT8 Network = Data + 89;
    MoMileFixedIntegerWriteLittleEndian16(Network, SC_NET);
    MoMileFixedIntegerWriteLittleEndian16(Network + 2, NetworkLength);
    MoMileFixedIntegerWriteLittleEndian16(
        Network + 4,
        MO_ALICE_INTERNAL_MCS_GLOBAL);
    MoMileFixedIntegerWriteLittleEndian16(Network + 6, ChannelCount);
    for (MO_UINT16 Index = 0; Index < ChannelCount; ++Index)
    {
        MoMileFixedIntegerWriteLittleEndian16(
            Network + 8 + Index * 2,
            (MO_UINT16)(1004 + Index));
    }
    PMO_UINT8 Security = Network + NetworkLength;
    MoMileFixedIntegerWriteLittleEndian16(Security, SC_SECURITY);
    MoMileFixedIntegerWriteLittleEndian16(Security + 2, 12);
    Session->SendCount = Total;
    Session->Phase = MO_ALICE_INTERNAL_PHASE_ATTACH;
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.1.12 Server License Error PDU - Valid Client
// - 2.2.1.12.1 Valid Client License Data (LICENSE_VALID_CLIENT_DATA)
// - 2.2.1.12.1.1 Licensing Preamble (LICENSE_PREAMBLE)
// - 2.2.1.12.1.2 Licensing Binary Blob (LICENSE_BINARY_BLOB)
// - 2.2.1.12.1.3 Licensing Error Message (LICENSE_ERROR_MESSAGE)
// - 2.2.1.13.1.1 Demand Active PDU Data (TS_DEMAND_ACTIVE_PDU)
// - 2.2.7.1.1 General Capability Set (TS_GENERAL_CAPABILITYSET)
// - 2.2.7.1.2 Bitmap Capability Set (TS_BITMAP_CAPABILITYSET)
// - 2.2.7.1.3 Order Capability Set (TS_ORDER_CAPABILITYSET)
// - 2.2.7.1.5 Pointer Capability Set (TS_POINTER_CAPABILITYSET)
// - 2.2.7.1.6 Input Capability Set (TS_INPUT_CAPABILITYSET)
// - 2.2.7.2.4 Share Capability Set (TS_SHARE_CAPABILITYSET)
// - 2.2.7.2.5 Font Capability Set (TS_FONT_CAPABILITYSET)
static MO_RESULT MoAliceInternalDemandActive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    static MO_CONST MO_UINT8 ValidClientLicense[20] =
    {
        0x80, 0x00, 0x00, 0x00, // TS_SECURITY_HEADER: SEC_LICENSE_PKT
        0xFF, 0x03, 0x10, 0x00, // LICENSE_PREAMBLE: ERROR_ALERT, v3.0, size=16
        0x07, 0x00, 0x00, 0x00, // dwErrorCode = STATUS_VALID_CLIENT
        0x02, 0x00, 0x00, 0x00, // dwStateTransition = ST_NO_TRANSITION
        0x04, 0x00, 0x00, 0x00 // LICENSE_BINARY_BLOB: BB_ERROR_BLOB, len=0
    };
    static MO_CONST MO_UINT8 DemandActivePrefix[76] =
    {
        0x1A, 0x01, 0x11, 0x00, 0xEA, 0x03, // TS_SHARECONTROLHEADER (len = 282)
        0xEA, 0x03, 0x01, 0x00, 0x06, 0x00, 0x02, 0x01, // shareID, desc=6, 258
        'A', 'l', 'i', 'c', 'e', 0x00, 0x07, 0x00, 0x00, 0x00, // 7 caps
        0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, // CAPSTYPE_GENERAL (24)
        0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // protocolVersion 0x200
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, // refreshRectSupport=1
        0x02, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x01, 0x00, // CAPSTYPE_BITMAP (28)
        0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, // +52 bpp, +60/+62 size
        0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, // bitmapCompression = 1
        0x01, 0x00, 0x00, 0x00 // multipleRectangleSupport = 1
    };
    MO_RESULT Result = MoAliceInternalSpace(Session, 35 + 297);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    MoAliceInternalMemoryCopy(
        Session->Configuration.SendBuffer + Start + 15,
        ValidClientLicense,
        sizeof(ValidClientLicense));
    Session->SendCount += 15 + sizeof(ValidClientLicense);
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);

    Start = Session->SendCount;
    PMO_UINT8 Share = Session->Configuration.SendBuffer + Start + 15;
    MoAliceInternalMemoryFill(Share, 0, 282);
    MoAliceInternalMemoryCopy(
        Share,
        DemandActivePrefix,
        sizeof(DemandActivePrefix));
    MoMileFixedIntegerWriteLittleEndian16(Share + 52, Session->BitsPerPixel);
    MoMileFixedIntegerWriteLittleEndian16(
        Share + 60,
        (MO_UINT16)Session->Size.Width);
    MoMileFixedIntegerWriteLittleEndian16(
        Share + 62,
        (MO_UINT16)Session->Size.Height);
    MoMileFixedIntegerWriteLittleEndian16(Share + 76, CAPSTYPE_ORDER);
    MoMileFixedIntegerWriteLittleEndian16(Share + 78, 88);
    MoMileFixedIntegerWriteLittleEndian16(
        Share + 110,
        NEGOTIATEORDERSUPPORT | COLORINDEXSUPPORT);
    Share[112 + TS_NEG_DSTBLT_INDEX] = 1;
    Share[112 + TS_NEG_PATBLT_INDEX] = 1;
    Share[112 + TS_NEG_SCRBLT_INDEX] = 1;
    Share[112 + TS_NEG_LINETO_INDEX] = 1;
    Share[112 + TS_NEG_POLYLINE_INDEX] = 1;
    MoMileFixedIntegerWriteLittleEndian16(Share + 164, CAPSTYPE_POINTER);
    MoMileFixedIntegerWriteLittleEndian16(Share + 166, 10);
    MoMileFixedIntegerWriteLittleEndian16(Share + 168, 1); // colorPointerFlag
    MoMileFixedIntegerWriteLittleEndian16(Share + 170, 1); // CacheSize = 1
    MoMileFixedIntegerWriteLittleEndian16(Share + 174, CAPSTYPE_INPUT);
    MoMileFixedIntegerWriteLittleEndian16(Share + 176, 88);
    MoMileFixedIntegerWriteLittleEndian16(
        Share + 178,
        INPUT_FLAG_SCANCODES | INPUT_FLAG_UNICODE);
    MoMileFixedIntegerWriteLittleEndian16(Share + 262, CAPSTYPE_SHARE);
    MoMileFixedIntegerWriteLittleEndian16(Share + 264, 8);
    MoMileFixedIntegerWriteLittleEndian16(Share + 266, 1002); // nodeID
    MoMileFixedIntegerWriteLittleEndian16(Share + 270, CAPSTYPE_FONT);
    MoMileFixedIntegerWriteLittleEndian16(Share + 272, 8);
    MoMileFixedIntegerWriteLittleEndian16(Share + 274, FONTSUPPORT_FONTLIST);
    Session->SendCount += 15 + 282;
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    Session->Phase = MO_ALICE_INTERNAL_PHASE_CONFIRM;
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.1.13.2.1 Confirm Active PDU Data (TS_CONFIRM_ACTIVE_PDU)
// - 2.2.7.1.3 Order Capability Set (TS_ORDER_CAPABILITYSET)
// - 2.2.7.1.5 Pointer Capability Set (TS_POINTER_CAPABILITYSET)
// - 2.2.7.1.11 Sound Capability Set (TS_SOUND_CAPABILITYSET)
static MO_RESULT MoAliceInternalConfirmActive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    if (MO_ALICE_INTERNAL_PHASE_CONFIRM != Session->Phase)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MoAliceInternalTake(&Reader, 6); // shareID (4) + originatorID (2)
    MO_UINTN SourceLength = MoAliceInternalRead16(&Reader);
    MO_UINTN CombinedLength = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, SourceLength);
    MO_UINT16 Count = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, 2); // pad2Octets
    if (!Reader.Valid || CombinedLength < 4)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_RESULT Result = MoAliceInternalSpace(Session, 78);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_INTERNAL_READER Capabilities = MoAliceInternalView(
        Reader.Data + Reader.Position,
        MO_MIN(Reader.Length - Reader.Position, CombinedLength - 4));
    MO_ALICE_EVENT Event = { 0 };
    Event.Type = MO_ALICE_EVENT_PRIMARY_ORDERS;
    MO_BOOL PointerSeen = MO_FALSE;
    for (MO_UINT16 Index = 0; Index < Count; ++Index)
    {
        if (Capabilities.Length - Capabilities.Position < 4)
        {
            break;
        }
        MO_UINT16 Type = MoAliceInternalRead16(&Capabilities);
        MO_UINTN Size = MoAliceInternalRead16(&Capabilities);
        if (Size < 4 || Size - 4 > Capabilities.Length - Capabilities.Position)
        {
            break;
        }
        Size -= 4;
        MO_CONST MO_UINT8* Body = MoAliceInternalTake(&Capabilities, Size);
        if (CAPSTYPE_ORDER == Type &&
            Size >= 64 &&
            !Event.Payload.PrimaryOrders.Support)
        {
            Event.Payload.PrimaryOrders.Flags =
                MoMileFixedIntegerReadLittleEndian16(Body + 30);
            Event.Payload.PrimaryOrders.Support = Body + 32;
            if (Size >= 68 &&
                (Event.Payload.PrimaryOrders.Flags & ORDERFLAGS_EXTRA_FLAGS))
            {
                Event.Payload.PrimaryOrders.ExtendedFlags =
                    MoMileFixedIntegerReadLittleEndian16(Body + 66);
            }
        }
        if (CAPSTYPE_POINTER == Type && !PointerSeen)
        {
            PointerSeen = MO_TRUE;
            Session->Flags &=
                (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE;
            if (Size >= 4 && MoMileFixedIntegerReadLittleEndian16(Body + 2))
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE;
            }
        }
        if (CAPSTYPE_SOUND == Type && Size >= 2)
        {
            Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_BEEP;
            if (MoMileFixedIntegerReadLittleEndian16(Body) & SOUND_FLAG_BEEPS)
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_BEEP;
            }
        }
    }
    MoAliceInternalNotify(Session, &Event);
    MoAliceInternalSendControl(Session, PDUTYPE2_SYNCHRONIZE, 0);
    MoAliceInternalSendControl(Session, PDUTYPE2_CONTROL, CTRLACTION_COOPERATE);
    Session->Phase = MO_ALICE_INTERNAL_PHASE_FINALIZE;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalActivate(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    MO_UINTN Required =
        119 +
        ((8 == Session->BitsPerPixel) ? 809U : 0U) +
        (Session->ClipboardChannel ? 78U : 0U) +
        (Session->AudioChannel ? 65U : 0U);
    MO_RESULT Result = MoAliceInternalSpace(Session, Required);
    if (Result)
    {
        return Result;
    }
    MoAliceInternalSendControl(Session, PDUTYPE2_FONTMAP, 0);
    MoAliceInternalSendControl(Session, PDUTYPE2_UPDATE, 0);
    MoAliceInternalSendControl(Session, PDUTYPE2_POINTER, SYSPTR_DEFAULT);
    if (8 == Session->BitsPerPixel)
    {
        // [MS-RDPBCGR]
        // - 2.2.9.1.1.3.1.1.1 Palette Update Data (TS_UPDATE_PALETTE_DATA)
        // - 2.2.9.1.1.3.1.1.2 RGB Palette Entry (TS_PALETTE_ENTRY)
        MO_UINTN Start = Session->SendCount;
        PMO_UINT8 Data = MoAliceInternalBeginData(
            Session,
            PDUTYPE2_UPDATE,
            776);
        MoMileFixedIntegerWriteLittleEndian16(Data, UPDATETYPE_PALETTE);
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0);
        MoMileFixedIntegerWriteLittleEndian32(Data + 4, 256);
        for (MO_UINT16 Index = 0; Index < 256; ++Index)
        {
            MO_UINT8 Red = (MO_UINT8)(Index >> 5);
            MO_UINT8 Green = (MO_UINT8)((Index >> 2) & 7);
            Data[8 + Index * 3] =
                (MO_UINT8)((Red << 5) | (Red << 2) | (Red >> 1));
            Data[9 + Index * 3] =
                (MO_UINT8)((Green << 5) | (Green << 2) | (Green >> 1));
            Data[10 + Index * 3] = (MO_UINT8)((Index & 3) * 85);
        }
        MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    }
    if (Session->ClipboardChannel)
    {
        // [MS-RDPECLIP]
        // - 2.2.2.1 Clipboard Capabilities PDU (CLIPRDR_CAPS)
        // - 2.2.2.1.1.1 General Capability Set (CLIPRDR_GENERAL_CAPABILITY)
        // - 2.2.2.2 Server Monitor Ready PDU (CLIPRDR_MONITOR_READY)
        static MO_CONST MO_UINT8 ClipboardCapabilities[24] =
        {
            0x07, 0x00, 0x00, 0x00, // CB_CLIP_CAPS, msgFlags = 0
            0x10, 0x00, 0x00, 0x00, // dataLen = 16
            0x01, 0x00, 0x00, 0x00, // cCapabilitiesSets = 1, pad1 = 0
            0x01, 0x00, 0x0C, 0x00, // CB_CAPSTYPE_GENERAL, lengthCapability=12
            0x02, 0x00, 0x00, 0x00, // CB_CAPS_VERSION_2
            0x00, 0x00, 0x00, 0x00 // generalFlags = 0 (short format names)
        };
        MoAliceInternalSendChannel(
            Session,
            Session->ClipboardChannel,
            ClipboardCapabilities,
            sizeof(ClipboardCapabilities));
        MoAliceInternalSendClipboard(Session, CB_MONITOR_READY, 0, 0, 0);
    }
    if (Session->AudioChannel)
    {
        MoAliceInternalSendAudioControl(Session, SNDC_FORMATS);
    }
    Session->Phase = MO_ALICE_INTERNAL_PHASE_READY;
    MoAliceInternalSignal(Session, MO_ALICE_EVENT_READY);
    if (Session->ClipboardChannel)
    {
        MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_CHANGED);
    }
    return MO_RESULT_SUCCESS_OK;
}

static MO_BOOL MoAliceInternalClipboardSize(
    _Mo_In_ MO_UINTN UnitCount,
    _Mo_Out_ PMO_UINTN TotalLength,
    _Mo_Out_ PMO_UINTN RequiredSpace)
{
    MO_UINTN Bytes = 0;
    if (!MoMileFixedIntegerCheckedAddition(&Bytes, MO_FALSE, UnitCount, 1) ||
        !MoMileFixedIntegerCheckedMultiplication(&Bytes, MO_FALSE, Bytes, 2) ||
        !MoMileFixedIntegerCheckedAddition(TotalLength, MO_FALSE, Bytes, 8) ||
        *TotalLength > MO_UINT32_MAX)
    {
        return MO_FALSE;
    }
    MO_UINTN Fragments = *TotalLength / 1600 + (0 != *TotalLength % 1600);
    return MoMileFixedIntegerCheckedMultiplication(
        &Bytes,
        MO_FALSE,
        Fragments,
        23) &&
        MoMileFixedIntegerCheckedAddition(
            RequiredSpace,
            MO_FALSE,
            *TotalLength,
            Bytes);
}

static MO_VOID MoAliceInternalClipboardNotify(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Flags,
    _Mo_In_Opt_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length)
{
    MO_ALICE_EVENT Event = { 0 };
    Event.Type = MO_ALICE_EVENT_CLIPBOARD_TEXT;
    Event.Payload.Clipboard.Flags = Flags;
    Event.Payload.Clipboard.Data = Data;
    Event.Payload.Clipboard.Length = Length;
    Event.Payload.Clipboard.TotalLength = Session->ClipboardLength;
    Event.Payload.Clipboard.Result = Session->ClipboardResult;
    MoAliceInternalNotify(Session, &Event);
}

// [MS-RDPECLIP] 2.2.5.2 Format Data Response PDU (CLIPRDR_FORMAT_DATA_RESPONSE)
static MO_RESULT MoAliceInternalClipboardReply(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Identifier)
{
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL) ||
        CF_UNICODETEXT != Identifier)
    {
        return MoAliceInternalSendClipboard(
            Session,
            CB_FORMAT_DATA_RESPONSE,
            CB_RESPONSE_FAIL,
            0,
            0);
    }
    MO_UINTN Total = 0;
    MO_UINTN Required = 0;
    if (!MoAliceInternalClipboardSize(
        Session->ClipboardCount,
        &Total,
        &Required))
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    MoAliceInternalSealOrders(Session);
    MO_RESULT Result = MoAliceInternalSpace(Session, Required);
    if (Result)
    {
        return Result;
    }
    MO_UINT8 Header[8] = { 0 };
    MoMileFixedIntegerWriteLittleEndian16(Header, CB_FORMAT_DATA_RESPONSE);
    MoMileFixedIntegerWriteLittleEndian16(Header + 2, CB_RESPONSE_OK);
    MoMileFixedIntegerWriteLittleEndian32(Header + 4, (MO_UINT32)(Total - 8));
    for (MO_UINTN Position = 0; Position < Total;)
    {
        MO_UINTN Length = MO_MIN(Total - Position, 1600);
        MO_UINT32 Flags =
            (Position ? 0U : CHANNEL_FLAG_FIRST) |
            ((Length == Total - Position) ? CHANNEL_FLAG_LAST : 0U);
        MO_UINTN Start = Session->SendCount;
        PMO_UINT8 Data = MoAliceInternalBeginChannel(
            Session,
            (MO_UINT32)Total,
            Flags,
            Length);
        for (MO_UINTN Index = 0; Index < Length; ++Index)
        {
            MO_UINTN Offset = Position + Index;
            if (Offset < sizeof(Header))
            {
                Data[Index] = Header[Offset];
            }
            else
            {
                MO_UINTN Unit = (Offset - sizeof(Header)) / 2;
                MO_UINT16 Value = (Unit < Session->ClipboardCount)
                    ? Session->ClipboardText[Unit] : 0;
                Data[Index] = (MO_UINT8)(Value >> (8 * (Offset & 1)));
            }
        }
        MoAliceInternalFinishMcs(Session, Start, Session->ClipboardChannel);
        Position += Length;
    }
    MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_SENT);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPECLIP]
// - 2.2.3.1 Format List PDU (CLIPRDR_FORMAT_LIST)
// - 2.2.3.2 Format List Response PDU (FORMAT_LIST_RESPONSE)
// - 2.2.5.1 Format Data Request PDU (CLIPRDR_FORMAT_DATA_REQUEST)
// - 2.2.5.2 Format Data Response PDU (CLIPRDR_FORMAT_DATA_RESPONSE)
static MO_RESULT MoAliceInternalClipboardReceive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT32 Flags)
{
    if (Flags & CHANNEL_FLAG_FIRST)
    {
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE;
        Session->ClipboardHeaderCount = 0;
        Session->ClipboardPosition = 0;
        Session->ClipboardIdentifier = 0;
        Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED;
        if (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING)
        {
            Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED;
        }
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Header = Session->ClipboardHeader;
    while (Length &&
        Session->ClipboardHeaderCount < sizeof(Session->ClipboardHeader))
    {
        Header[Session->ClipboardHeaderCount++] = *Data++;
        --Length;
        if (sizeof(Session->ClipboardHeader) == Session->ClipboardHeaderCount)
        {
            Session->ClipboardLength =
                MoMileFixedIntegerReadLittleEndian32(Header + 4);
            MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(Header);
            if (CB_FORMAT_LIST == Type)
            {
                Session->Flags &= (MO_UINT16)~(
                    MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED |
                    MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL);
            }
            if (CB_FORMAT_DATA_RESPONSE == Type &&
                (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED))
            {
                MO_UINT16 Response =
                    MoMileFixedIntegerReadLittleEndian16(Header + 2);
                Session->ClipboardResult =
                    ((Response & CB_RESPONSE_OK) &&
                    !(Response & CB_RESPONSE_FAIL))
                    ? MO_RESULT_SUCCESS_OK : MO_RESULT_ERROR_FAIL;
                if (Session->ClipboardLength > Session->ClipboardLimit)
                {
                    Session->ClipboardResult = MO_RESULT_ERROR_OUT_OF_BOUNDS;
                }
                MoAliceInternalClipboardNotify(
                    Session,
                    MO_ALICE_CLIPBOARD_BEGIN,
                    MO_NULL,
                    0);
            }
        }
    }
    if (sizeof(Session->ClipboardHeader) == Session->ClipboardHeaderCount)
    {
        MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(Header);
        MO_UINTN Count = MO_MIN(
            Session->ClipboardLength - Session->ClipboardPosition,
            Length);
        if (CB_FORMAT_DATA_RESPONSE == Type &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED) &&
            !Session->ClipboardResult && Count)
        {
            MoAliceInternalClipboardNotify(Session, 0, Data, Count);
        }
        if (CB_FORMAT_DATA_REQUEST == Type || CB_FORMAT_LIST == Type)
        {
            for (MO_UINT32 Index = 0; Index < Count; ++Index)
            {
                MO_UINT32 Offset = Session->ClipboardPosition + Index;
                MO_UINT32 Field =
                    (CB_FORMAT_LIST == Type) ? (Offset % 36) : Offset;
                if (!Field)
                {
                    Session->ClipboardIdentifier = 0;
                }
                if (Field < 4)
                {
                    Session->ClipboardIdentifier |=
                        ((MO_UINT32)Data[Index]) << (8 * Field);
                    if (3 == Field &&
                        CB_FORMAT_LIST == Type &&
                        CF_UNICODETEXT == Session->ClipboardIdentifier)
                    {
                        Session->Flags |=
                            MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED;
                    }
                }
            }
        }
        Session->ClipboardPosition += (MO_UINT32)Count;
    }
    if (!(Flags & CHANNEL_FLAG_LAST))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (sizeof(Session->ClipboardHeader) != Session->ClipboardHeaderCount)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_RESULT Result = MO_RESULT_SUCCESS_OK;
    MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(Header);
    switch (Type)
    {
    case CB_FORMAT_LIST:
        Result = MoAliceInternalSendClipboard(
            Session,
            CB_FORMAT_LIST_RESPONSE,
            CB_RESPONSE_OK,
            0,
            0);
        if (!Result)
        {
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_CHANGED);
        }
        break;
    case CB_FORMAT_LIST_RESPONSE:
        if (MoMileFixedIntegerReadLittleEndian16(Header + 2) & CB_RESPONSE_FAIL)
        {
            Session->Flags &=
                (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL;
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_CHANGED);
        }
        break;
    case CB_FORMAT_DATA_REQUEST:
        if (Session->ClipboardPosition < 4)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        Result = MoAliceInternalClipboardReply(
            Session,
            Session->ClipboardIdentifier);
        break;
    case CB_FORMAT_DATA_RESPONSE:
        if (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED)
        {
            if (Session->ClipboardPosition != Session->ClipboardLength)
            {
                Session->ClipboardResult = MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            Session->Flags &=
                (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING;
            MoAliceInternalClipboardNotify(
                Session,
                MO_ALICE_CLIPBOARD_END,
                MO_NULL,
                0);
        }
        break;
    default:
        break;
    }
    if (!Result)
    {
        Session->Flags &=
            (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE;
    }
    return Result;
}

// [MS-RDPEA]
// - 2.2.2.2 Client Audio Formats and Version PDU
//   (CLIENT_AUDIO_VERSION_AND_FORMATS)
// - 2.2.2.1.1 Audio Format (AUDIO_FORMAT)
static MO_VOID MoAliceInternalAudioByte(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Value)
{
    MO_UINTN Position = Session->AudioPosition++;
    PMO_UINT8 Work = Session->AudioWork;
    if (SNDC_FORMATS != Session->AudioHeader[0])
    {
        if (Position < sizeof(Session->AudioWork))
        {
            Work[Position] = Value;
        }
        return;
    }
    if (Position < 20)
    {
        Work[Position] = Value;
        if (19 == Position)
        {
            Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE;
            if (MoMileFixedIntegerReadLittleEndian32(Work) & TSSNDCAPS_ALIVE)
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE;
            }
            Session->AudioFormatCount =
                MoMileFixedIntegerReadLittleEndian16(Work + 14);
        }
        return;
    }
    if (Session->AudioFormatIndex >= Session->AudioFormatCount)
    {
        return;
    }
    if (Session->AudioSkip)
    {
        --Session->AudioSkip;
        return;
    }
    Work[Session->AudioWorkCount++] = Value;
    if (18 == Session->AudioWorkCount)
    {
        if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED) &&
            WAVE_FORMAT_PCM == MoMileFixedIntegerReadLittleEndian16(Work) &&
            2 == MoMileFixedIntegerReadLittleEndian16(Work + 2) &&
            44100 == MoMileFixedIntegerReadLittleEndian32(Work + 4) &&
            16 == MoMileFixedIntegerReadLittleEndian16(Work + 14))
        {
            Session->AudioFormat = Session->AudioFormatIndex;
            Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED;
        }
        Session->AudioSkip = MoMileFixedIntegerReadLittleEndian16(Work + 16);
        ++Session->AudioFormatIndex;
        Session->AudioWorkCount = 0;
    }
}

// [MS-RDPEA]
// - 2.2.3.2 Training Confirm PDU (SNDTRAININGCONFIRM)
// - 2.2.3.8 Wave Confirm PDU (SNDWAV_CONFIRM)
static MO_RESULT MoAliceInternalAudioReceive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT32 Flags)
{
    if (Flags & CHANNEL_FLAG_FIRST)
    {
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE;
        Session->AudioHeaderCount = 0;
        Session->AudioPosition = 0;
        Session->AudioWorkCount = 0;
        Session->AudioFormatIndex = 0;
        Session->AudioFormatCount = 0;
        Session->AudioSkip = 0;
        Session->Flags &= (MO_UINT16)~(
            MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED |
            MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE);
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    while (Length && Session->AudioHeaderCount < sizeof(Session->AudioHeader))
    {
        Session->AudioHeader[Session->AudioHeaderCount++] = *Data++;
        --Length;
        if (sizeof(Session->AudioHeader) == Session->AudioHeaderCount)
        {
            Session->AudioLength = MoMileFixedIntegerReadLittleEndian16(
                Session->AudioHeader + 2);
        }
    }
    while (Length &&
        sizeof(Session->AudioHeader) == Session->AudioHeaderCount &&
        Session->AudioPosition < Session->AudioLength)
    {
        MoAliceInternalAudioByte(Session, *Data++);
        --Length;
    }
    if (!(Flags & CHANNEL_FLAG_LAST))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (sizeof(Session->AudioHeader) != Session->AudioHeaderCount)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    switch (Session->AudioHeader[0])
    {
    case SNDC_FORMATS:
    {
        MO_BOOL WasAvailable =
            MO_ALICE_INTERNAL_AUDIO_AVAILABLE == Session->AudioStage;
        Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_UNAVAILABLE;
        if (WasAvailable)
        {
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_AUDIO_CHANGED);
        }
        if (Session->AudioPosition >= 20 &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE) &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED))
        {
            MO_RESULT Result = MoAliceInternalSendAudioControl(
                Session,
                SNDC_TRAINING);
            if (Result)
            {
                return Result;
            }
            Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_TRAINING;
        }
        break;
    }
    case SNDC_TRAINING:
        if (MO_ALICE_INTERNAL_AUDIO_TRAINING == Session->AudioStage)
        {
            Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_AVAILABLE;
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_AUDIO_CHANGED);
        }
        break;
    case SNDC_WAVECONFIRM:
        if (Session->AudioPosition >= 4)
        {
            MO_UINT8 Oldest =
                (MO_UINT8)(Session->AudioNext - Session->AudioOutstanding);
            MO_INT8 Distance = MoMileFixedIntegerSequenceCompare8(
                Session->AudioWork[2],
                Oldest);
            if (Distance >= 0 && Distance < Session->AudioOutstanding)
            {
                Session->AudioOutstanding =
                    (MO_UINT8)(Session->AudioOutstanding - (Distance + 1));
                MO_ALICE_EVENT Event = { 0 };
                Event.Type = MO_ALICE_EVENT_AUDIO_CONFIRMED;
                Event.Payload.AudioConfirmed.BlockId = Session->AudioWork[2];
                Event.Payload.AudioConfirmed.Timestamp =
                    MoMileFixedIntegerReadLittleEndian16(Session->AudioWork);
                MoAliceInternalNotify(Session, &Event);
            }
        }
        break;
    default:
        break;
    }
    Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE;
    return MO_RESULT_SUCCESS_OK;
}

static MO_BOOL MoAliceInternalValidRectangle(
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Rectangle)
{
    return Rectangle &&
        Rectangle->Size.Width >= 0 && Rectangle->Size.Height >= 0;
}

static MO_BOOL MoAliceInternalIntersect(
    _Mo_InOut_ PMO_ALICE_RECTANGLE Rectangle,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    MO_INT16 Left = MO_MAX(Rectangle->Position.X, Clip->Position.X);
    MO_INT16 Top = MO_MAX(Rectangle->Position.Y, Clip->Position.Y);
    MO_INT16 Right = (MO_INT16)MO_MIN(
        (MO_INT32)Rectangle->Position.X + Rectangle->Size.Width,
        (MO_INT32)Clip->Position.X + Clip->Size.Width);
    MO_INT16 Bottom = (MO_INT16)MO_MIN(
        (MO_INT32)Rectangle->Position.Y + Rectangle->Size.Height,
        (MO_INT32)Clip->Position.Y + Clip->Size.Height);
    if (Left >= Right || Top >= Bottom)
    {
        Rectangle->Size.Width = 0;
        Rectangle->Size.Height = 0;
        return MO_FALSE;
    }
    Rectangle->Position.X = Left;
    Rectangle->Position.Y = Top;
    Rectangle->Size.Width = (MO_INT16)(Right - Left);
    Rectangle->Size.Height = (MO_INT16)(Bottom - Top);
    return MO_TRUE;
}

static MO_ALICE_RECTANGLE MoAliceInternalDesktopClip(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    MO_ALICE_RECTANGLE Desktop = { 0 };
    Desktop.Size = Session->Size;
    if (Clip)
    {
        MoAliceInternalIntersect(&Desktop, Clip);
    }
    return Desktop;
}

static MO_UINT16 MoAliceInternalColorValue(
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_UINT16 Depth)
{
    return (MO_UINT16)((16 == Depth)
        ? (((Color >> 8) & 0xF800) |
            ((Color >> 5) & 0x07E0) | ((Color >> 3) & 0x001F))
        : (((Color >> 16) & 0xE0) |
            ((Color >> 11) & 0x1C) | ((Color >> 6) & 0x03)));
}

// [MS-RDPEGDI] 2.2.2.2.1.1.1.8 Generic Color (TS_COLOR)
static MO_VOID MoAliceInternalOrderColor(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_UINT16 Depth)
{
    if (24 == Depth)
    {
        Data[0] = (MO_UINT8)(Color >> 16);
        Data[1] = (MO_UINT8)(Color >> 8);
        Data[2] = (MO_UINT8)Color;
    }
    else
    {
        MoMileFixedIntegerWriteLittleEndian16(
            Data,
            MoAliceInternalColorValue(Color, Depth));
        Data[2] = 0;
    }
}

// [MS-RDPEGDI] 2.2.2.2.1.1.1.1 Coord Field (COORD_FIELD)
static MO_VOID MoAliceInternalOrderRectangle(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle)
{
    MO_GRAPHICS_POINT Position = Rectangle->Position;
    MO_GRAPHICS_SIZE Size = Rectangle->Size;
    MoMileFixedIntegerWriteLittleEndian16(Data, (MO_UINT16)Position.X);
    MoMileFixedIntegerWriteLittleEndian16(Data + 2, (MO_UINT16)Position.Y);
    MoMileFixedIntegerWriteLittleEndian16(Data + 4, (MO_UINT16)Size.Width);
    MoMileFixedIntegerWriteLittleEndian16(Data + 6, (MO_UINT16)Size.Height);
}

// [MS-RDPEGDI] 2.2.2.1 Orders Update (TS_UPDATE_ORDERS_PDU_DATA)
static MO_RESULT MoAliceInternalReserveOrders(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT16 Count,
    _Mo_Out_ PMO_UINT8* Output)
{
    if (Length > MO_ALICE_INTERNAL_MCS_MAXIMUM - 26 ||
        Length + 41 > Session->Configuration.SendCapacity)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    if (Session->OrderCount &&
        (Session->SendCount - Session->OrderStart - 15 + Length >
            MO_ALICE_INTERNAL_MCS_MAXIMUM ||
        Session->OrderCount > 65535 - Count ||
        MoAliceInternalSpace(Session, Length)))
    {
        MoAliceInternalSealOrders(Session);
    }
    MO_RESULT Result = MoAliceInternalSpace(
        Session,
        Length + (Session->OrderCount ? 0U : 41U));
    if (Result)
    {
        return Result;
    }
    if (!Session->OrderCount)
    {
        Session->OrderStart = Session->SendCount;
        Session->SendCount += 41;
    }
    *Output = Session->Configuration.SendBuffer + Session->SendCount;
    Session->SendCount += Length;
    Session->OrderCount = (MO_UINT16)(Session->OrderCount + Count);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEGDI]
// - 2.2.2.2.1.1.2 Primary Drawing Order (PRIMARY_DRAWING_ORDER)
// - 2.2.2.2.1.1.2.5 OpaqueRect (OPAQUERECT_ORDER)
static MO_VOID MoAliceInternalOpaqueRectangle(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Color)
{
    Data[0] = TS_STANDARD | TS_TYPE_CHANGE;
    Data[1] = TS_ENC_OPAQUERECT_ORDER;
    Data[2] = 0x7F; // fieldFlags (7 fields)
    MoAliceInternalOrderRectangle(Data + 3, Rectangle);
    MoAliceInternalOrderColor(Data + 11, Color, Session->BitsPerPixel);
}

// [MS-RDPEGDI] 2.2.2.2.1.1.2 Primary Drawing Order (PRIMARY_DRAWING_ORDER)
static MO_VOID MoAliceInternalOrderBounds(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Bounds)
{
    MO_INT16 Left = Bounds->Position.X;
    MO_INT16 Top = Bounds->Position.Y;
    Data[0] = TS_BOUND_LEFT | TS_BOUND_TOP | TS_BOUND_RIGHT | TS_BOUND_BOTTOM;
    MoMileFixedIntegerWriteLittleEndian16(Data + 1, (MO_UINT16)Left);
    MoMileFixedIntegerWriteLittleEndian16(Data + 3, (MO_UINT16)Top);
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 5,
        (MO_UINT16)(Left + Bounds->Size.Width - 1));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 7,
        (MO_UINT16)(Top + Bounds->Size.Height - 1));
}

// [MS-RDPEGDI] 2.2.2.2.1.1.1.4 Delta-Encoded Points (DELTA_PTS_FIELD)
static MO_UINT16 MoAliceInternalDeltaSize(_Mo_In_ MO_INT32 Value)
{
    return !Value ? 0 : ((Value >= -64 && Value <= 63) ? 1 : 2);
}

static PMO_UINT8 MoAliceInternalWriteDelta(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_INT32 Value)
{
    if (Value)
    {
        if (2 == MoAliceInternalDeltaSize(Value))
        {
            *Data++ = (MO_UINT8)(0x80 | (((MO_UINT32)Value >> 8) & 0x7F));
            *Data++ = (MO_UINT8)Value;
        }
        else
        {
            *Data++ = (MO_UINT8)(Value & 0x7F);
        }
    }
    return Data;
}

static MO_BOOL MoAliceInternalPixelSpan(
    _Mo_In_ MO_GRAPHICS_SIZE Dimensions,
    _Mo_In_ MO_UINT32 BytesPerPixel,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride)
{
    MO_UINT32 Row = (MO_UINT32)Dimensions.Width * BytesPerPixel;
    MO_UINTN Prefix = 0;
    MO_UINTN Required = 0;
    return Dimensions.Width > 0 &&
        Dimensions.Height > 0 &&
        Stride >= Row &&
        MoMileFixedIntegerCheckedMultiplication(
            &Prefix,
            MO_FALSE,
            (MO_UINTN)(Dimensions.Height - 1),
            Stride) &&
        MoMileFixedIntegerCheckedAddition(&Required, MO_FALSE, Prefix, Row) &&
        Required <= Size;
}

static MO_INT32 MoAliceInternalSample(
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Frame,
    _Mo_In_ MO_UINT16 Channels,
    _Mo_In_ MO_UINT16 BitsPerSample,
    _Mo_In_ MO_UINTN Channel)
{
    MO_UINTN Index = Frame * Channels + ((1 == Channels) ? 0U : Channel);
    if (8 == BitsPerSample)
    {
        return ((MO_INT32)Data[Index] - 128) * 256;
    }
    MO_UINT32 Value = MoMileFixedIntegerReadLittleEndian16(Data + Index * 2);
    return (Value >= 32768) ? ((MO_INT32)Value - 65536) : (MO_INT32)Value;
}

// [MS-RDPBCGR]
// - 2.2.8.1.1.3.1 Client Input Event PDU Data (TS_INPUT_PDU_DATA)
// - 2.2.8.1.1.3.1.1 Slow-Path Input Event (TS_INPUT_EVENT)
// - 2.2.8.1.1.3.1.1.1 Keyboard Event (TS_KEYBOARD_EVENT)
// - 2.2.8.1.1.3.1.1.2 Unicode Keyboard Event (TS_UNICODE_KEYBOARD_EVENT)
// - 2.2.8.1.1.3.1.1.3 Mouse Event (TS_POINTER_EVENT)
// - 2.2.8.1.1.3.1.1.5 Synchronize Event (TS_SYNC_EVENT)
static MO_RESULT MoAliceInternalInput(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    MO_UINT16 Count = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, 2); // pad2Octets
    if (!Reader.Valid || Count > (Reader.Length - Reader.Position) / 12)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    for (MO_UINT16 Index = 0; Index < Count; ++Index)
    {
        MO_CONST MO_UINT8* Data = MoAliceInternalTake(&Reader, 12);
        MO_UINT16 Message = MoMileFixedIntegerReadLittleEndian16(Data + 4);
        if (MO_ALICE_INTERNAL_PHASE_READY == Session->Phase &&
            (MO_ALICE_INPUT_SYNCHRONIZE == Message ||
            MO_ALICE_INPUT_SCANCODE == Message ||
            MO_ALICE_INPUT_UNICODE == Message ||
            MO_ALICE_INPUT_POINTER == Message))
        {
            MO_ALICE_EVENT Event = { 0 };
            Event.Type = MO_ALICE_EVENT_INPUT;
            Event.Payload.Input.Time =
                MoMileFixedIntegerReadLittleEndian32(Data);
            Event.Payload.Input.Message = Message;
            Event.Payload.Input.Flags =
                MoMileFixedIntegerReadLittleEndian16(Data + 6);
            Event.Payload.Input.First =
                MoMileFixedIntegerReadLittleEndian16(Data + 8);
            Event.Payload.Input.Second =
                MoMileFixedIntegerReadLittleEndian16(Data + 10);
            MoAliceInternalNotify(Session, &Event);
        }
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.8.1.1.1.2 Share Data Header (TS_SHAREDATAHEADER)
// - 2.2.1.15.1 Control PDU Data (TS_CONTROL_PDU)
// - 2.2.1.18.1 Font List PDU Data (TS_FONT_LIST_PDU)
// - 2.2.11.2.1 Refresh Rect PDU Data (TS_REFRESH_RECT_PDU)
// - 2.2.2.1.1 Shutdown Request PDU Data (TS_SHUTDOWN_REQ_PDU)
static MO_RESULT MoAliceInternalDataPdu(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    MO_CONST MO_UINT8* Header = MoAliceInternalTake(&Reader, 12);
    if (!Header || (Header[9] & PACKET_COMPRESSED))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    switch (Header[8]) // pduType2
    {
    case PDUTYPE2_INPUT:
        return MoAliceInternalInput(Session, Reader);
    case PDUTYPE2_CONTROL:
    {
        MO_UINT16 Action = MoAliceInternalRead16(&Reader);
        if (!Reader.Valid)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        return (CTRLACTION_REQUEST_CONTROL == Action)
            ? MoAliceInternalSendControl(
                Session,
                PDUTYPE2_CONTROL,
                CTRLACTION_GRANTED_CONTROL)
            : MO_RESULT_SUCCESS_OK;
    }
    case PDUTYPE2_FONTLIST:
        if (MO_ALICE_INTERNAL_PHASE_FINALIZE == Session->Phase)
        {
            MoAliceInternalTake(&Reader, 4);
            MO_UINT16 Flags = MoAliceInternalRead16(&Reader);
            if (!Reader.Valid)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            if (Flags & FONTLIST_LAST)
            {
                return MoAliceInternalActivate(Session);
            }
        }
        break;
    case PDUTYPE2_REFRESH_RECT:
    {
        MO_CONST MO_UINT8* Count = MoAliceInternalTake(&Reader, 1);
        if (!Count)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        if (*Count && MO_ALICE_INTERNAL_PHASE_READY == Session->Phase)
        {
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_REPAINT);
        }
        break;
    }
    case PDUTYPE2_SHUTDOWN_REQUEST:
        return MoAliceInternalSendControl(Session, PDUTYPE2_SHUTDOWN_DENIED, 0);
    default:
        break;
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR] 2.2.8.1.1.1.1 Share Control Header (TS_SHARECONTROLHEADER)
static MO_RESULT MoAliceInternalShares(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    if (Session->ReceivePosition > Reader.Length)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    Reader.Position = Session->ReceivePosition;
    while (Reader.Position < Reader.Length)
    {
        MO_UINTN Start = Reader.Position;
        MO_UINTN Length = MoAliceInternalRead16(&Reader);
        MO_UINT16 Type = MoAliceInternalRead16(&Reader) & 0x000F;
        MoAliceInternalTake(&Reader, 2); // pduSource
        if (!Reader.Valid || Length < 6)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        MO_CONST MO_UINT8* Body = MoAliceInternalTake(&Reader, Length - 6);
        if (!Body)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        MO_ALICE_INTERNAL_READER Pdu = MoAliceInternalView(Body, Length - 6);
        MO_RESULT Result = MO_RESULT_SUCCESS_OK;
        switch (Type)
        {
        case PDUTYPE_CONFIRMACTIVEPDU:
            Result = MoAliceInternalConfirmActive(Session, Pdu);
            break;
        case PDUTYPE_DATAPDU:
            Result = MoAliceInternalDataPdu(Session, Pdu);
            break;
        default:
            break;
        }
        if (Result)
        {
            Session->ReceivePosition = Start;
            return Result;
        }
        Session->ReceivePosition = Reader.Position;
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.1.5 Client MCS Erect Domain Request PDU
// - 2.2.1.6 Client MCS Attach User Request PDU
// - 2.2.1.7 Server MCS Attach User Confirm PDU
// - 2.2.1.8 Client MCS Channel Join Request PDU
// - 2.2.1.9 Server MCS Channel Join Confirm PDU
// - 2.2.1.11 Client Info PDU
// - 2.2.2.3 MCS Disconnect Provider Ultimatum PDU
// - 2.2.8.1.1.2.1 Basic (TS_SECURITY_HEADER)
static MO_RESULT MoAliceInternalProcessPacket(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    MO_ALICE_INTERNAL_READER Packet = MoAliceInternalView(
        Session->Configuration.ReceiveBuffer,
        Session->ReceiveCount);
    if (MO_ALICE_INTERNAL_PHASE_CONNECTION == Session->Phase)
    {
        return MoAliceInternalConnectionRequest(Session, Packet);
    }
    MoAliceInternalTake(&Packet, 7); // TPKT (4) + X.224 Data TPDU (3)
    if (MO_ALICE_INTERNAL_PHASE_CONNECT == Session->Phase)
    {
        return MoAliceInternalConnectInitial(Session, Packet);
    }
    MO_CONST MO_UINT8* Opcode = MoAliceInternalTake(&Packet, 1);
    if (!Opcode)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    switch (*Opcode >> 2)
    {
    case DOMAIN_MCSPDU_ERECT_DOMAIN_REQUEST:
        return (MO_ALICE_INTERNAL_PHASE_ATTACH == Session->Phase)
            ? MO_RESULT_SUCCESS_OK : MO_ALICE_RESULT_PROTOCOL_ERROR;
    case DOMAIN_MCSPDU_ATTACH_USER_REQUEST:
    {
        static MO_CONST MO_UINT8 AttachUserConfirm[11] =
        {
            0x03, 0x00, 0x00, 0x0B, // TPKT (length = 11)
            0x02, 0xF0, 0x80, // X.224 Data TPDU
            0x2E, 0x00, 0x00, 0x01 // attachUserConfirm: rt-successful, user=1
        };
        if (MO_ALICE_INTERNAL_PHASE_ATTACH != Session->Phase)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        MoAliceInternalMemoryCopy(
            Session->Configuration.SendBuffer,
            AttachUserConfirm,
            sizeof(AttachUserConfirm));
        Session->SendCount = sizeof(AttachUserConfirm);
        Session->Phase = MO_ALICE_INTERNAL_PHASE_INFORMATION;
        return MO_RESULT_SUCCESS_OK;
    }
    case DOMAIN_MCSPDU_CHANNEL_JOIN_REQUEST:
    {
        static MO_CONST MO_UINT8 ChannelJoinConfirmPrefix[11] =
        {
            0x03, 0x00, 0x00, 0x0F, // TPKT (length = 15)
            0x02, 0xF0, 0x80, // X.224 Data TPDU
            0x3E, 0x00, 0x00, 0x01 // channelJoinConfirm: rt-successful, user=1
        };
        MO_CONST MO_UINT8* Request = MoAliceInternalTake(&Packet, 4);
        if (Session->Phase < MO_ALICE_INTERNAL_PHASE_INFORMATION || !Request)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        PMO_UINT8 Data = Session->Configuration.SendBuffer;
        MoAliceInternalMemoryCopy(
            Data,
            ChannelJoinConfirmPrefix,
            sizeof(ChannelJoinConfirmPrefix));
        Data[11] = Request[2];
        Data[12] = Request[3];
        Data[13] = Request[2];
        Data[14] = Request[3];
        Session->SendCount = 15;
        return MO_RESULT_SUCCESS_OK;
    }
    case DOMAIN_MCSPDU_DISCONNECT_PROVIDER_ULTIMATUM:
        return (MO_ALICE_INTERNAL_PHASE_ATTACH != Session->Phase)
            ? MO_ALICE_RESULT_CLOSED : MO_ALICE_RESULT_PROTOCOL_ERROR;
    case DOMAIN_MCSPDU_SEND_DATA_REQUEST:
        break;
    default:
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    if (Session->Phase < MO_ALICE_INTERNAL_PHASE_INFORMATION)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MoAliceInternalTake(&Packet, 2); // initiator
    MO_CONST MO_UINT8* ChannelBytes = MoAliceInternalTake(&Packet, 2);
    MoAliceInternalTake(&Packet, 1); // dataPriority + segmentation
    MO_ALICE_INTERNAL_READER Payload =
        MoAliceInternalReadPackedEncoding(&Packet);
    if (!Payload.Valid)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINT16 Channel = MoMileFixedIntegerReadBigEndian16(ChannelBytes);
    if (MO_ALICE_INTERNAL_MCS_GLOBAL == Channel)
    {
        if (MO_ALICE_INTERNAL_PHASE_INFORMATION == Session->Phase)
        {
            MO_UINT16 SecurityFlags = MoAliceInternalRead16(&Payload);
            if (!Payload.Valid)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            return (SecurityFlags & SEC_INFO_PKT)
                ? MoAliceInternalDemandActive(Session) : MO_RESULT_SUCCESS_OK;
        }
        return MoAliceInternalShares(Session, Payload);
    }
    if (MO_ALICE_INTERNAL_PHASE_READY != Session->Phase ||
        (Channel != Session->ClipboardChannel &&
        Channel != Session->AudioChannel))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    MO_CONST MO_UINT8* Header = MoAliceInternalTake(&Payload, 8);
    if (!Header)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINT32 Flags = MoMileFixedIntegerReadLittleEndian32(Header + 4);
    MO_UINTN BodyLength = Payload.Length - 8;
    if ((Flags & CHANNEL_PACKET_COMPRESSED) || BodyLength > 1600)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    return (Channel == Session->ClipboardChannel)
        ? MoAliceInternalClipboardReceive(
            Session,
            Payload.Data + 8,
            BodyLength,
            Flags)
        : MoAliceInternalAudioReceive(
            Session,
            Payload.Data + 8,
            BodyLength,
            Flags);
}

static MO_RESULT MoAliceInternalSend(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    MoAliceInternalSealOrders(Session);
    MO_UINTN End = Session->SendCount;
    if (Session->SendPosition < End)
    {
        MO_UINTN Length = End - Session->SendPosition;
        MO_UINTN Transferred = 0;
        MO_RESULT Result = Session->Configuration.Write(
            Session->Configuration.TransportContext,
            Session->Configuration.SendBuffer + Session->SendPosition,
            Length,
            &Transferred);
        if (Result)
        {
            return Result;
        }
        if (Transferred > Length)
        {
            return MO_ALICE_RESULT_CALLBACK_ERROR;
        }
        Session->SendPosition += Transferred;
        if (Transferred < Length)
        {
            return MO_RESULT_ERROR_PENDING;
        }
    }
    if (Session->SendCount != End)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    Session->SendPosition = 0;
    Session->SendCount = 0;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalReceive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    PMO_UINT8 Data = Session->Configuration.ReceiveBuffer;
    MO_UINTN Target = 4;
    for (;;)
    {
        if (Session->ReceiveCount >= 4)
        {
            Target = MoMileFixedIntegerReadBigEndian16(Data + 2);
            if (TPKT_VERSION != Data[0] || Target < 7)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            if (Target > Session->Configuration.ReceiveCapacity)
            {
                return MO_RESULT_ERROR_OUT_OF_BOUNDS;
            }
        }
        if (Session->ReceiveCount == Target)
        {
            MO_RESULT Result = MoAliceInternalProcessPacket(Session);
            if (MO_RESULT_ERROR_PENDING != Result)
            {
                MoAliceInternalMemoryFill(Data, 0, Session->ReceiveCount);
                Session->ReceiveCount = 0;
                Session->ReceivePosition = 0;
            }
            return Result;
        }
        MO_UINTN Length = Target - Session->ReceiveCount;
        MO_UINTN Transferred = 0;
        MO_RESULT Result = Session->Configuration.Read(
            Session->Configuration.TransportContext,
            Data + Session->ReceiveCount,
            Length,
            &Transferred);
        if (Result)
        {
            return Result;
        }
        if (Transferred > Length)
        {
            return MO_ALICE_RESULT_CALLBACK_ERROR;
        }
        if (!Transferred)
        {
            return MO_RESULT_ERROR_PENDING;
        }
        Session->ReceiveCount += Transferred;
        if (Transferred < Length)
        {
            return MO_RESULT_SUCCESS_OK;
        }
    }
}

static MO_BOOL MoAliceInternalDisjoint(
    _Mo_In_ MO_CONSTANT_POINTER First,
    _Mo_In_ MO_UINTN FirstSize,
    _Mo_In_ MO_CONSTANT_POINTER Second,
    _Mo_In_ MO_UINTN SecondSize)
{
    MO_UINTN FirstEnd = 0;
    MO_UINTN SecondEnd = 0;
    return MoMileFixedIntegerCheckedAddition(
        &FirstEnd,
        MO_FALSE,
        (MO_UINTN)First,
        FirstSize) &&
        MoMileFixedIntegerCheckedAddition(
            &SecondEnd,
            MO_FALSE,
            (MO_UINTN)Second,
            SecondSize) &&
        ((MO_UINTN)First >= SecondEnd || (MO_UINTN)Second >= FirstEnd);
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceInitialize(
    _Mo_Out_ MO_ALICE_SESSION_HANDLE* Session,
    _Mo_Out_ PMO_ALICE_SESSION_STORAGE Storage,
    _Mo_In_ MO_CONST MO_ALICE_CONFIGURATION* Configuration)
{
    if (!Session)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    *Session = MO_NULL;
    if (!Storage || (MO_UINTN)Storage % MO_POINTER_SIZE ||
        !Configuration || !Configuration->Read || !Configuration->Write ||
        !Configuration->ReceiveBuffer || !Configuration->SendBuffer ||
        Configuration->ReceiveCapacity < 4 ||
        Configuration->SendCapacity < 3252 || Configuration->AudioWindow > 8)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    PMO_UINT8 Receive = Configuration->ReceiveBuffer;
    MO_UINTN ReceiveSize = Configuration->ReceiveCapacity;
    PMO_UINT8 Send = Configuration->SendBuffer;
    MO_UINTN SendSize = Configuration->SendCapacity;
    if (!MoAliceInternalDisjoint(
            Storage,
            sizeof(*Storage),
            Configuration,
            sizeof(*Configuration)) ||
        !MoAliceInternalDisjoint(
            Storage,
            sizeof(*Storage),
            Receive,
            ReceiveSize) ||
        !MoAliceInternalDisjoint(Storage, sizeof(*Storage), Send, SendSize) ||
        !MoAliceInternalDisjoint(Receive, ReceiveSize, Send, SendSize))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MoAliceInternalMemoryFill(Storage, 0, sizeof(*Storage));
    MO_ALICE_SESSION_HANDLE Instance = (MO_ALICE_SESSION_HANDLE)Storage;
    Instance->Configuration = *Configuration;
    if (!Instance->Configuration.AudioWindow)
    {
        Instance->Configuration.AudioWindow = 8;
    }
    Instance->AudioNext = 1;
    Instance->Phase = MO_ALICE_INTERNAL_PHASE_CONNECTION;
    *Session = Instance;
    return MO_RESULT_SUCCESS_OK;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceDispatch(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Mode)
{
    if (!Session ||
        (MO_ALICE_DISPATCH_SEND_ONLY != Mode &&
        MO_ALICE_DISPATCH_SEND_RECEIVE != Mode))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    if (Session->Failure)
    {
        return Session->Failure;
    }
    MO_RESULT Result = MoAliceInternalSend(Session);
    if (!Result && MO_ALICE_DISPATCH_SEND_RECEIVE == Mode)
    {
        Result = MoAliceInternalReceive(Session);
    }
    if (Result && MO_RESULT_ERROR_PENDING != Result)
    {
        Session->Failure = Result;
    }
    return Result;
}

MO_EXTERN_C MO_ALICE_CAPABILITIES MOAPI MoAliceGetCapabilities(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session)
{
    MO_ALICE_CAPABILITIES Capabilities = { 0 };
    if (!Session || Session->Failure)
    {
        return Capabilities;
    }
    if (Session->SendCount > Session->SendPosition)
    {
        Capabilities.Flags = MO_ALICE_CAPABILITY_WANTS_WRITE;
    }
    if (MO_ALICE_INTERNAL_PHASE_READY == Session->Phase)
    {
        MO_UINT16 Flags = Capabilities.Flags | MO_ALICE_CAPABILITY_READY;
        Flags |= (Session->AudioChannel &&
            MO_ALICE_INTERNAL_AUDIO_AVAILABLE == Session->AudioStage)
            ? MO_ALICE_CAPABILITY_AUDIO : 0;
        Flags |= (Session->Flags & MO_ALICE_INTERNAL_SESSION_BEEP)
            ? MO_ALICE_CAPABILITY_BEEP : 0;
        Flags |= (Session->Flags & MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE)
            ? MO_ALICE_CAPABILITY_POINTER_SHAPE : 0;
        Flags |= Session->ClipboardChannel ? MO_ALICE_CAPABILITY_CLIPBOARD : 0;
        Capabilities.Flags = Flags;
        Capabilities.Size = Session->Size;
        Capabilities.BitsPerPixel = Session->BitsPerPixel;
    }
    return Capabilities;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_BOOL Filled,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if (!MoAliceInternalValidRectangle(Rectangle) ||
        (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    MO_ALICE_RECTANGLE Visible = *Rectangle;
    if (!MoAliceInternalIntersect(&Visible, &Bounds))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    MO_ALICE_RECTANGLE Edges[4] = { 0 };
    MO_UINT16 Count = 0;
    if (Filled)
    {
        Edges[Count++] = Visible;
    }
    else
    {
        MO_INT16 Right = (MO_INT16)(Visible.Position.X + Visible.Size.Width);
        MO_INT16 Bottom = (MO_INT16)(Visible.Position.Y + Visible.Size.Height);
        MO_INT32 OriginalRight =
            (MO_INT32)Rectangle->Position.X + Rectangle->Size.Width;
        MO_INT32 OriginalBottom =
            (MO_INT32)Rectangle->Position.Y + Rectangle->Size.Height;
        if (Visible.Position.Y == Rectangle->Position.Y)
        {
            Edges[Count] = Visible;
            Edges[Count++].Size.Height = 1;
        }
        if (Rectangle->Size.Height > 1 && Bottom == OriginalBottom)
        {
            Edges[Count] = Visible;
            Edges[Count].Position.Y = (MO_INT16)(Bottom - 1);
            Edges[Count++].Size.Height = 1;
        }
        MO_INT16 Top = (MO_INT16)MO_MAX(
            Visible.Position.Y,
            Rectangle->Position.Y + 1);
        Bottom = (MO_INT16)MO_MIN(Bottom, OriginalBottom - 1);
        if (Top < Bottom)
        {
            MO_ALICE_RECTANGLE Side = Visible;
            Side.Position.Y = Top;
            Side.Size.Height = (MO_INT16)(Bottom - Top);
            Side.Size.Width = 1;
            if (Visible.Position.X == Rectangle->Position.X)
            {
                Edges[Count++] = Side;
            }
            if (Rectangle->Size.Width > 1 && Right == OriginalRight)
            {
                Side.Position.X = (MO_INT16)(Right - 1);
                Edges[Count++] = Side;
            }
        }
    }
    if (!Count)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 14U * Count, Count, &Data);
    if (!Result)
    {
        for (MO_UINT16 Index = 0; Index < Count; ++Index)
        {
            MoAliceInternalOpaqueRectangle(
                Session,
                Data + 14U * Index,
                &Edges[Index],
                Color);
        }
    }
    return Result;
}

// [MS-RDPEGDI]
// - 2.2.2.2.1.1.2.1 DstBlt (DSTBLT_ORDER)
// - 2.2.2.2.1.1.1.7 Ternary Raster Operation Index (ROP3_OPERATION_INDEX)
MO_EXTERN_C MO_RESULT MOAPI MoAliceOperateRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Operation,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if (!MoAliceInternalValidRectangle(Rectangle) ||
        (Clip && !MoAliceInternalValidRectangle(Clip)) ||
        (MO_ALICE_DESTINATION_BLACK != Operation &&
        MO_ALICE_DESTINATION_INVERT != Operation &&
        MO_ALICE_DESTINATION_UNCHANGED != Operation &&
        MO_ALICE_DESTINATION_WHITE != Operation))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Area = *Rectangle;
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    if (MO_ALICE_DESTINATION_UNCHANGED == Operation ||
        !MoAliceInternalIntersect(&Area, &Bounds))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 12, 1, &Data);
    if (Result)
    {
        return Result;
    }
    Data[0] = TS_STANDARD | TS_TYPE_CHANGE;
    Data[1] = TS_ENC_DSTBLT_ORDER;
    Data[2] = 0x1F; // fieldFlags (5 fields)
    MoAliceInternalOrderRectangle(Data + 3, &Area);
    Data[11] = (MO_UINT8)Operation;
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEGDI] 2.2.2.2.1.1.2.3 PatBlt (PATBLT_ORDER)
MO_EXTERN_C MO_RESULT MOAPI MoAliceFillPatternRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Foreground,
    _Mo_In_ MO_UINT32 Background,
    _Mo_In_ MO_CONST MO_UINT8* Rows,
    _Mo_In_ MO_GRAPHICS_POINT Origin,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if (!MoAliceInternalValidRectangle(Rectangle) ||
        !Rows || (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Area = *Rectangle;
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    if (!MoAliceInternalIntersect(&Area, &Bounds))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 30, 1, &Data);
    if (Result)
    {
        return Result;
    }
    Data[0] = TS_STANDARD | TS_TYPE_CHANGE;
    Data[1] = TS_ENC_PATBLT_ORDER;
    MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0x0FFF); // 12 fields
    MoAliceInternalOrderRectangle(Data + 4, &Area);
    Data[12] = ROP3_PATCOPY;
    MoAliceInternalOrderColor(Data + 13, Background, Session->BitsPerPixel);
    MoAliceInternalOrderColor(Data + 16, Foreground, Session->BitsPerPixel);
    Data[19] = (MO_UINT8)Origin.X;
    Data[20] = (MO_UINT8)Origin.Y;
    Data[21] = BS_PATTERN;
    for (MO_UINT16 Index = 0; Index < 8; ++Index)
    {
        Data[22 + Index] = (MO_UINT8)~Rows[7 - Index];
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEGDI] 2.2.2.2.1.1.2.7 ScrBlt (SCRBLT_ORDER)
MO_EXTERN_C MO_RESULT MOAPI MoAliceCopyRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_CONST MO_GRAPHICS_POINT* Source,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if (!MoAliceInternalValidRectangle(Rectangle) ||
        !Source || (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_GRAPHICS_POINT Position = Rectangle->Position;
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    MO_INT32 Left = MO_MAX(0, (MO_INT32)Bounds.Position.X - Position.X);
    MO_INT32 Top = MO_MAX(0, (MO_INT32)Bounds.Position.Y - Position.Y);
    MO_INT32 Right = MO_MIN(
        Rectangle->Size.Width,
        (MO_INT32)Bounds.Position.X + Bounds.Size.Width - Position.X);
    MO_INT32 Bottom = MO_MIN(
        Rectangle->Size.Height,
        (MO_INT32)Bounds.Position.Y + Bounds.Size.Height - Position.Y);
    Left = MO_MAX(Left, -(MO_INT32)Source->X);
    Top = MO_MAX(Top, -(MO_INT32)Source->Y);
    Right = MO_MIN(Right, (MO_INT32)Session->Size.Width - Source->X);
    Bottom = MO_MIN(Bottom, (MO_INT32)Session->Size.Height - Source->Y);
    if (Left >= Right || Top >= Bottom)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    MO_ALICE_RECTANGLE Area = { 0 };
    Area.Position.X = (MO_INT16)(Position.X + Left);
    Area.Position.Y = (MO_INT16)(Position.Y + Top);
    Area.Size.Width = (MO_INT16)(Right - Left);
    Area.Size.Height = (MO_INT16)(Bottom - Top);
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 16, 1, &Data);
    if (Result)
    {
        return Result;
    }
    Data[0] = TS_STANDARD | TS_TYPE_CHANGE;
    Data[1] = TS_ENC_SCRBLT_ORDER;
    Data[2] = 0x7F; // fieldFlags (7 fields)
    MoAliceInternalOrderRectangle(Data + 3, &Area);
    Data[11] = ROP3_SRCCOPY;
    MO_UINT16 SourceX = (MO_UINT16)(Source->X + Left);
    MO_UINT16 SourceY = (MO_UINT16)(Source->Y + Top);
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, SourceX);
    MoMileFixedIntegerWriteLittleEndian16(Data + 14, SourceY);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEGDI]
// - 2.2.2.2.1.1.2.11 LineTo (LINETO_ORDER)
// - 2.2.2.2.1.1.2.18 Polyline (POLYLINE_ORDER)
// - 2.2.2.2.1.1.1.2 One-Byte Header Variable Field (VARIABLE1_FIELD)
// - 2.2.2.2.1.1.1.6 Binary Raster Operation (ROP2_OPERATION)
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawPolyline(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONST MO_GRAPHICS_POINT* Points,
    _Mo_In_ MO_UINTN Count,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_BOOL Closed,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if ((!Points && Count) ||
        Count > (Closed ? 255U : 256U) ||
        (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    if (Count < 2 || !Bounds.Size.Width || !Bounds.Size.Height)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Data = MO_NULL;
    if (2 == Count && !Closed)
    {
        MO_GRAPHICS_POINT First = Points[0];
        MO_GRAPHICS_POINT Second = Points[1];
        if (First.X == Second.X && First.Y == Second.Y)
        {
            return MO_RESULT_SUCCESS_OK;
        }
        Result = MoAliceInternalReserveOrders(Session, 32, 1, &Data);
        if (Result)
        {
            return Result;
        }
        MoAliceInternalMemoryFill(Data, 0, 32);
        Data[0] = TS_STANDARD | TS_BOUNDS | TS_TYPE_CHANGE;
        Data[1] = TS_ENC_LINETO_ORDER;
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0x03FF); // 10 fields
        MoAliceInternalOrderBounds(Data + 4, &Bounds);
        MoMileFixedIntegerWriteLittleEndian16(Data + 13, TRANSPARENT);
        MoMileFixedIntegerWriteLittleEndian16(Data + 15, (MO_UINT16)First.X);
        MoMileFixedIntegerWriteLittleEndian16(Data + 17, (MO_UINT16)First.Y);
        MoMileFixedIntegerWriteLittleEndian16(Data + 19, (MO_UINT16)Second.X);
        MoMileFixedIntegerWriteLittleEndian16(Data + 21, (MO_UINT16)Second.Y);
        Data[26] = R2_COPYPEN;
        Data[28] = 0x01; // PenWidth = 1
        MoAliceInternalOrderColor(Data + 29, Color, Session->BitsPerPixel);
        return MO_RESULT_SUCCESS_OK;
    }
    MO_UINT16 PointCount = (MO_UINT16)Count;
    MO_UINT16 Deltas = (MO_UINT16)(PointCount - 1 + (0 != Closed));
    MO_UINT16 Masks = (MO_UINT16)((Deltas + 3) / 4);
    MO_UINT16 DataSize = Masks;
    for (MO_UINT16 Index = 0; Index < Deltas; ++Index)
    {
        MO_UINT16 Next = (MO_UINT16)((Index + 1) % PointCount);
        MO_INT32 DeltaX = (MO_INT32)Points[Next].X - Points[Index].X;
        MO_INT32 DeltaY = (MO_INT32)Points[Next].Y - Points[Index].Y;
        if (DeltaX < -16384 || DeltaX > 16383 ||
            DeltaY < -16384 || DeltaY > 16383)
        {
            return MO_RESULT_ERROR_OUT_OF_BOUNDS;
        }
        DataSize = (MO_UINT16)(
            DataSize +
            MoAliceInternalDeltaSize(DeltaX) +
            MoAliceInternalDeltaSize(DeltaY));
    }
    if (DataSize > 136)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    Result = MoAliceInternalReserveOrders(Session, 22U + DataSize, 1, &Data);
    if (Result)
    {
        return Result;
    }
    Data[0] = TS_STANDARD | TS_BOUNDS | TS_TYPE_CHANGE;
    Data[1] = TS_ENC_POLYLINE_ORDER;
    Data[2] = 0x77; // fieldFlags (excludes BrushCacheEntry)
    MoAliceInternalOrderBounds(Data + 3, &Bounds);
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, (MO_UINT16)Points[0].X);
    MoMileFixedIntegerWriteLittleEndian16(Data + 14, (MO_UINT16)Points[0].Y);
    Data[16] = R2_COPYPEN;
    MoAliceInternalOrderColor(Data + 17, Color, Session->BitsPerPixel);
    Data[20] = (MO_UINT8)Deltas;
    Data[21] = (MO_UINT8)DataSize;
    MoAliceInternalMemoryFill(Data + 22, 0, Masks);
    PMO_UINT8 Cursor = Data + 22 + Masks;
    for (MO_UINT16 Index = 0; Index < Deltas; ++Index)
    {
        MO_UINT16 Next = (MO_UINT16)((Index + 1) % PointCount);
        MO_INT32 DeltaX = (MO_INT32)Points[Next].X - Points[Index].X;
        MO_INT32 DeltaY = (MO_INT32)Points[Next].Y - Points[Index].Y;
        if (!DeltaX)
        {
            Data[22 + Index / 4] |= (MO_UINT8)(0x80 >> (2 * (Index % 4)));
        }
        if (!DeltaY)
        {
            Data[22 + Index / 4] |= (MO_UINT8)(0x40 >> (2 * (Index % 4)));
        }
        Cursor = MoAliceInternalWriteDelta(Cursor, DeltaX);
        Cursor = MoAliceInternalWriteDelta(Cursor, DeltaY);
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR]
// - 2.2.9.1.1.3.1.2.1 Bitmap Update Data (TS_UPDATE_BITMAP_DATA)
// - 2.2.9.1.1.3.1.2.2 Bitmap Data (TS_BITMAP_DATA)
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawBitmap(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_Opt_ MO_CONST MO_UINT8* Pixels,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride)
{
    if (!MoAliceInternalValidRectangle(Rectangle))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_INT16 Left = Rectangle->Position.X;
    MO_INT16 Top = Rectangle->Position.Y;
    MO_INT16 Width = Rectangle->Size.Width;
    MO_INT16 Height = Rectangle->Size.Height;
    if (!Width || !Height)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (Left < 0 || Top < 0 ||
        Left + Width > Session->Size.Width ||
        Top + Height > Session->Size.Height ||
        !Pixels || !MoAliceInternalPixelSpan(Rectangle->Size, 3, Size, Stride))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_INT32 PaddedWidth = MO_GET_ALIGNED_SIZE((MO_INT32)Width, 4);
    MO_UINT32 Bytes = Session->BitsPerPixel / 8U;
    MO_UINT32 Raster = (MO_UINT32)PaddedWidth * (MO_UINT32)Height * Bytes;
    if (Raster > MO_ALICE_INTERNAL_MCS_MAXIMUM - 40)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, 55U + Raster);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(
        Session,
        PDUTYPE2_UPDATE,
        22U + Raster);
    MoMileFixedIntegerWriteLittleEndian16(Data, UPDATETYPE_BITMAP);
    MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1); // numberRectangles
    MoMileFixedIntegerWriteLittleEndian16(Data + 4, (MO_UINT16)Left);
    MoMileFixedIntegerWriteLittleEndian16(Data + 6, (MO_UINT16)Top);
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 8,
        (MO_UINT16)(Left + Width - 1));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 10,
        (MO_UINT16)(Top + Height - 1));
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, (MO_UINT16)PaddedWidth);
    MoMileFixedIntegerWriteLittleEndian16(Data + 14, (MO_UINT16)Height);
    MoMileFixedIntegerWriteLittleEndian16(Data + 16, Session->BitsPerPixel);
    MoMileFixedIntegerWriteLittleEndian16(Data + 18, 0); // uncompressed
    MoMileFixedIntegerWriteLittleEndian16(Data + 20, (MO_UINT16)Raster);
    Data += 22;
    MoAliceInternalMemoryFill(Data, 0, Raster);
    MO_UINT32 RowStride = (MO_UINT32)PaddedWidth * Bytes;
    for (MO_INT16 Row = Height; Row; --Row, Data += RowStride)
    {
        MO_CONST MO_UINT8* Source = Pixels + (MO_UINTN)(Row - 1) * Stride;
        if (3 == Bytes)
        {
            MoAliceInternalMemoryCopy(Data, Source, (MO_UINTN)Width * 3);
            continue;
        }
        for (MO_INT16 Column = 0; Column < Width; ++Column)
        {
            MO_CONST MO_UINT8* Pixel = Source + 3 * Column;
            MO_UINT32 Color =
                Pixel[0] |
                ((MO_UINT32)Pixel[1] << 8) |
                ((MO_UINT32)Pixel[2] << 16);
            MO_UINT16 Value = MoAliceInternalColorValue(
                Color,
                Session->BitsPerPixel);
            Data[(MO_UINT32)Column * Bytes] = (MO_UINT8)Value;
            if (2 == Bytes)
            {
                Data[(MO_UINT32)Column * 2 + 1] = (MO_UINT8)(Value >> 8);
            }
        }
    }
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawText(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_GRAPHICS_BITMAP_FONT* Font,
    _Mo_In_ MO_GRAPHICS_POINT Position,
    _Mo_In_Opt_ MO_CONSTANT_WIDE_STRING Text,
    _Mo_In_ MO_UINTN Count,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_UINT16 Scale,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip,
    _Mo_InOut_ PMO_ALICE_TEXT_CURSOR Cursor)
{
    if (!Font || Font->Size.Width <= 0 || Font->Size.Height <= 0 ||
        !Font->Query || !Scale || !Cursor ||
        (!Text && Count) || Cursor->Index > Count ||
        Cursor->Position.X < 0 || Cursor->Position.Y < 0 ||
        Cursor->Position.X >= Font->Size.Width ||
        Cursor->Position.Y >= Font->Size.Height ||
        (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_UINT32 CellWidth = (MO_UINT32)Font->Size.Width * Scale;
    MO_UINT32 LineWidth = 0;
    if (Count > MO_UINT32_MAX ||
        !MoMileFixedIntegerCheckedMultiplication32(
            &LineWidth,
            MO_FALSE,
            CellWidth,
            (MO_UINT32)Count))
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    MO_INT16 ClipRight = (MO_INT16)(Bounds.Position.X + Bounds.Size.Width);
    MO_INT16 ClipBottom = (MO_INT16)(Bounds.Position.Y + Bounds.Size.Height);
    MO_UINT16 Budget = 4096;
    MO_UINT32 Stride = ((MO_UINT32)Font->Size.Width + 7) / 8;
#if MO_UINTN_WIDTH < 32
    if (Stride * (MO_UINT32)Font->Size.Height > MO_UINTN_MAX)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
#endif
    while (Cursor->Index < Count && Budget)
    {
        MO_UINT32 Offset = (MO_UINT32)Cursor->Index * CellWidth;
        MO_INT32 Left = Position.X + (MO_INT32)MO_MIN(Offset, MO_UINT16_MAX);
        MO_INT32 Right = Left + (MO_INT32)CellWidth;
        MO_INT32 Bottom = Position.Y + (MO_INT32)Font->Size.Height * Scale;
        if (!Bounds.Size.Width || !Bounds.Size.Height ||
            Left >= ClipRight || Position.Y >= ClipBottom ||
            Right <= Bounds.Position.X || Bottom <= Bounds.Position.Y)
        {
            --Budget;
            ++Cursor->Index;
            Cursor->Position.X = 0;
            Cursor->Position.Y = 0;
            continue;
        }
        --Budget;
        MO_CONST MO_UINT8* Glyph = Font->Query(Text[Cursor->Index]);
        if (!Glyph && '?' != Text[Cursor->Index])
        {
            if (!Budget)
            {
                return MO_RESULT_SUCCESS_OK;
            }
            --Budget;
            Glyph = Font->Query('?');
        }
        if (!Glyph)
        {
            ++Cursor->Index;
            Cursor->Position.X = 0;
            Cursor->Position.Y = 0;
            continue;
        }
        while (Cursor->Position.Y < Font->Size.Height && Budget)
        {
            MO_INT16 Row = Cursor->Position.Y;
            MO_INT16 Column = Cursor->Position.X;
            MO_INT16 End = Column;
            MO_BOOL Foreground = MO_FALSE;
            while (End < Font->Size.Width && Budget)
            {
                --Budget;
                if (!(Glyph[(MO_UINT32)Row * Stride + (MO_UINT32)End / 8] &
                    (0x80 >> (End % 8))))
                {
                    if (End == Column)
                    {
                        ++End;
                    }
                    break;
                }
                Foreground = MO_TRUE;
                ++End;
            }
            if (Foreground)
            {
                MO_INT32 Top = Position.Y + (MO_INT32)Row * Scale;
                Bottom = MO_MIN(Top + Scale, ClipBottom);
                Top = MO_MAX(Top, Bounds.Position.Y);
                Right = MO_MIN(Left + (MO_INT32)End * Scale, ClipRight);
                MO_INT32 Start = MO_MAX(
                    Left + (MO_INT32)Column * Scale,
                    Bounds.Position.X);
                if (Start < Right && Top < Bottom)
                {
                    MO_ALICE_RECTANGLE Run = { 0 };
                    Run.Position.X = (MO_INT16)Start;
                    Run.Position.Y = (MO_INT16)Top;
                    Run.Size.Width = (MO_INT16)(Right - Start);
                    Run.Size.Height = (MO_INT16)(Bottom - Top);
                    PMO_UINT8 Data = MO_NULL;
                    Result = MoAliceInternalReserveOrders(
                        Session,
                        14,
                        1,
                        &Data);
                    if (Result)
                    {
                        return Result;
                    }
                    MoAliceInternalOpaqueRectangle(Session, Data, &Run, Color);
                }
            }
            Cursor->Position.X = End;
            if (End == Font->Size.Width)
            {
                Cursor->Position.X = 0;
                ++Cursor->Position.Y;
            }
        }
        if (Cursor->Position.Y == Font->Size.Height)
        {
            Cursor->Position.X = 0;
            Cursor->Position.Y = 0;
            ++Cursor->Index;
        }
    }
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPBCGR] 2.2.9.1.1.4.3 System Pointer Update (TS_SYSTEMPOINTERATTRIBUTE)
MO_EXTERN_C MO_RESULT MOAPI MoAliceSetSystemPointer(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Pointer)
{
    if (MO_ALICE_POINTER_DEFAULT != Pointer &&
        MO_ALICE_POINTER_HIDDEN != Pointer)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    return Result
        ? Result
        : MoAliceInternalSendControl(
            Session,
            PDUTYPE2_POINTER,
            (MO_ALICE_POINTER_DEFAULT == Pointer)
                ? SYSPTR_DEFAULT
                : SYSPTR_NULL);
}

// [MS-RDPBCGR]
// - 2.2.9.1.1.4 Server Pointer Update PDU (TS_POINTER_PDU)
// - 2.2.9.1.1.4.4 Color Pointer Update (TS_COLORPOINTERATTRIBUTE)
MO_EXTERN_C MO_RESULT MOAPI MoAliceSetPointerShape(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_GRAPHICS_SIZE Dimensions,
    _Mo_In_ MO_GRAPHICS_POINT Hotspot,
    _Mo_In_ MO_CONST MO_UINT8* Pixels,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride)
{
    MO_INT16 Width = Dimensions.Width;
    MO_INT16 Height = Dimensions.Height;
    if (!Pixels || Width > 32 || Height > 32 ||
        Hotspot.X < 0 || Hotspot.Y < 0 ||
        Hotspot.X >= Width || Hotspot.Y >= Height ||
        !MoAliceInternalPixelSpan(Dimensions, 4, Size, Stride))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE))
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    MO_INT16 XorStride = (MO_INT16)MO_GET_ALIGNED_SIZE(Width * 3, 2);
    MO_INT16 AndStride = (MO_INT16)(MO_GET_ALIGNED_SIZE(Width, 16) / 8);
    MO_UINTN Length = 19U + (MO_UINTN)(Height * (XorStride + AndStride));
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, 33 + Length);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(
        Session,
        PDUTYPE2_POINTER,
        Length);
    MoAliceInternalMemoryFill(Data, 0, Length);
    MoMileFixedIntegerWriteLittleEndian16(Data, TS_PTRMSGTYPE_COLOR);
    MoMileFixedIntegerWriteLittleEndian16(Data + 6, (MO_UINT16)Hotspot.X);
    MoMileFixedIntegerWriteLittleEndian16(Data + 8, (MO_UINT16)Hotspot.Y);
    MoMileFixedIntegerWriteLittleEndian16(Data + 10, (MO_UINT16)Width);
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, (MO_UINT16)Height);
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 14,
        (MO_UINT16)(AndStride * Height));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 16,
        (MO_UINT16)(XorStride * Height));
    PMO_UINT8 Xor = Data + 18;
    PMO_UINT8 And = Xor + XorStride * Height;
    for (MO_INT16 Row = 0; Row < Height; ++Row)
    {
        MO_CONST MO_UINT8* Source =
            Pixels + (MO_UINTN)(Height - 1 - Row) * Stride;
        MoAliceInternalMemoryFill(
            And + Row * AndStride,
            0xFF,
            (MO_UINTN)AndStride);
        for (MO_INT16 Column = 0; Column < Width; ++Column)
        {
            if (Source[4 * Column + 3])
            {
                MoAliceInternalMemoryCopy(
                    Xor + Row * XorStride + Column * 3,
                    Source + Column * 4,
                    3);
                And[Row * AndStride + Column / 8] &=
                    (MO_UINT8)~(0x80 >> (Column % 8));
            }
        }
    }
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceWriteClipboard(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONSTANT_WIDE_STRING Text,
    _Mo_In_ MO_UINTN Count)
{
    if (!Text && Count)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!Session->ClipboardChannel)
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    MO_UINTN Total = 0;
    MO_UINTN Required = 0;
    if (!MoAliceInternalClipboardSize(Count, &Total, &Required) ||
        Required > Session->Configuration.SendCapacity)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    Result = MoAliceInternalSendClipboard(
        Session,
        CB_FORMAT_LIST,
        0,
        CF_UNICODETEXT,
        Text ? 36U : 0U);
    if (!Result)
    {
        Session->ClipboardText = Text;
        Session->ClipboardCount = Count;
        Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL;
        if (Text)
        {
            Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL;
        }
    }
    return Result;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceRequestClipboardText(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 MaximumBytes)
{
    if (!MaximumBytes)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!Session->ClipboardChannel ||
        !(Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED))
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    if (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    Result = MoAliceInternalSendClipboard(
        Session,
        CB_FORMAT_DATA_REQUEST,
        0,
        CF_UNICODETEXT,
        4);
    if (!Result)
    {
        Session->ClipboardLimit = MaximumBytes;
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING;
    }
    return Result;
}

// [MS-RDPBCGR] 2.2.9.1.1.5.1 Play Sound PDU Data (TS_PLAY_SOUND_PDU_DATA)
MO_EXTERN_C MO_RESULT MOAPI MoAliceBeep(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT16 Frequency,
    _Mo_In_ MO_UINT16 Milliseconds)
{
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_BEEP))
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, 41);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(Session, PDUTYPE2_PLAY_SOUND, 8);
    MoMileFixedIntegerWriteLittleEndian32(Data, Milliseconds);
    MoMileFixedIntegerWriteLittleEndian32(Data + 4, Frequency);
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEA]
// - 2.2.3.3 WaveInfo PDU (SNDWAVINFO)
// - 2.2.3.4 Wave PDU (SNDWAV)
MO_EXTERN_C MO_RESULT MOAPI MoAliceWriteAudio(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 SamplesPerSecond,
    _Mo_In_ MO_UINT16 Channels,
    _Mo_In_ MO_UINT16 BitsPerSample,
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_InOut_ PMO_UINT32 Phase,
    _Mo_In_ MO_BOOL Final,
    _Mo_In_ MO_UINT16 Timestamp,
    _Mo_Out_ PMO_UINTN Accepted)
{
    if (Accepted)
    {
        *Accepted = 0;
    }
    if (!Data || !Phase || !Accepted || !Length ||
        !SamplesPerSecond || SamplesPerSecond > 192000 ||
        (1 != Channels && 2 != Channels) ||
        (8 != BitsPerSample && 16 != BitsPerSample) ||
        *Phase >= 44100)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_UINTN FrameBytes = (MO_UINTN)(Channels * (BitsPerSample / 8));
    MO_BOOL Direct =
        44100 == SamplesPerSecond && 2 == Channels && 16 == BitsPerSample;
    if (Length % FrameBytes || (Direct && *Phase))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!Session->AudioChannel ||
        MO_ALICE_INTERNAL_AUDIO_AVAILABLE != Session->AudioStage)
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    MO_UINTN Frames = Length / FrameBytes;
    MO_UINT32 Position = *Phase;
    MO_UINT32 Probe = 0;
    MO_BOOL End = MO_FALSE;
    while (Probe < 401)
    {
        MO_UINT32 Right = Position + SamplesPerSecond;
        if ((Right + 44099) / 44100 > Frames)
        {
            if (!Final)
            {
                break;
            }
            Right = (MO_UINT32)(Frames * 44100);
        }
        if (Right <= Position)
        {
            End = MO_TRUE;
            break;
        }
        ++Probe;
        Position = Right;
        if (Position / 44100 == Frames && !(Position % 44100))
        {
            End = MO_TRUE;
            break;
        }
    }
    if (Probe < 2)
    {
        return Final
            ? MO_RESULT_ERROR_INVALID_PARAMETER : MO_RESULT_ERROR_PENDING;
    }
    MO_UINT32 Count = (401 == Probe) ? ((Final && End) ? 399U : 400U) : Probe;
    if (Session->AudioOutstanding >= Session->Configuration.AudioWindow)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    MO_UINTN Bytes = (MO_UINTN)Count * 4;
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, Bytes + 62);
    if (Result)
    {
        return Result;
    }

    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Header = MoAliceInternalBeginChannel(
        Session,
        16,
        CHANNEL_FLAG_FIRST | CHANNEL_FLAG_LAST,
        16);
    MoAliceInternalMemoryFill(Header, 0, 12);
    Header[0] = SNDC_WAVE;
    MoMileFixedIntegerWriteLittleEndian16(Header + 2, (MO_UINT16)(Bytes + 8));
    MoMileFixedIntegerWriteLittleEndian16(Header + 4, Timestamp);
    MoMileFixedIntegerWriteLittleEndian16(Header + 6, Session->AudioFormat);
    Header[8] = Session->AudioNext;
    PMO_UINT8 Wave = MO_NULL;
    Position = *Phase;
    for (MO_UINT32 Index = 0; Index < Count; ++Index)
    {
        MO_UINT32 Right = Position + SamplesPerSecond;
        if ((Right + 44099) / 44100 > Frames)
        {
            Right = (MO_UINT32)(Frames * 44100);
        }
        PMO_UINT8 Output = Index ? (Wave + 4U * Index) : (Header + 12);
        if (Direct)
        {
            MoAliceInternalMemoryCopy(Output, Data + Index * 4, 4);
        }
        else
        {
            MO_UINTN First = Position / 44100;
            MO_BOOL Single = First == (Right - 1) / 44100;
            for (MO_UINTN Channel = 0; Channel < 2; ++Channel)
            {
                MO_INT32 Value = 0;
                if (Single)
                {
                    Value = MoAliceInternalSample(
                        Data,
                        First,
                        Channels,
                        BitsPerSample,
                        Channel);
                }
                else
                {
                    MO_INT64 Sum = 0;
                    MO_UINT32 Left = Position;
                    while (Left < Right)
                    {
                        MO_UINTN Frame = Left / 44100;
                        MO_UINT32 Next = MO_MIN(
                            (MO_UINT32)((Frame + 1) * 44100),
                            Right);
                        Sum += (MO_INT64)MoAliceInternalSample(
                            Data,
                            Frame,
                            Channels,
                            BitsPerSample,
                            Channel) * (MO_INT64)(Next - Left);
                        Left = Next;
                    }
                    Value = (MO_INT32)(Sum / (Right - Position));
                }
                MoMileFixedIntegerWriteLittleEndian16(
                    Output + 2 * Channel,
                    (MO_UINT16)Value);
            }
        }
        if (!Index)
        {
            MoAliceInternalFinishMcs(Session, Start, Session->AudioChannel);
            Start = Session->SendCount;
            Wave = MoAliceInternalBeginChannel(
                Session,
                (MO_UINT32)Bytes,
                CHANNEL_FLAG_FIRST | CHANNEL_FLAG_LAST,
                Bytes);
            MoAliceInternalMemoryFill(Wave, 0, 4);
        }
        Position = Right;
    }
    MoAliceInternalFinishMcs(Session, Start, Session->AudioChannel);

    *Accepted = (Position / 44100) * FrameBytes;
    *Phase = Position % 44100;
    ++Session->AudioNext;
    ++Session->AudioOutstanding;
    Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_OPEN;
    return MO_RESULT_SUCCESS_OK;
}

// [MS-RDPEA] 2.2.3.9 Close PDU (SNDCLOSE)
MO_EXTERN_C MO_RESULT MOAPI MoAliceCloseAudio(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    if (!Session->AudioChannel ||
        MO_ALICE_INTERNAL_AUDIO_AVAILABLE != Session->AudioStage)
    {
        return MO_RESULT_ERROR_NOT_IMPLEMENTED;
    }
    if (Session->AudioOutstanding)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_OPEN))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    Result = MoAliceInternalSendAudioControl(Session, SNDC_CLOSE);
    if (!Result)
    {
        Session->Flags &= (MO_UINT16)~MO_ALICE_INTERNAL_SESSION_AUDIO_OPEN;
    }
    return Result;
}
