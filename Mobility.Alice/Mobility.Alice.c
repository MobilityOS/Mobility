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

// Microsoft wire definitions:
// https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/
// https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/
// https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpeclip/
// https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpea/
// Unused received values are not required to match generated output.

// Local connection phases; these are not wire PDU identifiers.
#define MO_ALICE_INTERNAL_PHASE_CONNECTION 0
#define MO_ALICE_INTERNAL_PHASE_CONNECT 1
#define MO_ALICE_INTERNAL_PHASE_ATTACH 2
#define MO_ALICE_INTERNAL_PHASE_INFORMATION 3
#define MO_ALICE_INTERNAL_PHASE_CONFIRM 4
#define MO_ALICE_INTERNAL_PHASE_FINALIZE 5
#define MO_ALICE_INTERNAL_PHASE_READY 6

// MCS global channel and maximum supported PER userData length.
#define MO_ALICE_INTERNAL_MCS_GLOBAL 1003
#define MO_ALICE_INTERNAL_MCS_MAXIMUM 16383

// CHANNEL_PDU_HEADER.flags, not Share Data compression flags.
#define MO_ALICE_INTERNAL_CHANNEL_COMPRESSED 0x200000

// TS_SHAREDATAHEADER.pduType2.
#define MO_ALICE_INTERNAL_DATA_UPDATE 2
#define MO_ALICE_INTERNAL_DATA_CONTROL 20
#define MO_ALICE_INTERNAL_DATA_POINTER 27
#define MO_ALICE_INTERNAL_DATA_INPUT 28
#define MO_ALICE_INTERNAL_DATA_SYNCHRONIZE 31
#define MO_ALICE_INTERNAL_DATA_REFRESH 33
#define MO_ALICE_INTERNAL_DATA_SOUND 34
#define MO_ALICE_INTERNAL_DATA_SHUTDOWN 36
#define MO_ALICE_INTERNAL_DATA_DENIED 37
#define MO_ALICE_INTERNAL_DATA_FONT_LIST 39
#define MO_ALICE_INTERNAL_DATA_FONT_MAP 40

// CLIPRDR_HEADER.msgType.
#define MO_ALICE_INTERNAL_CLIP_MONITOR 1
#define MO_ALICE_INTERNAL_CLIP_LIST 2
#define MO_ALICE_INTERNAL_CLIP_LIST_RESPONSE 3
#define MO_ALICE_INTERNAL_CLIP_REQUEST 4
#define MO_ALICE_INTERNAL_CLIP_RESPONSE 5
#define MO_ALICE_INTERNAL_CLIP_CAPABILITIES 7

// SNDPROLOG.msgType.
#define MO_ALICE_INTERNAL_SOUND_CLOSE 1
#define MO_ALICE_INTERNAL_SOUND_WAVE 2
#define MO_ALICE_INTERNAL_SOUND_CONFIRM 5
#define MO_ALICE_INTERNAL_SOUND_TRAINING 6
#define MO_ALICE_INTERNAL_SOUND_FORMATS 7

// Local audio negotiation state, independent of rdpsnd message types.
#define MO_ALICE_INTERNAL_AUDIO_UNAVAILABLE 0
#define MO_ALICE_INTERNAL_AUDIO_TRAINING 1
#define MO_ALICE_INTERNAL_AUDIO_AVAILABLE 2

// Private state bits, independent of the public capability snapshot.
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
    /**
     * @remarks Read/encoding failure is sticky; an exhausted view can
     *          still be valid.
     */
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
    /**
     * @note Explicit padding before the next 32-bit member.
     */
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
    /**
     * @note Explicit padding before the next 16-bit member.
     */
    MO_UINT8 Reserved2[1];
    MO_UINT16 Flags;
    MO_GRAPHICS_SIZE Size;
    MO_UINT16 BitsPerPixel;
    MO_UINT16 OrderCount;
    MO_UINT16 ClipboardChannel;
    MO_UINT16 AudioChannel;
    MO_UINT8 Phase;
    /**
     * @note Trailing padding: one byte on 32-bit, five on 64-bit targets.
     */
    MO_UINT8 Reserved3[1 + 4 * (MO_POINTER_SIZE == 8)];
} MO_ALICE_SESSION, *PMO_ALICE_SESSION;

MO_C_STATIC_ASSERT(
    sizeof(MO_ALICE_SESSION) <= sizeof(MO_ALICE_SESSION_STORAGE));

// Custom names bind directly at compile/link time; no session callback state.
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

// The pinned package has no byte-copy/fill routine. Copy requires disjoint
// ranges; Move also permits overlap. Fill writes bytes, not typed elements.
static MO_VOID MoAliceInternalMemoryCopy(
    _Mo_Out_ MO_POINTER Destination,
    _Mo_In_ MO_CONSTANT_POINTER Source,
    _Mo_In_ MO_UINTN Length)
{
#if defined(MO_ALICE_CUSTOM_MEMORY_COPY)
    MO_ALICE_CUSTOM_MEMORY_COPY(Destination, Source, Length);
#else
    PMO_UINT8 Output = ((PMO_UINT8)Destination);
    MO_CONST MO_UINT8* Input = ((MO_CONST MO_UINT8*)Source);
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
    PMO_UINT8 Output = ((PMO_UINT8)Destination);
    MO_CONST MO_UINT8* Input = ((MO_CONST MO_UINT8*)Source);
    // Compare address integers, not ordered pointers to unrelated objects.
    if (((MO_UINTN)Output) < ((MO_UINTN)Input))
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
    PMO_UINT8 Output = ((PMO_UINT8)Destination);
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
    MO_ALICE_INTERNAL_READER Reader = {0};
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

static MO_UINT16 MoAliceInternalReadPer(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader)
{
    MO_CONST MO_UINT8* First = MoAliceInternalTake(Reader, 1);
    if (!First)
    {
        return 0;
    }
    // PER lengths below 128 use one octet; 0x80..0xBF use two octets.
    if (*First < 128)
    {
        return *First;
    }
    if (*First >= 192) // 0xC0..0xFF: unsupported fragmented length form
    {
        Reader->Valid = MO_FALSE;
        return 0;
    }
    MO_CONST MO_UINT8* Second = MoAliceInternalTake(Reader, 1);
    return Second ? ((MO_UINT16)(((*First & 63) << 8) | *Second)) : 0;
}

static MO_ALICE_INTERNAL_READER MoAliceInternalReadBer(
    _Mo_InOut_ PMO_ALICE_INTERNAL_READER Reader,
    _Mo_In_ MO_UINT16 Tag)
{
    MO_ALICE_INTERNAL_READER Child = {0};
    MO_CONST MO_UINT8* Data = MoAliceInternalTake(Reader, (Tag > 255) ? 2 : 1);
    if (!Data ||
        ((Tag > 255)
            ? MoMileFixedIntegerReadBigEndian16(Data)
            : Data[0]) != Tag)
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
    if (Length & 128) // BER long-form length
    {
        MO_UINTN Width = Length & 127; // count of following length octets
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
            ? Data[0]
            : MoMileFixedIntegerReadBigEndian16(Data);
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
    MO_ALICE_EVENT Event = {0};
    Event.Type = Type;
    MoAliceInternalNotify(Session, &Event);
}

static MO_RESULT MoAliceInternalRequireReady(
    _Mo_In_Opt_ MO_ALICE_SESSION_HANDLE Session)
{
    return (Session &&
        !Session->Failure &&
        MO_ALICE_INTERNAL_PHASE_READY == Session->Phase)
        ? MO_RESULT_SUCCESS_OK
        : MO_RESULT_ERROR_ILLEGAL_METHOD_CALL;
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
        ? MO_RESULT_SUCCESS_OK
        : MO_RESULT_ERROR_PENDING;
}

// Reserve the long PER form while constructing, compact only owned TX bytes.
static MO_VOID MoAliceInternalFinishMcs(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINTN Start,
    _Mo_In_ MO_UINT16 Channel)
{
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Start;
    MO_UINTN Length = Session->SendCount - Start;
    MO_UINTN Payload = Length - 15;
    Data[0] = 3; // TPKT version
    Data[1] = 0; // TPKT reserved
    Data[4] = 2; // X.224 length indicator
    Data[5] = 0xF0; // X.224 Data TPDU
    Data[6] = 0x80; // X.224 EOT
    Data[7] = 0x68; // MCS sendDataIndication
    MoMileFixedIntegerWriteBigEndian16(Data + 8, 1); // initiator: 1002-1001
    MoMileFixedIntegerWriteBigEndian16(Data + 10, Channel); // channelId
    Data[12] = 0x70; // high priority, segmentation BEGIN | END
    if (Payload < 128)
    {
        MoAliceInternalMemoryMove(Data + 14, Data + 15, Payload);
        Data[13] = ((MO_UINT8)Payload); // userData length: short PER form
        --Length;
        --Session->SendCount;
    }
    else
    {
        // PER two-octet length determinant.
        MoMileFixedIntegerWriteBigEndian16(
            Data + 13,
            ((MO_UINT16)(Payload | 0x8000)));
    }
    // TPKT length includes its four-byte header and the compacted MCS PDU.
    MoMileFixedIntegerWriteBigEndian16(Data + 2, ((MO_UINT16)Length));
}

static MO_VOID MoAliceInternalShareHeader(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT16 Type)
{
    // totalLength includes this six-byte Share Control header.
    MoMileFixedIntegerWriteLittleEndian16(Data, ((MO_UINT16)Length));
    // pduType: Share Control version 1; Type occupies the low four bits.
    MoMileFixedIntegerWriteLittleEndian16(Data + 2, Type | 0x10);
    MoMileFixedIntegerWriteLittleEndian16(Data + 4, 1002); // pduSource
}

static MO_VOID MoAliceInternalDataHeader(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT8 Type)
{
    // pad1, compressedType and compressedLength remain zero (no compression).
    MoAliceInternalMemoryFill(Data, 0, 18);
    MoAliceInternalShareHeader(Data, Length, 7); // PDUTYPE_DATAPDU
    MoMileFixedIntegerWriteLittleEndian32(Data + 6, 0x103EA); // shareID
    Data[11] = 1; // STREAM_LOW
    // uncompressedLength excludes the six-byte Share Control header.
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, ((MO_UINT16)(Length - 6)));
    Data[14] = Type; // pduType2: Share Data message, not Share Control type
}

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
        MO_ALICE_INTERNAL_DATA_UPDATE);
    MoAliceInternalMemoryFill(Data + 33, 0, 8); // UPDATETYPE_ORDERS and padding
    // numberOrders in TS_UPDATE_ORDERS_PDU_DATA, after updateType and padA.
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
    MO_UINTN Length = (MO_ALICE_INTERNAL_DATA_DENIED == Type)
        ? 0
        : ((MO_ALICE_INTERNAL_DATA_SYNCHRONIZE == Type ||
            MO_ALICE_INTERNAL_DATA_UPDATE == Type)
            ? 4
            : 8);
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
    case MO_ALICE_INTERNAL_DATA_SYNCHRONIZE:
        MoMileFixedIntegerWriteLittleEndian16(Data, 1); // SYNCMSGTYPE_SYNC
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1002); // targetUser
        break;
    case MO_ALICE_INTERNAL_DATA_CONTROL:
        // action: CTRLACTION_COOPERATE or CTRLACTION_GRANTED_CONTROL.
        MoMileFixedIntegerWriteLittleEndian16(Data, ((MO_UINT16)Value));
        if (2 == Value) // CTRLACTION_GRANTED_CONTROL
        {
            MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1002); // grantId
            MoMileFixedIntegerWriteLittleEndian32(Data + 4, 1002); // controlId
        }
        break;
    case MO_ALICE_INTERNAL_DATA_FONT_MAP:
        // Empty map; mapFlags=FONTMAP_FIRST | FONTMAP_LAST.
        MoMileFixedIntegerWriteLittleEndian16(Data + 4, 3); // mapFlags
        MoMileFixedIntegerWriteLittleEndian16(Data + 6, 4); // entrySize
        break;
    case MO_ALICE_INTERNAL_DATA_UPDATE:
        // UPDATETYPE_SYNCHRONIZE, distinct from the Synchronize PDU above.
        MoMileFixedIntegerWriteLittleEndian16(Data, 3);
        break;
    case MO_ALICE_INTERNAL_DATA_POINTER:
        MoMileFixedIntegerWriteLittleEndian16(Data, 1); // TS_PTRMSGTYPE_SYSTEM
        // systemPointerType: SYSPTR_DEFAULT or SYSPTR_NULL.
        MoMileFixedIntegerWriteLittleEndian32(Data + 4, Value);
        break;
    default:
        break;
    }
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

static PMO_UINT8 MoAliceInternalBeginChannel(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Total,
    _Mo_In_ MO_UINT32 Flags,
    _Mo_In_ MO_UINTN Length)
{
    PMO_UINT8 Data = Session->Configuration.SendBuffer + Session->SendCount;
    Session->SendCount += 23 + Length;
    // CHANNEL_PDU_HEADER: full message length excludes this eight-byte header.
    MoMileFixedIntegerWriteLittleEndian32(Data + 15, Total); // length
    MoMileFixedIntegerWriteLittleEndian32(Data + 19, Flags); // FIRST/LAST flags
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
    // CHANNEL_FLAG_FIRST | CHANNEL_FLAG_LAST: one complete VC message.
    PMO_UINT8 Data = MoAliceInternalBeginChannel(
        Session,
        ((MO_UINT32)Length),
        3,
        Length);
    MoAliceInternalMemoryCopy(Data, Message, Length);
    MoAliceInternalFinishMcs(Session, Start, Channel);
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalSendClipboard(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT16 Type,
    _Mo_In_ MO_UINT16 Flags,
    _Mo_In_ MO_UINT32 Identifier,
    _Mo_In_ MO_UINTN Length)
{
    MO_UINT8 Message[44] = {0};
    MoMileFixedIntegerWriteLittleEndian16(Message, Type); // msgType
    MoMileFixedIntegerWriteLittleEndian16(Message + 2, Flags); // msgFlags
    // dataLen excludes the eight-byte CLIPRDR_HEADER.
    MoMileFixedIntegerWriteLittleEndian32(Message + 4, ((MO_UINT32)Length));
    // formatId/requestedFormatId; a short-format record's name stays zero.
    MoMileFixedIntegerWriteLittleEndian32(Message + 8, Identifier);
    return MoAliceInternalSendChannel(
        Session,
        Session->ClipboardChannel,
        Message,
        8 + Length);
}

static MO_RESULT MoAliceInternalSendAudioControl(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Type)
{
    // Training leaves wTimeStamp/wPackSize zero; Close has no body.
    MO_UINT8 Message[42] = {0};
    MO_UINTN Length = (MO_ALICE_INTERNAL_SOUND_FORMATS == Type)
        ? 42
        : ((MO_ALICE_INTERNAL_SOUND_TRAINING == Type) ? 8 : 4);
    // SNDPROLOG: msgType, zero bPad, BodySize excluding this four-byte header.
    Message[0] = Type;
    MoMileFixedIntegerWriteLittleEndian16(
        Message + 2,
        ((MO_UINT16)(Length - 4)));
    if (MO_ALICE_INTERNAL_SOUND_FORMATS == Type)
    {
        // dwFlags, dwVolume, dwPitch, wDGramPort and cLastBlockConfirmed are 0.
        // wNumberOfFormats: one AUDIO_FORMAT follows the fixed server fields.
        MoMileFixedIntegerWriteLittleEndian16(Message + 18, 1);
        // wVersion: rdpsnd protocol version 5.
        MoMileFixedIntegerWriteLittleEndian16(Message + 21, 5);
        // wFormatTag: WAVE_FORMAT_PCM.
        MoMileFixedIntegerWriteLittleEndian16(Message + 24, 1);
        // nChannels: stereo.
        MoMileFixedIntegerWriteLittleEndian16(Message + 26, 2);
        // nSamplesPerSec: fixed 44.1 kHz wire PCM, not the source rate.
        MoMileFixedIntegerWriteLittleEndian32(Message + 28, 44100);
        // nAvgBytesPerSec: 44100 frames/s * 4 bytes/frame.
        MoMileFixedIntegerWriteLittleEndian32(Message + 32, 176400);
        // nBlockAlign: two channels * two bytes/sample.
        MoMileFixedIntegerWriteLittleEndian16(Message + 36, 4);
        // wBitsPerSample: signed 16-bit PCM; cbSize at offset 40 remains zero.
        MoMileFixedIntegerWriteLittleEndian16(Message + 38, 16);
    }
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
        if (Value != ((MO_UINT8)Expected[Index]))
        {
            return MO_FALSE;
        }
    }
    return MO_TRUE;
}

static MO_RESULT MoAliceInternalConnectionRequest(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    if (Reader.Length < 11 || 0xE0 != (Reader.Data[5] & 0xF0))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINTN Position = 11;
    if (Position < Reader.Length && 1 != Reader.Data[Position])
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
        Position < Reader.Length && 1 == Reader.Data[Position];
    if (Negotiation)
    {
        if (Reader.Length - Position < 8)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        Session->RequestedProtocols = MoMileFixedIntegerReadLittleEndian32(
            Reader.Data + Position + 4);
    }
    MO_UINTN Length = Negotiation ? 19 : 11;
    PMO_UINT8 Data = Session->Configuration.SendBuffer;
    // TPKT reserved, X.224 destination reference and class remain zero.
    MoAliceInternalMemoryFill(Data, 0, Length);
    Data[0] = 3; // TPKT version
    Data[3] = ((MO_UINT8)Length); // TPKT total length, BE low byte
    Data[4] = ((MO_UINT8)(Length - 5)); // X.224 length indicator
    Data[5] = 0xD0; // X.224 Connection Confirm TPDU
    MoMileFixedIntegerWriteBigEndian16(Data + 8, 0x1234); // source reference
    if (Negotiation)
    {
        Data[11] = 2; // TYPE_RDP_NEG_RSP
        Data[12] = 1; // EXTENDED_CLIENT_DATA_SUPPORTED
        Data[13] = 8; // RDP_NEG_RSP length; selectedProtocol stays PROTOCOL_RDP
    }
    Session->SendCount = Length;
    Session->Phase = MO_ALICE_INTERNAL_PHASE_CONNECT;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalConnectInitial(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Packet)
{
    // BER APPLICATION 101 (0x7F65): MCS Connect-Initial.
    MO_ALICE_INTERNAL_READER Connect = MoAliceInternalReadBer(&Packet, 0x7F65);
    // Both domain selectors are BER OCTET STRING (tag 4).
    MoAliceInternalReadBer(&Connect, 4); // callingDomainSelector
    MoAliceInternalReadBer(&Connect, 4); // calledDomainSelector
    MoAliceInternalReadBer(&Connect, 1); // upwardFlag: BER BOOLEAN
    // target/minimum/maximum DomainParameters: BER SEQUENCE (tag 0x30).
    for (MO_UINTN Index = 0; Index < 3; ++Index)
    {
        MoAliceInternalReadBer(&Connect, 0x30);
    }
    // userData: BER OCTET STRING containing the GCC request.
    MO_ALICE_INTERNAL_READER Gcc = MoAliceInternalReadBer(&Connect, 4);
    // Seven-byte ConnectData identifier prefix; OID bytes are not matched.
    MoAliceInternalTake(&Gcc, 7);
    // ConnectData::connectPDU length must fit the remaining GCC view.
    MO_UINTN Outer = MoAliceInternalReadPer(&Gcc);
    if (Outer > Gcc.Length - Gcc.Position)
    {
        Gcc.Valid = MO_FALSE;
    }
    // Twelve-byte ConferenceCreateRequest/userData prefix and H.221 key Duca.
    MoAliceInternalTake(&Gcc, 12);
    // RDP userData length, followed by TS_UD_HEADER blocks.
    MO_UINTN Length = MoAliceInternalReadPer(&Gcc);
    MO_CONST MO_UINT8* User = MoAliceInternalTake(&Gcc, Length);
    if (!Packet.Valid || !Connect.Valid || !Gcc.Valid)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_ALICE_INTERNAL_READER Blocks = MoAliceInternalView(User, Length);
    MO_BOOL Core = MO_FALSE;
    MO_BOOL Network = MO_FALSE;
    MO_UINT16 Channels = 0;
    // TS_UD_HEADER: type:u16 + length:u16; length includes its 4-byte header.
    while (Blocks.Length - Blocks.Position >= 4)
    {
        MO_UINT16 Type = MoAliceInternalRead16(&Blocks);
        MO_UINTN Size = MoAliceInternalRead16(&Blocks);
        if (Size < 4 || Size - 4 > Blocks.Length - Blocks.Position)
        {
            break;
        }
        Size -= 4;
        MO_CONST MO_UINT8* Body = MoAliceInternalTake(&Blocks, Size);
        // CS_CORE: TS_UD_CS_CORE, readable through colorDepth (10 bytes).
        if (0xC001 == Type && !Core && Size >= 10)
        {
            Core = MO_TRUE;
            // Body excludes TS_UD_HEADER; version precedes desktopWidth/Height.
            MO_UINT16 Width = MoMileFixedIntegerReadLittleEndian16(Body + 4);
            MO_UINT16 Height = MoMileFixedIntegerReadLittleEndian16(Body + 6);
            // Validate wire counts before narrowing to shared signed sizes.
            if (!Width ||
                !Height ||
                Width > MO_INT16_MAX ||
                Height > MO_INT16_MAX)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            Session->Size.Width = ((MO_INT16)Width);
            Session->Size.Height = ((MO_INT16)Height);
            // colorDepth uses the legacy RNS_UD_COLOR_8BPP code (0xCA01).
            MO_UINT16 Legacy = MoMileFixedIntegerReadLittleEndian16(Body + 8);
            MO_UINT16 Depth = (0xCA01 == Legacy) ? 8 : 0;
            // Optional postBeta2ColorDepth: payload offset 128 + uint16 = 130.
            if (Size >= 130)
            {
                MO_UINT16 PostBeta = MoMileFixedIntegerReadLittleEndian16(
                    Body + 128);
                // RNS_UD_COLOR_*: 0xCA01 = 8BPP, 0xCA03 = 16BPP_565,
                // 0xCA04 = 24BPP; these are protocol codes, not raw bpp.
                Depth = (0xCA01 == PostBeta)
                    ? 8
                    : ((0xCA03 == PostBeta)
                        ? 16
                        : ((0xCA04 == PostBeta) ? 24 : 0));
            }
            // Optional highColorDepth: raw bpp at payload offset 136.
            // Two bytes need 138 readable bytes; this overrides postBeta2.
            if (Size >= 138)
            {
                Depth = MoMileFixedIntegerReadLittleEndian16(Body + 136);
            }
            Session->BitsPerPixel = Depth;
        }
        // CS_NET: TS_UD_CS_NET starts with a four-byte channelCount.
        if (0xC003 == Type && !Network && Size >= 4)
        {
            MO_UINT32 Count = MoMileFixedIntegerReadLittleEndian32(Body);
            // At most 31 channels; CHANNEL_DEF is name[8] + options:u32 (12).
            if (Count > 31 || Count > (Size - 4) / 12)
            {
                continue;
            }
            Network = MO_TRUE;
            Channels = ((MO_UINT16)Count);
            // Static channel IDs start at 1004 and follow the client order.
            for (MO_UINT16 Index = 0; Index < Channels; ++Index)
            {
                MO_CONST MO_UINT8* Name = Body + 4 + 12 * Index;
                if (!Session->ClipboardChannel &&
                    MoAliceInternalChannelName(Name, "cliprdr", 7))
                {
                    Session->ClipboardChannel = 1004 + Index;
                }
                if (!Session->AudioChannel &&
                    !Name[6] &&
                    MoAliceInternalChannelName(Name, "rdpsnd", 6))
                {
                    Session->AudioChannel = 1004 + Index;
                }
            }
        }
    }
    if (!Core ||
        (8 != Session->BitsPerPixel &&
        16 != Session->BitsPerPixel &&
        24 != Session->BitsPerPixel))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    static MO_CONST MO_UINT8 DomainParameters[] =
    {
        0x0A, 0x01, 0x00, // result: BER ENUMERATED rt-successful (0)
        0x02, 0x01, 0x00, // calledConnectId: BER INTEGER 0
        0x30, 0x1A, // domainParameters: BER SEQUENCE, 26 content bytes
        0x02, 0x01, 0x22, // maxChannelIds: 34
        0x02, 0x01, 0x03, // maxUserIds: 3
        0x02, 0x01, 0x00, // maxTokenIds: 0
        0x02, 0x01, 0x01, // numPriorities: 1
        0x02, 0x01, 0x00, // minThroughput: 0
        0x02, 0x01, 0x01, // maxHeight: 1
        0x02, 0x03, 0x00, 0xFF, 0xF8, // maxMCSPDUsize: 65528, positive INTEGER
        0x02, 0x01, 0x02 // protocolVersion: 2
    };
    static MO_CONST MO_UINT8 ConferenceResponse[] =
    {
        0x00, 0x05, 0x00, 0x14, 0x7C, 0x00, 0x01, // T.124 identifier
        0x2A, // connectPDU length, ignored by clients
        0x14, 0x76, 0x0A, 0x01, 0x01, // conference response
        0x00, 0x01, 0xC0, 0x00, // userData set/key choice
        0x4D, 0x63, 0x44, 0x6E // H.221 server key: McDn
    };
    // SC_NET: header(4) + MCSChannelId(2) + channelCount(2), then uint16 IDs.
    // Pad the ID array to an even entry count with one zero uint16 if needed.
    MO_UINTN NetworkLength = 8 + 2 * (Channels + (Channels & 1));
    // SC_CORE (16) + SC_NET + SC_SECURITY (12), including each block header.
    MO_UINTN UserLength = 16 + NetworkLength + 12;
    // Server userData follows 73 fixed TPKT/X.224/MCS/GCC prefix bytes.
    MO_UINTN Total = 73 + UserLength;
    PMO_UINT8 Data = Session->Configuration.SendBuffer;
    MoAliceInternalMemoryFill(Data, 0, Total);
    Data[0] = 3; // TPKT version; reserved byte stays zero
    // TPKT total length, including the four-byte header.
    MoMileFixedIntegerWriteBigEndian16(Data + 2, ((MO_UINT16)Total));
    Data[4] = 2; // X.224 length indicator
    Data[5] = 0xF0; // X.224 Data TPDU
    Data[6] = 0x80; // X.224 EOT
    Data[7] = 0x7F; // BER APPLICATION, constructed, high-tag-number form
    Data[8] = 0x66; // application tag 102: MCS Connect-Response
    Data[9] = 0x82; // BER length: two following octets
    // Connect-Response content excludes TPKT, X.224 and its BER tag/length.
    MoMileFixedIntegerWriteBigEndian16(Data + 10, ((MO_UINT16)(Total - 12)));
    MoAliceInternalMemoryCopy(
        Data + 12,
        DomainParameters,
        sizeof(DomainParameters));
    Data[46] = 4; // BER OCTET STRING containing GCC
    Data[47] = 0x82; // two following length octets
    // GCC OCTET STRING content length, excluding its BER tag/length.
    MoMileFixedIntegerWriteBigEndian16(Data + 48, ((MO_UINT16)(Total - 50)));
    MoAliceInternalMemoryCopy(
        Data + 50,
        ConferenceResponse,
        sizeof(ConferenceResponse));
    // GCC userData length: two-octet PER form, not a little-endian RDP field.
    MoMileFixedIntegerWriteBigEndian16(
        Data + 71,
        ((MO_UINT16)(UserLength | 0x8000)));
    MoMileFixedIntegerWriteLittleEndian16(Data + 73, 0x0C01); // SC_CORE
    MoMileFixedIntegerWriteLittleEndian16(Data + 75, 16); // header.length
    // version: RDP_VERSION_5_PLUS.
    MoMileFixedIntegerWriteLittleEndian32(Data + 77, 0x80004);
    // clientRequestedProtocols echoes the original RDP_NEG_REQ offer.
    MoMileFixedIntegerWriteLittleEndian32(
        Data + 81,
        Session->RequestedProtocols);
    MoMileFixedIntegerWriteLittleEndian16(Data + 89, 0x0C03); // SC_NET
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 91,
        ((MO_UINT16)NetworkLength)); // header.length includes channel padding
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 93,
        MO_ALICE_INTERNAL_MCS_GLOBAL); // MCSChannelId: global channel 1003
    MoMileFixedIntegerWriteLittleEndian16(Data + 95, Channels); // channelCount
    // channelIdArray follows client order; odd channel counts add 2 pad bytes.
    for (MO_UINT16 Index = 0; Index < Channels; ++Index)
    {
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 97 + Index * 2,
            1004 + Index); // first static channel follows global channel 1003
    }
    // SC_SECURITY: encryptionMethod and encryptionLevel remain zero.
    MoMileFixedIntegerWriteLittleEndian16(Data + 89 + NetworkLength, 0x0C02);
    // header.length: four-byte header plus two zero encryption fields.
    MoMileFixedIntegerWriteLittleEndian16(Data + 91 + NetworkLength, 12);
    Session->SendCount = Total;
    Session->Phase = MO_ALICE_INTERNAL_PHASE_ATTACH;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalDemandActive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    static MO_CONST MO_UINT8 License[] =
    {
        0x80, 0x00, 0x00, 0x00, // Basic Security: licensing
        0xFF, 0x03, 0x10, 0x00, // ERROR_ALERT, version3, length16
        0x07, 0x00, 0x00, 0x00, // STATUS_VALID_CLIENT
        0x02, 0x00, 0x00, 0x00, // ST_NO_TRANSITION
        0x04, 0x00, 0x00, 0x00 // empty BB_ERROR_BLOB
    };
    MO_RESULT Result = MoAliceInternalSpace(Session, 35 + 297);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    MoAliceInternalMemoryCopy(
        Session->Configuration.SendBuffer + Start + 15,
        License,
        sizeof(License));
    Session->SendCount += 15 + sizeof(License);
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    Start = Session->SendCount;
    PMO_UINT8 Share = Session->Configuration.SendBuffer + Start + 15;
    // Zero fill supplies unused/reserved fields and the trailing sessionId.
    MoAliceInternalMemoryFill(Share, 0, 282);
    MoAliceInternalShareHeader(Share, 282, 1); // PDUTYPE_DEMANDACTIVEPDU
    MoMileFixedIntegerWriteLittleEndian32(Share + 6, 0x103EA); // shareID
    MoMileFixedIntegerWriteLittleEndian16(Share + 10, 6); // source length
    // lengthCombinedCapabilities includes count/pad, not trailing sessionId.
    MoMileFixedIntegerWriteLittleEndian16(Share + 12, 258);
    MoAliceInternalMemoryCopy(Share + 14, "Alice", 6); // sourceDescriptor + NUL
    MoMileFixedIntegerWriteLittleEndian16(Share + 20, 7); // numberCapabilities
    // All lengthCapability fields include the four-byte type/length header.
    PMO_UINT8 Capability = Share + 24;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 1); // CAPSTYPE_GENERAL
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 24); // length
    // protocolVersion: TS_CAPS_PROTOCOLVERSION.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 8, 0x200);
    Capability[22] = 1; // refreshRectSupport
    Capability += 24;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 2); // CAPSTYPE_BITMAP
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 28); // length
    MoMileFixedIntegerWriteLittleEndian16(
        Capability + 4,
        Session->BitsPerPixel); // preferredBitsPerPixel
    // Legacy receive depth flags do not change the selected output depth.
    // receive1BitPerPixel.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 6, 1);
    // receive4BitsPerPixel.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 8, 1);
    // receive8BitsPerPixel.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 10, 1);
    MoMileFixedIntegerWriteLittleEndian16(
        Capability + 12,
        ((MO_UINT16)Session->Size.Width)); // desktopWidth
    MoMileFixedIntegerWriteLittleEndian16(
        Capability + 14,
        ((MO_UINT16)Session->Size.Height)); // desktopHeight
    // bitmapCompressionFlag is advertised; emitted bitmaps are uncompressed.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 20, 1);
    // multipleRectangleSupport.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 24, 1);
    Capability += 28;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 3); // CAPSTYPE_ORDER
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 88); // length
    // orderFlags: NEGOTIATEORDERSUPPORT | COLORINDEXSUPPORT.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 34, 0x22);
    // orderSupport[32] starts at offset 36; indices differ from wire orderType.
    Capability[36] = Capability[37] = Capability[38] = 1; // Dst/Pat+Opaque/Scr
    Capability[44] = Capability[58] = 1; // LineTo index 8, Polyline index 22
    Capability += 88;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 8); // CAPSTYPE_POINTER
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 10); // length
    // colorPointerFlag: support legacy 24-bpp color pointers.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 4, 1);
    // colorPointerCacheSize: one legacy slot.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 6, 1);
    // Optional pointerCacheSize stays zero; only the legacy slot is used.
    Capability += 10;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 13); // CAPSTYPE_INPUT
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 88); // length
    // inputFlags: INPUT_FLAG_SCANCODES | INPUT_FLAG_UNICODE.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 4, 0x11);
    Capability += 88;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 9); // CAPSTYPE_SHARE
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 8); // length
    MoMileFixedIntegerWriteLittleEndian16(Capability + 4, 1002); // nodeID
    Capability += 8;
    MoMileFixedIntegerWriteLittleEndian16(Capability, 14); // CAPSTYPE_FONT
    MoMileFixedIntegerWriteLittleEndian16(Capability + 2, 8); // length
    // fontSupportFlags: FONTSUPPORT_FONTLIST.
    MoMileFixedIntegerWriteLittleEndian16(Capability + 4, 1);
    Session->SendCount += 297;
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    Session->Phase = MO_ALICE_INTERNAL_PHASE_CONFIRM;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalConfirmActive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    if (MO_ALICE_INTERNAL_PHASE_CONFIRM != Session->Phase)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MoAliceInternalTake(&Reader, 6);
    MO_UINTN SourceLength = MoAliceInternalRead16(&Reader);
    MO_UINTN CombinedLength = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, SourceLength);
    MO_UINT16 Count = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, 2);
    if (!Reader.Valid || CombinedLength < 4)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_RESULT Result = MoAliceInternalSpace(Session, 78);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Available = MO_MIN(
        Reader.Length - Reader.Position,
        CombinedLength - 4);
    MO_ALICE_INTERNAL_READER Capabilities = MoAliceInternalView(
        Reader.Data + Reader.Position,
        Available);
    MO_ALICE_EVENT Event = {0};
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
        if (3 == Type && Size >= 64 && !Event.Payload.PrimaryOrders.Support)
        {
            Event.Payload.PrimaryOrders
                .Flags = MoMileFixedIntegerReadLittleEndian16(Body + 30);
            Event.Payload.PrimaryOrders.Support = Body + 32;
            if (Size >= 68 && (Event.Payload.PrimaryOrders.Flags & 0x80))
            {
                Event.Payload.PrimaryOrders
                    .ExtendedFlags = MoMileFixedIntegerReadLittleEndian16(
                        Body + 66);
            }
        }
        if (8 == Type && !PointerSeen)
        {
            PointerSeen = MO_TRUE;
            Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE;
            if (Size >= 4 &&
                0 != MoMileFixedIntegerReadLittleEndian16(Body + 2))
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE;
            }
        }
        if (12 == Type && Size >= 2)
        {
            Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_BEEP;
            if (MoMileFixedIntegerReadLittleEndian16(Body) & 1)
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_BEEP;
            }
        }
    }
    MoAliceInternalNotify(Session, &Event);
    MoAliceInternalSendControl(Session, MO_ALICE_INTERNAL_DATA_SYNCHRONIZE, 0);
    MoAliceInternalSendControl(
        Session,
        MO_ALICE_INTERNAL_DATA_CONTROL,
        4); // CTRLACTION_COOPERATE
    Session->Phase = MO_ALICE_INTERNAL_PHASE_FINALIZE;
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalActivate(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session)
{
    // Reserve the entire startup group before changing activation state.
    MO_UINTN Required =
        119 +
        ((8 == Session->BitsPerPixel) ? 809 : 0) +
        (Session->ClipboardChannel ? 78 : 0) +
        (Session->AudioChannel ? 65 : 0);
    MO_RESULT Result = MoAliceInternalSpace(Session, Required);
    if (Result)
    {
        return Result;
    }
    MoAliceInternalSendControl(Session, MO_ALICE_INTERNAL_DATA_FONT_MAP, 0);
    MoAliceInternalSendControl(Session, MO_ALICE_INTERNAL_DATA_UPDATE, 0);
    MoAliceInternalSendControl(
        Session,
        MO_ALICE_INTERNAL_DATA_POINTER,
        0x7F00); // SYSPTR_DEFAULT
    if (8 == Session->BitsPerPixel)
    {
        MO_UINTN Start = Session->SendCount;
        PMO_UINT8 Data = MoAliceInternalBeginData(
            Session,
            MO_ALICE_INTERNAL_DATA_UPDATE,
            776);
        MoMileFixedIntegerWriteLittleEndian16(Data, 2); // UPDATETYPE_PALETTE
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0); // pad2Octets
        MoMileFixedIntegerWriteLittleEndian32(Data + 4, 256); // numberColors
        // PALETTE_ENTRY is RGB, not the BGR order used by bitmap pixels.
        // Expand the index's 3/3/2 color bits to full 8-bit components.
        for (MO_UINT16 Index = 0; Index < 256; ++Index)
        {
            MO_UINT8 Red = ((MO_UINT8)(Index >> 5));
            MO_UINT8 Green = ((MO_UINT8)((Index >> 2) & 7));
            Data[8 + Index * 3] = (Red << 5) | (Red << 2) | (Red >> 1);
            Data[9 + Index * 3] = (Green << 5) | (Green << 2) | (Green >> 1);
            Data[10 + Index * 3] = ((MO_UINT8)((Index & 3) * 85));
        }
        MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    }
    if (Session->ClipboardChannel)
    {
        static MO_CONST MO_UINT8 Capabilities[] =
        {
            0x07, 0x00, 0x00, 0x00, // CLIPRDR_CAPS, flags0
            0x10, 0x00, 0x00, 0x00, // body length16
            0x01, 0x00, 0x00, 0x00, // capability count1, pad
            0x01, 0x00, 0x0C, 0x00, // general type/length
            0x02, 0x00, 0x00, 0x00, // version2
            0x00, 0x00, 0x00, 0x00 // generalFlags0
        };
        MoAliceInternalSendChannel(
            Session,
            Session->ClipboardChannel,
            Capabilities,
            sizeof(Capabilities));
        MoAliceInternalSendClipboard(
            Session,
            MO_ALICE_INTERNAL_CLIP_MONITOR,
            0,
            0,
            0);
    }
    if (Session->AudioChannel)
    {
        MoAliceInternalSendAudioControl(
            Session,
            MO_ALICE_INTERNAL_SOUND_FORMATS);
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
    _Mo_In_ MO_UINTN Count,
    _Mo_Out_ PMO_UINTN Total,
    _Mo_Out_ PMO_UINTN Required)
{
    MO_UINTN Bytes = 0;
    if (!MoMileFixedIntegerCheckedAddition(&Bytes, MO_FALSE, Count, 1) ||
        !MoMileFixedIntegerCheckedMultiplication(&Bytes, MO_FALSE, Bytes, 2) ||
        !MoMileFixedIntegerCheckedAddition(Total, MO_FALSE, Bytes, 8) ||
        *Total > MO_UINT32_MAX)
    {
        return MO_FALSE;
    }
    MO_UINTN Fragments = *Total / 1600 + (0 != *Total % 1600);
    return MoMileFixedIntegerCheckedMultiplication(
        &Bytes,
        MO_FALSE,
        Fragments,
        23) &&
        MoMileFixedIntegerCheckedAddition(Required, MO_FALSE, *Total, Bytes);
}

static MO_VOID MoAliceInternalClipboardNotify(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Flags,
    _Mo_In_Opt_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length)
{
    MO_ALICE_EVENT Event = {0};
    Event.Type = MO_ALICE_EVENT_CLIPBOARD_TEXT;
    Event.Payload.Clipboard.Flags = Flags;
    Event.Payload.Clipboard.Data = Data;
    Event.Payload.Clipboard.Length = Length;
    Event.Payload.Clipboard.TotalLength = Session->ClipboardLength;
    Event.Payload.Clipboard.Result = Session->ClipboardResult;
    MoAliceInternalNotify(Session, &Event);
}

static MO_RESULT MoAliceInternalClipboardReply(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Identifier)
{
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL) ||
        13 != Identifier)
    {
        return MoAliceInternalSendClipboard(
            Session,
            MO_ALICE_INTERNAL_CLIP_RESPONSE,
            2,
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
    MO_UINT8 Header[8] = {0};
    MoMileFixedIntegerWriteLittleEndian16(
        Header,
        MO_ALICE_INTERNAL_CLIP_RESPONSE);
    // msgFlags: CB_RESPONSE_OK (not VC FIRST).
    MoMileFixedIntegerWriteLittleEndian16(Header + 2, 1);
    // dataLen includes the UTF-16LE terminator, but not CLIPRDR_HEADER.
    MoMileFixedIntegerWriteLittleEndian32(Header + 4, ((MO_UINT32)(Total - 8)));
    for (MO_UINTN Position = 0; Position < Total;)
    {
        MO_UINTN Length = MO_MIN(Total - Position, 1600);
        MO_UINT32 Flags = Position ? 0 : 1; // CHANNEL_FLAG_FIRST
        if (Length == Total - Position)
        {
            Flags |= 2; // CHANNEL_FLAG_LAST
        }
        MO_UINTN Start = Session->SendCount;
        PMO_UINT8 Data = MoAliceInternalBeginChannel(
            Session,
            ((MO_UINT32)Total),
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
                    ? Session->ClipboardText[Unit]
                    : 0;
                // UTF-16LE: low byte first, including across VC chunks.
                Data[Index] = ((MO_UINT8)(Value >> (8 * (Offset & 1))));
            }
        }
        MoAliceInternalFinishMcs(Session, Start, Session->ClipboardChannel);
        Position += Length;
    }
    MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_SENT);
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalClipboardReceive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT32 Flags)
{
    if (Flags & 1)
    {
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE;
        Session->ClipboardHeaderCount = 0;
        Session->ClipboardPosition = 0;
        Session->ClipboardIdentifier = 0;
        Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED;
        if (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING)
        {
            Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED;
        }
    }
    if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    while (Length &&
        Session->ClipboardHeaderCount < sizeof(Session->ClipboardHeader))
    {
        Session->ClipboardHeader[Session->ClipboardHeaderCount++] = *Data++;
        --Length;
        if (sizeof(Session->ClipboardHeader) == Session->ClipboardHeaderCount)
        {
            Session->ClipboardLength = MoMileFixedIntegerReadLittleEndian32(
                Session->ClipboardHeader + 4);
            MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(
                Session->ClipboardHeader);
            if (MO_ALICE_INTERNAL_CLIP_LIST == Type)
            {
                Session->Flags &=
                    ~(MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED |
                    MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL);
            }
            if (MO_ALICE_INTERNAL_CLIP_RESPONSE == Type &&
                (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED))
            {
                MO_UINT16 Response = MoMileFixedIntegerReadLittleEndian16(
                    Session->ClipboardHeader + 2);
                Session->ClipboardResult = ((Response & 1) && !(Response & 2))
                    ? MO_RESULT_SUCCESS_OK
                    : MO_RESULT_ERROR_FAIL;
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
        MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(
            Session->ClipboardHeader);
        MO_UINTN Count = MO_MIN(
            Session->ClipboardLength - Session->ClipboardPosition,
            Length);
        if (MO_ALICE_INTERNAL_CLIP_RESPONSE == Type &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED) &&
            !Session->ClipboardResult &&
            Count)
        {
            MoAliceInternalClipboardNotify(Session, 0, Data, Count);
        }
        if (MO_ALICE_INTERNAL_CLIP_REQUEST == Type ||
            MO_ALICE_INTERNAL_CLIP_LIST == Type)
        {
            // Count cannot exceed the remaining 32-bit message length.
            for (MO_UINT32 Index = 0; Index < Count; ++Index)
            {
                MO_UINT32 Offset = Session->ClipboardPosition + Index;
                MO_UINT32 Field = (MO_ALICE_INTERNAL_CLIP_LIST == Type)
                    ? (Offset % 36)
                    : Offset;
                if (!Field)
                {
                    Session->ClipboardIdentifier = 0;
                }
                if (Field < 4)
                {
                    Session->ClipboardIdentifier |=
                        ((MO_UINT32)Data[Index]) << (8 * Field);
                    if (3 == Field &&
                        MO_ALICE_INTERNAL_CLIP_LIST == Type &&
                        13 == Session->ClipboardIdentifier)
                    {
                        Session->Flags |=
                            MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OFFERED;
                    }
                }
            }
        }
        Session->ClipboardPosition += ((MO_UINT32)Count);
    }
    if (!(Flags & 2))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (sizeof(Session->ClipboardHeader) != Session->ClipboardHeaderCount)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_RESULT Result = MO_RESULT_SUCCESS_OK;
    MO_UINT16 Type = MoMileFixedIntegerReadLittleEndian16(
        Session->ClipboardHeader);
    switch (Type)
    {
    case MO_ALICE_INTERNAL_CLIP_LIST:
        Result = MoAliceInternalSendClipboard(
            Session,
            MO_ALICE_INTERNAL_CLIP_LIST_RESPONSE,
            1,
            0,
            0);
        if (!Result)
        {
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_CHANGED);
        }
        break;
    case MO_ALICE_INTERNAL_CLIP_LIST_RESPONSE:
        if (MoMileFixedIntegerReadLittleEndian16(
            Session->ClipboardHeader + 2) & 2)
        {
            Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL;
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_CLIPBOARD_CHANGED);
        }
        break;
    case MO_ALICE_INTERNAL_CLIP_REQUEST:
        if (Session->ClipboardPosition < 4)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        Result = MoAliceInternalClipboardReply(
            Session,
            Session->ClipboardIdentifier);
        break;
    case MO_ALICE_INTERNAL_CLIP_RESPONSE:
        if (Session->Flags & MO_ALICE_INTERNAL_SESSION_CLIPBOARD_OWNED)
        {
            if (Session->ClipboardPosition != Session->ClipboardLength)
            {
                Session->ClipboardResult = MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING;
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
        Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_ACTIVE;
    }
    return Result;
}

static MO_VOID MoAliceInternalAudioByte(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT8 Value)
{
    MO_UINTN Position = Session->AudioPosition++;
    if (MO_ALICE_INTERNAL_SOUND_FORMATS != Session->AudioHeader[0])
    {
        if (Position < sizeof(Session->AudioWork))
        {
            Session->AudioWork[Position] = Value;
        }
        return;
    }
    if (Position < 20)
    {
        Session->AudioWork[Position] = Value;
        if (19 == Position)
        {
            Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE;
            if (MoMileFixedIntegerReadLittleEndian32(Session->AudioWork) & 1)
            {
                Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE;
            }
            Session->AudioFormatCount = MoMileFixedIntegerReadLittleEndian16(
                Session->AudioWork + 14);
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
    Session->AudioWork[Session->AudioWorkCount++] = Value;
    if (18 == Session->AudioWorkCount)
    {
        // AUDIO_FORMAT: WAVE_FORMAT_PCM, stereo, 44100 Hz, signed 16-bit.
        if (!(Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED) &&
            1 == MoMileFixedIntegerReadLittleEndian16(Session->AudioWork) &&
            2 == MoMileFixedIntegerReadLittleEndian16(Session->AudioWork + 2) &&
            44100 == MoMileFixedIntegerReadLittleEndian32(
                Session->AudioWork + 4) &&
            16 == MoMileFixedIntegerReadLittleEndian16(Session->AudioWork + 14))
        {
            Session->AudioFormat = Session->AudioFormatIndex;
            Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED;
        }
        Session->AudioSkip = MoMileFixedIntegerReadLittleEndian16(
            Session->AudioWork + 16);
        ++Session->AudioFormatIndex;
        Session->AudioWorkCount = 0;
    }
}

static MO_RESULT MoAliceInternalAudioReceive(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Length,
    _Mo_In_ MO_UINT32 Flags)
{
    if (Flags & 1)
    {
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE;
        Session->AudioHeaderCount = 0;
        Session->AudioPosition = 0;
        Session->AudioWorkCount = 0;
        Session->AudioFormatIndex = Session->AudioFormatCount =
            Session->AudioSkip = 0;
        Session->Flags &= ~(MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED |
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
    if (!(Flags & 2))
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (sizeof(Session->AudioHeader) != Session->AudioHeaderCount)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    switch (Session->AudioHeader[0])
    {
    case MO_ALICE_INTERNAL_SOUND_FORMATS:
    {
        MO_BOOL Available =
            MO_ALICE_INTERNAL_AUDIO_AVAILABLE == Session->AudioStage;
        Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_UNAVAILABLE;
        if (Available)
        {
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_AUDIO_CHANGED);
        }
        if (Session->AudioPosition >= 20 &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_ALIVE) &&
            (Session->Flags & MO_ALICE_INTERNAL_SESSION_AUDIO_SELECTED))
        {
            MO_RESULT Result = MoAliceInternalSendAudioControl(
                Session,
                MO_ALICE_INTERNAL_SOUND_TRAINING);
            if (Result)
            {
                return Result;
            }
            Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_TRAINING;
        }
        break;
    }
    case MO_ALICE_INTERNAL_SOUND_TRAINING:
        if (MO_ALICE_INTERNAL_AUDIO_TRAINING == Session->AudioStage)
        {
            Session->AudioStage = MO_ALICE_INTERNAL_AUDIO_AVAILABLE;
            MoAliceInternalSignal(Session, MO_ALICE_EVENT_AUDIO_CHANGED);
        }
        break;
    case MO_ALICE_INTERNAL_SOUND_CONFIRM:
        if (Session->AudioPosition >= 4)
        {
            MO_UINT8 Oldest =
                ((MO_UINT8)(Session->AudioNext - Session->AudioOutstanding));
            MO_INT8 Distance = MoMileFixedIntegerSequenceCompare8(
                Session->AudioWork[2],
                Oldest);
            if (Distance >= 0 && Distance < Session->AudioOutstanding)
            {
                Session->AudioOutstanding -= ((MO_UINT8)(Distance + 1));
                MO_ALICE_EVENT Event = {0};
                Event.Type = MO_ALICE_EVENT_AUDIO_CONFIRMED;
                Event.Payload.AudioConfirmed.BlockId = Session->AudioWork[2];
                Event.Payload.AudioConfirmed
                    .Timestamp = MoMileFixedIntegerReadLittleEndian16(
                        Session->AudioWork);
                MoAliceInternalNotify(Session, &Event);
            }
        }
        break;
    default:
        break;
    }
    Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_AUDIO_ACTIVE;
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
        MO_ALICE_INTERNAL_CLIP_LIST,
        0, // msgFlags
        13, // formatId: CF_UNICODETEXT
        Text ? 36 : 0); // one short-format record, or an empty list
    if (!Result)
    {
        Session->ClipboardText = Text;
        Session->ClipboardCount = Count;
        Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_CLIPBOARD_LOCAL;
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
        MO_ALICE_INTERNAL_CLIP_REQUEST,
        0, // msgFlags
        13, // requestedFormatId: CF_UNICODETEXT
        4); // one u32 format ID
    if (!Result)
    {
        Session->ClipboardLimit = MaximumBytes;
        Session->Flags |= MO_ALICE_INTERNAL_SESSION_CLIPBOARD_PENDING;
    }
    return Result;
}

static MO_BOOL MoAliceInternalValidRectangle(
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Rectangle)
{
    return Rectangle &&
        Rectangle->Size.Width >= 0 &&
        Rectangle->Size.Height >= 0;
}

static MO_BOOL MoAliceInternalIntersect(
    _Mo_InOut_ PMO_ALICE_RECTANGLE Rectangle,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    // Every caller supplies a desktop-bounded rectangle as at least one input.
    // Individual sums need Int32; their minima fit signed16 even when empty.
    MO_INT16 Left = MO_MAX(Rectangle->Position.X, Clip->Position.X);
    MO_INT16 Top = MO_MAX(Rectangle->Position.Y, Clip->Position.Y);
    MO_INT16 Right = MO_MIN(
        ((MO_INT32)Rectangle->Position.X) + Rectangle->Size.Width,
        ((MO_INT32)Clip->Position.X) + Clip->Size.Width);
    MO_INT16 Bottom = MO_MIN(
        ((MO_INT32)Rectangle->Position.Y) + Rectangle->Size.Height,
        ((MO_INT32)Clip->Position.Y) + Clip->Size.Height);
    if (Left >= Right || Top >= Bottom)
    {
        Rectangle->Size.Width = Rectangle->Size.Height = 0;
        return MO_FALSE;
    }
    Rectangle->Position.X = Left;
    Rectangle->Position.Y = Top;
    Rectangle->Size.Width = Right - Left;
    Rectangle->Size.Height = Bottom - Top;
    return MO_TRUE;
}

static MO_ALICE_RECTANGLE MoAliceInternalDesktopClip(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    MO_ALICE_RECTANGLE Desktop = {0};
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
    return ((MO_UINT16)((16 == Depth)
        ? (((Color >> 8) & 0xF800) |
            ((Color >> 5) & 0x7E0) |
            ((Color >> 3) & 31))
        : (((Color >> 16) & 0xE0) |
            ((Color >> 11) & 0x1C) |
            ((Color >> 6) & 3))));
}

static MO_VOID MoAliceInternalOrderColor(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_UINT16 Depth)
{
    if (24 == Depth)
    {
        Data[0] = ((MO_UINT8)(Color >> 16)); // TS_COLOR red
        Data[1] = ((MO_UINT8)(Color >> 8)); // TS_COLOR green
        Data[2] = ((MO_UINT8)Color); // TS_COLOR blue
    }
    else
    {
        MoMileFixedIntegerWriteLittleEndian16(
            Data,
            MoAliceInternalColorValue(Color, Depth));
        Data[2] = 0; // unused high byte of indexed/RGB565 TS_COLOR
    }
}

static MO_VOID MoAliceInternalOrderRectangle(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle)
{
    MoMileFixedIntegerWriteLittleEndian16(
        Data,
        ((MO_UINT16)Rectangle->Position.X)); // nLeftRect
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 2,
        ((MO_UINT16)Rectangle->Position.Y)); // nTopRect
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 4,
        ((MO_UINT16)Rectangle->Size.Width)); // nWidth
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 6,
        ((MO_UINT16)Rectangle->Size.Height)); // nHeight
}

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
        Length + (Session->OrderCount ? 0 : 41));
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
    Session->OrderCount += Count;
    return MO_RESULT_SUCCESS_OK;
}

static MO_VOID MoAliceInternalOpaqueRectangle(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Color)
{
    Data[0] = 9; // TS_STANDARD | TS_TYPE_CHANGE
    Data[1] = 10; // OPAQUERECT_ORDER
    Data[2] = 0x7F; // all OpaqueRect fields
    MoAliceInternalOrderRectangle(Data + 3, Rectangle);
    MoAliceInternalOrderColor(Data + 11, Color, Session->BitsPerPixel);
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
    MO_ALICE_RECTANGLE Edges[4] = {0};
    MO_UINT16 Count = 0;
    if (Filled)
    {
        Edges[Count++] = Visible;
    }
    else
    {
        // Select surviving original edges, not the boundary of the clip.
        // Construct them only after clipping so no edge origin is narrowed
        // from an out-of-range exclusive sum.
        // Nonempty desktop intersections have exclusive edges in 1..32767.
        MO_INT16 Right = Visible.Position.X + Visible.Size.Width;
        MO_INT16 Bottom = Visible.Position.Y + Visible.Size.Height;
        if (Visible.Position.Y == Rectangle->Position.Y)
        {
            Edges[Count] = Visible;
            Edges[Count++].Size.Height = 1;
        }
        if (Rectangle->Size.Height > 1 &&
            Bottom == ((MO_INT32)Rectangle->Position.Y) +
                Rectangle->Size.Height)
        {
            Edges[Count] = Visible;
            Edges[Count].Position.Y = Bottom - 1;
            Edges[Count++].Size.Height = 1;
        }
        MO_INT16 Top = MO_MAX(Visible.Position.Y, Rectangle->Position.Y + 1);
        Bottom = MO_MIN(
            Bottom,
            ((MO_INT32)Rectangle->Position.Y) + Rectangle->Size.Height - 1);
        if (Top < Bottom)
        {
            MO_ALICE_RECTANGLE Side = Visible;
            Side.Position.Y = Top;
            Side.Size.Height = Bottom - Top;
            Side.Size.Width = 1;
            if (Visible.Position.X == Rectangle->Position.X)
            {
                Edges[Count++] = Side;
            }
            if (Rectangle->Size.Width > 1 &&
                Right == ((MO_INT32)Rectangle->Position.X) +
                    Rectangle->Size.Width)
            {
                Side.Position.X = Right - 1;
                Edges[Count++] = Side;
            }
        }
    }
    if (!Count)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 14 * Count, Count, &Data);
    if (!Result)
    {
        for (MO_UINT16 Index = 0; Index < Count; ++Index)
        {
            MoAliceInternalOpaqueRectangle(
                Session,
                Data + 14 * Index,
                &Edges[Index],
                Color);
        }
    }
    return Result;
}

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
    if (!Result)
    {
        Data[0] = 9; // TS_STANDARD | TS_TYPE_CHANGE
        Data[1] = 0; // DSTBLT_ORDER
        Data[2] = 0x1F; // all DstBlt fields
        MoAliceInternalOrderRectangle(Data + 3, &Area);
        Data[11] = ((MO_UINT8)Operation); // bRop: destination-only ROP3 index
    }
    return Result;
}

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
        !Rows ||
        (Clip && !MoAliceInternalValidRectangle(Clip)))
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
    if (!Result)
    {
        Data[0] = 9; // TS_STANDARD | TS_TYPE_CHANGE
        Data[1] = 1; // PATBLT_ORDER
        // fieldFlags: all PatBlt fields, including the complete inline brush.
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0xFFF);
        MoAliceInternalOrderRectangle(Data + 4, &Area);
        Data[12] = 0xF0; // PATCOPY
        MoAliceInternalOrderColor(Data + 13, Background, Session->BitsPerPixel);
        MoAliceInternalOrderColor(Data + 16, Foreground, Session->BitsPerPixel);
        // Low-byte conversion preserves phase, including negative origins.
        Data[19] = ((MO_UINT8)Origin.X); // brushOrgX
        Data[20] = ((MO_UINT8)Origin.Y); // brushOrgY
        Data[21] = 3; // brushStyle: BS_PATTERN
        // brushHatch/brushExtra: bottom-up; set bits select background.
        for (MO_UINT16 Index = 0; Index < 8; ++Index)
        {
            Data[22 + Index] = ((MO_UINT8)~Rows[7 - Index]);
        }
    }
    return Result;
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceCopyRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_CONST MO_GRAPHICS_POINT* Source,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip)
{
    if (!MoAliceInternalValidRectangle(Rectangle) ||
        !Source ||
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
    // Intersect offsets once, without rebasing two clipped rectangles.
    // Wide differences also cover origins at either signed16 extreme.
    MO_INT32 Left = MO_MAX(
        0,
        ((MO_INT32)Bounds.Position.X) - Rectangle->Position.X);
    MO_INT32 Top = MO_MAX(
        0,
        ((MO_INT32)Bounds.Position.Y) - Rectangle->Position.Y);
    MO_INT32 Right = MO_MIN(
        Rectangle->Size.Width,
        ((MO_INT32)Bounds.Position.X) + Bounds.Size.Width -
            Rectangle->Position.X);
    MO_INT32 Bottom = MO_MIN(
        Rectangle->Size.Height,
        ((MO_INT32)Bounds.Position.Y) + Bounds.Size.Height -
            Rectangle->Position.Y);
    Left = MO_MAX(Left, -((MO_INT32)Source->X));
    Top = MO_MAX(Top, -((MO_INT32)Source->Y));
    Right = MO_MIN(Right, ((MO_INT32)Session->Size.Width) - Source->X);
    Bottom = MO_MIN(Bottom, ((MO_INT32)Session->Size.Height) - Source->Y);
    if (Left >= Right || Top >= Bottom)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    // Nonempty intervals now fit both the source and destination desktops.
    MO_ALICE_RECTANGLE Area = {0};
    Area.Position.X = ((MO_INT16)(Rectangle->Position.X + Left));
    Area.Position.Y = ((MO_INT16)(Rectangle->Position.Y + Top));
    Area.Size.Width = ((MO_INT16)(Right - Left));
    Area.Size.Height = ((MO_INT16)(Bottom - Top));
    MO_GRAPHICS_POINT SourcePosition = *Source;
    SourcePosition.X = ((MO_INT16)(SourcePosition.X + Left));
    SourcePosition.Y = ((MO_INT16)(SourcePosition.Y + Top));
    PMO_UINT8 Data = MO_NULL;
    Result = MoAliceInternalReserveOrders(Session, 16, 1, &Data);
    if (!Result)
    {
        Data[0] = 9; // TS_STANDARD | TS_TYPE_CHANGE
        Data[1] = 2; // SCRBLT_ORDER
        Data[2] = 0x7F; // all ScrBlt fields
        MoAliceInternalOrderRectangle(Data + 3, &Area);
        Data[11] = 0xCC; // SRCCOPY
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 12,
            ((MO_UINT16)SourcePosition.X)); // nXSrc
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 14,
            ((MO_UINT16)SourcePosition.Y)); // nYSrc
    }
    return Result;
}

static MO_VOID MoAliceInternalOrderBounds(
    _Mo_Out_ PMO_UINT8 Data,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Bounds)
{
    Data[0] = 15; // boundsFlags: absolute left, top, right, bottom
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 1,
        ((MO_UINT16)Bounds->Position.X)); // boundLeft
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 3,
        ((MO_UINT16)Bounds->Position.Y)); // boundTop
    // Wire bounds are inclusive, unlike the local exclusive right/bottom sums.
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 5,
        ((MO_UINT16)(Bounds->Position.X + Bounds->Size.Width - 1)));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 7,
        ((MO_UINT16)(Bounds->Position.Y + Bounds->Size.Height - 1)));
}

static MO_UINT16 MoAliceInternalDeltaSize(
    _Mo_In_ MO_INT32 Value)
{
    // DELTA_PTS_FIELD: a zero mask, signed7 byte, or signed15 byte pair.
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
            *Data++ = ((MO_UINT8)(0x80 | ((((MO_UINT32)Value) >> 8) & 0x7F)));
            *Data++ = ((MO_UINT8)Value);
        }
        else
        {
            *Data++ = ((MO_UINT8)(Value & 0x7F));
        }
    }
    return Data;
}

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
        if (Points[0].X == Points[1].X && Points[0].Y == Points[1].Y)
        {
            return MO_RESULT_SUCCESS_OK;
        }
        Result = MoAliceInternalReserveOrders(Session, 32, 1, &Data);
        if (Result)
        {
            return Result;
        }
        MoAliceInternalMemoryFill(Data, 0, 32);
        Data[0] = 13; // TS_STANDARD | TS_BOUNDS | TS_TYPE_CHANGE
        Data[1] = 9; // LINETO_ORDER
        // fieldFlags: all LineTo fields; penStyle remains PS_SOLID (zero).
        MoMileFixedIntegerWriteLittleEndian16(Data + 2, 0x3FF);
        MoAliceInternalOrderBounds(Data + 4, &Bounds);
        MoMileFixedIntegerWriteLittleEndian16(Data + 13, 1); // TRANSPARENT
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 15,
            ((MO_UINT16)Points[0].X)); // nXStart
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 17,
            ((MO_UINT16)Points[0].Y)); // nYStart
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 19,
            ((MO_UINT16)Points[1].X)); // nXEnd
        MoMileFixedIntegerWriteLittleEndian16(
            Data + 21,
            ((MO_UINT16)Points[1].Y)); // nYEnd
        Data[26] = 13; // R2_COPYPEN
        Data[28] = 1; // penWidth
        MoAliceInternalOrderColor(Data + 29, Color, Session->BitsPerPixel);
        return MO_RESULT_SUCCESS_OK;
    }
    // Count is validated before narrowing; even the unchecked length <= 1084.
    MO_UINT16 PointCount = ((MO_UINT16)Count);
    MO_UINT16 Deltas = PointCount - 1 + (0 != Closed);
    MO_UINT16 Masks = (Deltas + 3) / 4;
    MO_UINT16 Length = Masks;
    for (MO_UINT16 Index = 0; Index < Deltas; ++Index)
    {
        MO_UINT16 Next = (Index + 1) % PointCount;
        MO_INT32 X = ((MO_INT32)Points[Next].X) - Points[Index].X;
        MO_INT32 Y = ((MO_INT32)Points[Next].Y) - Points[Index].Y;
        // DELTA_PTS_FIELD: 0x80 marks two bytes; signed15 is -2^14..2^14-1.
        // MS-RDPEGDI 2.2.2.2.1.1.1.4 defines this packed signed format.
        // https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/6c7b2a52-103c-4a7d-a2a9-997416d4a475
        if (X < -16384 || X > 16383 || Y < -16384 || Y > 16383)
        {
            return MO_RESULT_ERROR_OUT_OF_BOUNDS;
        }
        Length += MoAliceInternalDeltaSize(X) + MoAliceInternalDeltaSize(Y);
    }
    if (Length > 136)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    Result = MoAliceInternalReserveOrders(Session, 22 + Length, 1, &Data);
    if (Result)
    {
        return Result;
    }
    Data[0] = 13; // TS_STANDARD | TS_BOUNDS | TS_TYPE_CHANGE
    Data[1] = 22; // POLYLINE_ORDER
    Data[2] = 0x77; // all Polyline fields except BrushCacheEntry
    MoAliceInternalOrderBounds(Data + 3, &Bounds);
    // xStart/yStart: absolute initial point; subsequent points use deltas.
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, ((MO_UINT16)Points[0].X));
    MoMileFixedIntegerWriteLittleEndian16(Data + 14, ((MO_UINT16)Points[0].Y));
    Data[16] = 13; // R2_COPYPEN
    MoAliceInternalOrderColor(Data + 17, Color, Session->BitsPerPixel);
    Data[20] = ((MO_UINT8)Deltas); // NumDeltaEntries
    Data[21] = ((MO_UINT8)Length); // cbData: zeroBits plus encoded deltas
    // zeroBits: two bits per point.
    MoAliceInternalMemoryFill(Data + 22, 0, Masks);
    PMO_UINT8 Delta = Data + 22 + Masks;
    for (MO_UINT16 Index = 0; Index < Deltas; ++Index)
    {
        MO_UINT16 Next = (Index + 1) % PointCount;
        MO_INT32 X = ((MO_INT32)Points[Next].X) - Points[Index].X;
        MO_INT32 Y = ((MO_INT32)Points[Next].Y) - Points[Index].Y;
        if (!X)
        {
            Data[22 + Index / 4] |= 0x80 >> (2 * (Index % 4)); // zero X delta
        }
        if (!Y)
        {
            Data[22 + Index / 4] |= 0x40 >> (2 * (Index % 4)); // zero Y delta
        }
        Delta = MoAliceInternalWriteDelta(Delta, X);
        Delta = MoAliceInternalWriteDelta(Delta, Y);
    }
    return MO_RESULT_SUCCESS_OK;
}

static MO_BOOL MoAliceInternalPixelSpan(
    _Mo_In_ MO_GRAPHICS_SIZE Dimensions,
    _Mo_In_ MO_UINT32 Bytes,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride)
{
    // Both callers use three or four bytes per signed16 pixel.
    MO_UINT32 Row = ((MO_UINT32)Dimensions.Width) * Bytes;
    MO_UINTN Prefix = 0;
    MO_UINTN Required = 0;
    return Dimensions.Width > 0 &&
        Dimensions.Height > 0 &&
        Stride >= Row &&
        MoMileFixedIntegerCheckedMultiplication(
            &Prefix,
            MO_FALSE,
            Dimensions.Height - 1,
            Stride) &&
        MoMileFixedIntegerCheckedAddition(&Required, MO_FALSE, Prefix, Row) &&
        Required <= Size;
}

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
    if (!Rectangle->Size.Width || !Rectangle->Size.Height)
    {
        return MO_RESULT_SUCCESS_OK;
    }
    if (Rectangle->Position.X < 0 ||
        Rectangle->Position.Y < 0 ||
        Rectangle->Position.X + Rectangle->Size.Width > Session->Size.Width ||
        Rectangle->Position.Y + Rectangle->Size.Height > Session->Size.Height ||
        !Pixels ||
        !MoAliceInternalPixelSpan(Rectangle->Size, 3, Size, Stride))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    // Padded width <= 32768, height <= 32767, and bytes <= 3 fit UInt32.
    MO_INT32 Width = MO_GET_ALIGNED_SIZE(((MO_INT32)Rectangle->Size.Width), 4);
    MO_UINT32 Bytes = Session->BitsPerPixel / 8;
    MO_UINT32 Raster = Width * Rectangle->Size.Height * Bytes;
    if (Raster > MO_ALICE_INTERNAL_MCS_MAXIMUM - 40)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, 55 + Raster);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(
        Session,
        MO_ALICE_INTERNAL_DATA_UPDATE,
        22 + Raster);
    MoMileFixedIntegerWriteLittleEndian16(Data, 1); // UPDATETYPE_BITMAP
    MoMileFixedIntegerWriteLittleEndian16(Data + 2, 1); // numberRectangles
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 4,
        ((MO_UINT16)Rectangle->Position.X)); // destLeft
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 6,
        ((MO_UINT16)Rectangle->Position.Y)); // destTop
    // destRight/destBottom are inclusive; source width includes padding pixels.
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 8,
        ((MO_UINT16)(Rectangle->Position.X + Rectangle->Size.Width - 1)));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 10,
        ((MO_UINT16)(Rectangle->Position.Y + Rectangle->Size.Height - 1)));
    // width: source raster width, padded to a multiple of four pixels.
    MoMileFixedIntegerWriteLittleEndian16(Data + 12, ((MO_UINT16)Width));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 14,
        ((MO_UINT16)Rectangle->Size.Height)); // height
    // bitsPerPixel: the negotiated depth, not the source's BGR24 depth.
    MoMileFixedIntegerWriteLittleEndian16(Data + 16, Session->BitsPerPixel);
    MoMileFixedIntegerWriteLittleEndian16(Data + 18, 0); // flags: uncompressed
    // bitmapLength is the padded raster size, with no compression header.
    MoMileFixedIntegerWriteLittleEndian16(Data + 20, ((MO_UINT16)Raster));
    Data += 22;
    for (MO_INT16 Row = Rectangle->Size.Height; Row; --Row)
    {
        MO_CONST MO_UINT8* Source = Pixels + (Row - 1) * Stride;
        for (MO_INT32 Column = 0; Column < Width; ++Column)
        {
            if (Column >= Rectangle->Size.Width)
            {
                MoAliceInternalMemoryFill(Data, 0, Bytes);
            }
            else if (3 == Bytes)
            {
                MO_CONST MO_UINT8* Pixel = Source + 3 * Column;
                Data[0] = Pixel[0];
                Data[1] = Pixel[1];
                Data[2] = Pixel[2];
            }
            else
            {
                MO_CONST MO_UINT8* Pixel = Source + 3 * Column;
                MO_UINT32 Color =
                    Pixel[0] |
                    (((MO_UINT32)Pixel[1]) << 8) |
                    (((MO_UINT32)Pixel[2]) << 16);
                MO_UINT16 Value = MoAliceInternalColorValue(
                    Color,
                    Session->BitsPerPixel);
                Data[0] = ((MO_UINT8)Value);
                if (2 == Bytes)
                {
                    Data[1] = ((MO_UINT8)(Value >> 8));
                }
            }
            Data += Bytes;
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
    if (!Font ||
        Font->Size.Width <= 0 ||
        Font->Size.Height <= 0 ||
        !Font->Query ||
        !Scale ||
        !Cursor ||
        (!Text && Count) ||
        Cursor->Index > Count ||
        Cursor->Position.X < 0 ||
        Cursor->Position.Y < 0 ||
        Cursor->Position.Y >= Font->Size.Height ||
        Cursor->Position.X >= Font->Size.Width ||
        (Clip && !MoAliceInternalValidRectangle(Clip)))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_UINT32 CellWidth = ((MO_UINT32)Font->Size.Width) * Scale;
    MO_UINT32 LineWidth = 0;
    if (Count > MO_UINT32_MAX ||
        !MoMileFixedIntegerCheckedMultiplication32(
            &LineWidth,
            MO_FALSE,
            CellWidth,
            ((MO_UINT32)Count)))
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
    MO_RESULT Result = MoAliceInternalRequireReady(Session);
    if (Result)
    {
        return Result;
    }
    MO_ALICE_RECTANGLE Bounds = MoAliceInternalDesktopClip(Session, Clip);
    // Desktop clipping bounds these exclusive edges to 0..32767.
    MO_INT16 ClipRight = Bounds.Position.X + Bounds.Size.Width;
    MO_INT16 ClipBottom = Bounds.Position.Y + Bounds.Size.Height;
    MO_UINT16 Budget = 4096;
    // Shared cells need at most 4096 * 32767 glyph bytes, below UInt32.
    MO_UINT32 Stride = (((MO_UINT32)Font->Size.Width) + 7) / 8;
#if MO_UINTN_WIDTH < 32
    if (Stride * Font->Size.Height > MO_UINTN_MAX)
    {
        return MO_RESULT_ERROR_OUT_OF_BOUNDS;
    }
#endif
    while (Cursor->Index < Count && Budget)
    {
        // A signed16 origin plus 65535 is at or beyond the desktop right.
        // Cap only invisible offsets; cell right still fits Int32.
        MO_UINT32 Offset = ((MO_UINT32)Cursor->Index) * CellWidth;
        MO_INT32 Left = Position.X + ((MO_INT32)MO_MIN(Offset, MO_UINT16_MAX));
        MO_INT32 Right = Left + ((MO_INT32)CellWidth);
        MO_INT32 Bottom = Position.Y + ((MO_INT32)Font->Size.Height) * Scale;
        if (!Bounds.Size.Width ||
            !Bounds.Size.Height ||
            Left >= ClipRight ||
            Position.Y >= ClipBottom ||
            Right <= Bounds.Position.X ||
            Bottom <= Bounds.Position.Y)
        {
            --Budget;
            ++Cursor->Index;
            Cursor->Position.X = Cursor->Position.Y = 0;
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
            Cursor->Position.X = Cursor->Position.Y = 0;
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
                if (!(Glyph[Row * Stride + End / 8] & (0x80 >> (End % 8))))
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
                // Clip wide scaled arithmetic before constructing geometry;
                // the actual run always fits the shared desktop rectangle.
                MO_INT32 Top = Position.Y + ((MO_INT32)Row) * Scale;
                Bottom = MO_MIN(Top + Scale, ClipBottom);
                Top = MO_MAX(Top, Bounds.Position.Y);
                Right = MO_MIN(Left + ((MO_INT32)End) * Scale, ClipRight);
                MO_INT32 Start = MO_MAX(
                    Left + ((MO_INT32)Column) * Scale,
                    Bounds.Position.X);
                if (Start < Right && Top < Bottom)
                {
                    MO_ALICE_RECTANGLE Run = {0};
                    Run.Position.X = ((MO_INT16)Start);
                    Run.Position.Y = ((MO_INT16)Top);
                    Run.Size.Width = ((MO_INT16)(Right - Start));
                    Run.Size.Height = ((MO_INT16)(Bottom - Top));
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
            Cursor->Position.X = Cursor->Position.Y = 0;
            ++Cursor->Index;
        }
    }
    return MO_RESULT_SUCCESS_OK;
}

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
    // SYSPTR_DEFAULT / SYSPTR_NULL, not image-cache indices.
    return Result
        ? Result
        : MoAliceInternalSendControl(
            Session,
            MO_ALICE_INTERNAL_DATA_POINTER,
            (MO_ALICE_POINTER_DEFAULT == Pointer) ? 0x7F00 : 0);
}

MO_EXTERN_C MO_RESULT MOAPI MoAliceSetPointerShape(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_GRAPHICS_SIZE Dimensions,
    _Mo_In_ MO_GRAPHICS_POINT Hotspot,
    _Mo_In_ MO_CONST MO_UINT8* Pixels,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride)
{
    if (!Pixels ||
        Dimensions.Width > 32 ||
        Dimensions.Height > 32 ||
        Hotspot.X < 0 ||
        Hotspot.Y < 0 ||
        Hotspot.X >= Dimensions.Width ||
        Hotspot.Y >= Dimensions.Height ||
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
    // Width/height <= 32 bound output strides to 96/4 and length to 3219.
    MO_INT16 XorStride = MO_GET_ALIGNED_SIZE(Dimensions.Width * 3, 2);
    MO_INT16 AndStride = MO_GET_ALIGNED_SIZE(Dimensions.Width, 16) / 8;
    MO_INT16 Length = 19 + Dimensions.Height * (XorStride + AndStride);
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, 33 + Length);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    PMO_UINT8 Data = MoAliceInternalBeginData(
        Session,
        MO_ALICE_INTERNAL_DATA_POINTER,
        Length);
    MoAliceInternalMemoryFill(Data, 0, Length);
    // TS_COLORPOINTERATTRIBUTE: cacheIndex and padding remain zero.
    MoMileFixedIntegerWriteLittleEndian16(Data, 6); // TS_PTRMSGTYPE_COLOR
    // xPos/yPos: hotspot within the pointer image, not desktop coordinates.
    MoMileFixedIntegerWriteLittleEndian16(Data + 6, ((MO_UINT16)Hotspot.X));
    MoMileFixedIntegerWriteLittleEndian16(Data + 8, ((MO_UINT16)Hotspot.Y));
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 10,
        ((MO_UINT16)Dimensions.Width)); // width
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 12,
        ((MO_UINT16)Dimensions.Height)); // height
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 14,
        ((MO_UINT16)(AndStride * Dimensions.Height))); // lengthAndMask
    MoMileFixedIntegerWriteLittleEndian16(
        Data + 16,
        ((MO_UINT16)(XorStride * Dimensions.Height))); // lengthXorMask
    PMO_UINT8 Xor = Data + 18;
    PMO_UINT8 And = Xor + XorStride * Dimensions.Height;
    for (MO_INT16 Row = 0; Row < Dimensions.Height; ++Row)
    {
        MO_CONST MO_UINT8* Source =
            Pixels + (Dimensions.Height - 1 - Row) * Stride;
        // AND mask starts transparent, including row padding bits.
        MoAliceInternalMemoryFill(And + Row * AndStride, 255, AndStride);
        for (MO_INT16 Column = 0; Column < Dimensions.Width; ++Column)
        {
            if (Source[4 * Column + 3])
            {
                MO_CONST MO_UINT8* Pixel = Source + Column * 4;
                PMO_UINT8 Output = Xor + Row * XorStride + Column * 3;
                Output[0] = Pixel[0];
                Output[1] = Pixel[1];
                Output[2] = Pixel[2];
                And[Row * AndStride + Column / 8] &=
                    ((MO_UINT8)~(0x80 >> (Column % 8)));
            }
        }
    }
    MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    return MO_RESULT_SUCCESS_OK;
}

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
    if (!Result)
    {
        MO_UINTN Start = Session->SendCount;
        PMO_UINT8 Data = MoAliceInternalBeginData(
            Session,
            MO_ALICE_INTERNAL_DATA_SOUND,
            8);
        // Play Sound: duration in milliseconds, frequency in hertz.
        MoMileFixedIntegerWriteLittleEndian32(Data, Milliseconds);
        MoMileFixedIntegerWriteLittleEndian32(Data + 4, Frequency);
        MoAliceInternalFinishMcs(Session, Start, MO_ALICE_INTERNAL_MCS_GLOBAL);
    }
    return Result;
}

static MO_INT32 MoAliceInternalSample(
    _Mo_In_ MO_CONST MO_UINT8* Data,
    _Mo_In_ MO_UINTN Frame,
    _Mo_In_ MO_UINT16 Channels,
    _Mo_In_ MO_UINT16 Bits,
    _Mo_In_ MO_UINTN Channel)
{
    MO_UINTN Index = Frame * Channels + ((1 == Channels) ? 0 : Channel);
    if (8 == Bits)
    {
        return (((MO_INT32)Data[Index]) - 128) * 256;
    }
    MO_UINT32 Value = MoMileFixedIntegerReadLittleEndian16(Data + Index * 2);
    return (Value >= 32768) ? (((MO_INT32)Value) - 65536) : ((MO_INT32)Value);
}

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
    if (!Data ||
        !Phase ||
        !Accepted ||
        !Length ||
        !SamplesPerSecond ||
        SamplesPerSecond > 192000 ||
        (1 != Channels && 2 != Channels) ||
        (8 != BitsPerSample && 16 != BitsPerSample) ||
        *Phase >= 44100)
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MO_UINTN FrameBytes = Channels * (BitsPerSample / 8);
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
    // At most401 bounded intervals: no product of the full native input size,
    // no sample scratch, and no phase/credit mutation before both packets fit.
    MO_UINT32 Position = *Phase;
    MO_UINT32 Probe = 0;
    MO_BOOL End = MO_FALSE;
    while (Probe < 401)
    {
        MO_UINT32 Right = Position + SamplesPerSecond;
        MO_UINTN Required = (Right + 44099) / 44100;
        if (Required > Frames)
        {
            if (!Final)
            {
                break;
            }
            Right = ((MO_UINT32)(Frames * 44100));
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
            ? MO_RESULT_ERROR_INVALID_PARAMETER
            : MO_RESULT_ERROR_PENDING;
    }
    MO_UINT32 Count = (401 == Probe) ? ((Final && End) ? 399 : 400) : Probe;
    if (Session->AudioOutstanding >= Session->Configuration.AudioWindow)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    MO_UINTN Bytes = Count * 4;
    MoAliceInternalSealOrders(Session);
    Result = MoAliceInternalSpace(Session, Bytes + 62);
    if (Result)
    {
        return Result;
    }
    MO_UINTN Start = Session->SendCount;
    // Each VC message has CHANNEL_FLAG_FIRST | CHANNEL_FLAG_LAST (3).
    PMO_UINT8 Information = MoAliceInternalBeginChannel(Session, 16, 3, 16);
    MoAliceInternalMemoryFill(Information, 0, 16);
    Information[0] = MO_ALICE_INTERNAL_SOUND_WAVE; // msgType: SNDC_WAVE
    // SNDWAVINFO BodySize is PCM bytes + 8, not this VC chunk's body length.
    MoMileFixedIntegerWriteLittleEndian16(
        Information + 2,
        ((MO_UINT16)(Bytes + 8)));
    // wTimeStamp: caller's timestamp; wFormatNo: client's negotiated index.
    MoMileFixedIntegerWriteLittleEndian16(Information + 4, Timestamp);
    MoMileFixedIntegerWriteLittleEndian16(
        Information + 6,
        Session->AudioFormat);
    Information[8] = Session->AudioNext; // cBlockNo
    MoAliceInternalFinishMcs(Session, Start, Session->AudioChannel);
    Information = Session->Configuration.SendBuffer + Start + 22;
    Start = Session->SendCount;
    PMO_UINT8 Wave = MoAliceInternalBeginChannel(
        Session,
        ((MO_UINT32)Bytes),
        3,
        Bytes);
    MoAliceInternalMemoryFill(Wave, 0, 4); // SNDWAV pad: not PCM or SNDPROLOG
    Position = *Phase;
    for (MO_UINT32 Index = 0; Index < Count; ++Index)
    {
        MO_UINT32 Right = Position + SamplesPerSecond;
        if ((Right + 44099) / 44100 > Frames)
        {
            Right = ((MO_UINT32)(Frames * 44100));
        }
        // WaveInfo contains the first PCM frame. Wave starts with four zeros.
        PMO_UINT8 Output = Index ? (Wave + 4 * Index) : (Information + 12);
        if (Direct)
        {
            MO_CONST MO_UINT8* Source = Data + Index * 4;
            Output[0] = Source[0];
            Output[1] = Source[1];
            Output[2] = Source[2];
            Output[3] = Source[3];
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
                            ((MO_UINT32)((Frame + 1) * 44100)),
                            Right);
                        Sum += ((MO_INT64)MoAliceInternalSample(
                            Data,
                            Frame,
                            Channels,
                            BitsPerSample,
                            Channel)) *
                            (Next - Left);
                        Left = Next;
                    }
                    Value = ((MO_INT32)(Sum / (Right - Position)));
                }
                MoMileFixedIntegerWriteLittleEndian16(
                    Output + 2 * Channel,
                    ((MO_UINT16)Value));
            }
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
    Result = MoAliceInternalSendAudioControl(
        Session,
        MO_ALICE_INTERNAL_SOUND_CLOSE);
    if (!Result)
    {
        Session->Flags &= ~MO_ALICE_INTERNAL_SESSION_AUDIO_OPEN;
    }
    return Result;
}

static MO_RESULT MoAliceInternalInput(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    MO_UINT16 Count = MoAliceInternalRead16(&Reader);
    MoAliceInternalTake(&Reader, 2);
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
            MO_ALICE_EVENT Event = {0};
            Event.Type = MO_ALICE_EVENT_INPUT;
            Event.Payload.Input.Time = MoMileFixedIntegerReadLittleEndian32(
                Data);
            Event.Payload.Input.Message = Message;
            Event.Payload.Input.Flags = MoMileFixedIntegerReadLittleEndian16(
                Data + 6);
            Event.Payload.Input.First = MoMileFixedIntegerReadLittleEndian16(
                Data + 8);
            Event.Payload.Input.Second = MoMileFixedIntegerReadLittleEndian16(
                Data + 10);
            MoAliceInternalNotify(Session, &Event);
        }
    }
    return MO_RESULT_SUCCESS_OK;
}

static MO_RESULT MoAliceInternalDataPdu(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_ALICE_INTERNAL_READER Reader)
{
    MO_CONST MO_UINT8* Header = MoAliceInternalTake(&Reader, 12);
    // compressedType: reject PACKET_COMPRESSED, not unused hint bits.
    if (!Header || (Header[9] & 0x20))
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINT8 Type = Header[8];
    switch (Type)
    {
    case MO_ALICE_INTERNAL_DATA_INPUT:
        return MoAliceInternalInput(Session, Reader);
    case MO_ALICE_INTERNAL_DATA_CONTROL:
    {
        MO_UINT16 Action = MoAliceInternalRead16(&Reader);
        if (!Reader.Valid)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        // CTRLACTION_REQUEST_CONTROL -> CTRLACTION_GRANTED_CONTROL.
        return (1 == Action)
            ? MoAliceInternalSendControl(
                Session,
                MO_ALICE_INTERNAL_DATA_CONTROL,
                2)
            : MO_RESULT_SUCCESS_OK;
    }
    case MO_ALICE_INTERNAL_DATA_FONT_LIST:
        if (MO_ALICE_INTERNAL_PHASE_FINALIZE == Session->Phase)
        {
            MoAliceInternalTake(&Reader, 4);
            MO_UINT16 Flags = MoAliceInternalRead16(&Reader);
            if (!Reader.Valid)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            if (Flags & 2) // FONTLIST_LAST
            {
                return MoAliceInternalActivate(Session);
            }
        }
        break;
    case MO_ALICE_INTERNAL_DATA_REFRESH:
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
    case MO_ALICE_INTERNAL_DATA_SHUTDOWN:
        return MoAliceInternalSendControl(
            Session,
            MO_ALICE_INTERNAL_DATA_DENIED,
            0);
    default:
        break;
    }
    return MO_RESULT_SUCCESS_OK;
}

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
        MO_UINT16 Type = MoAliceInternalRead16(&Reader) & 15;
        MoAliceInternalTake(&Reader, 2);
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
        case 3: // PDUTYPE_CONFIRMACTIVEPDU
            Result = MoAliceInternalConfirmActive(Session, Pdu);
            break;
        case 7: // PDUTYPE_DATAPDU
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
    MoAliceInternalTake(&Packet, 7);
    if (MO_ALICE_INTERNAL_PHASE_CONNECT == Session->Phase)
    {
        return MoAliceInternalConnectInitial(Session, Packet);
    }
    MO_CONST MO_UINT8* Opcode = MoAliceInternalTake(&Packet, 1);
    if (!Opcode)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINT8 Choice = *Opcode >> 2;
    switch (Choice)
    {
    case 1: // MCS erectDomainRequest
        return (MO_ALICE_INTERNAL_PHASE_ATTACH == Session->Phase)
            ? MO_RESULT_SUCCESS_OK
            : MO_ALICE_RESULT_PROTOCOL_ERROR;
    case 10: // MCS attachUserRequest
        if (MO_ALICE_INTERNAL_PHASE_ATTACH == Session->Phase)
        {
            PMO_UINT8 Data = Session->Configuration.SendBuffer;
            // Zero fill supplies reserved bytes and result=rt-successful (0).
            MoAliceInternalMemoryFill(Data, 0, 11);
            Data[0] = 3; // TPKT version
            Data[3] = 11; // TPKT length: TPKT 4 + X.224 3 + MCS 4
            Data[4] = 2; // X.224 length indicator
            Data[5] = 0xF0; // X.224 Data TPDU
            Data[6] = 0x80; // X.224 EOT
            Data[7] = 0x2E; // MCS attachUserConfirm, initiator present
            Data[10] = 1; // initiator: 1002-1001
            Session->SendCount = 11;
            Session->Phase = MO_ALICE_INTERNAL_PHASE_INFORMATION;
            return MO_RESULT_SUCCESS_OK;
        }
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    case 14: // MCS channelJoinRequest
    {
        if (Session->Phase < MO_ALICE_INTERNAL_PHASE_INFORMATION)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        MO_CONST MO_UINT8* Request = MoAliceInternalTake(&Packet, 4);
        if (!Request)
        {
            return MO_ALICE_RESULT_PROTOCOL_ERROR;
        }
        PMO_UINT8 Data = Session->Configuration.SendBuffer;
        // Zero fill supplies reserved bytes and result=rt-successful (0).
        MoAliceInternalMemoryFill(Data, 0, 15);
        Data[0] = 3; // TPKT version
        Data[3] = 15; // TPKT length: TPKT 4 + X.224 3 + MCS 8
        Data[4] = 2; // X.224 length indicator
        Data[5] = 0xF0; // X.224 Data TPDU
        Data[6] = 0x80; // X.224 EOT
        Data[7] = 0x3E; // MCS channelJoinConfirm, channelId present
        Data[10] = 1; // initiator: 1002-1001
        Data[11] = Request[2]; // requested: big-endian channel ID
        Data[12] = Request[3];
        Data[13] = Request[2]; // channelId: same channel as requested
        Data[14] = Request[3];
        Session->SendCount = 15;
        return MO_RESULT_SUCCESS_OK;
    }
    case 8: // MCS disconnectProviderUltimatum
        return (MO_ALICE_INTERNAL_PHASE_ATTACH != Session->Phase)
            ? MO_ALICE_RESULT_CLOSED
            : MO_ALICE_RESULT_PROTOCOL_ERROR;
    case 25: // MCS sendDataRequest
        break;
    default:
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    if (Session->Phase < MO_ALICE_INTERNAL_PHASE_INFORMATION)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MoAliceInternalTake(&Packet, 2);
    MO_CONST MO_UINT8* ChannelBytes = MoAliceInternalTake(&Packet, 2);
    MoAliceInternalTake(&Packet, 1);
    MO_UINTN Length = MoAliceInternalReadPer(&Packet);
    MO_CONST MO_UINT8* Data = MoAliceInternalTake(&Packet, Length);
    if (!Packet.Valid)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    MO_UINT16 Channel = MoMileFixedIntegerReadBigEndian16(ChannelBytes);
    MO_ALICE_INTERNAL_READER Payload = MoAliceInternalView(Data, Length);
    if (MO_ALICE_INTERNAL_MCS_GLOBAL == Channel)
    {
        if (MO_ALICE_INTERNAL_PHASE_INFORMATION == Session->Phase)
        {
            MO_UINT16 Flags = MoAliceInternalRead16(&Payload);
            if (!Payload.Valid)
            {
                return MO_ALICE_RESULT_PROTOCOL_ERROR;
            }
            // Basic Security flags: SEC_INFO_PKT, not a Share Data type.
            return (Flags & 0x40)
                ? MoAliceInternalDemandActive(Session)
                : MO_RESULT_SUCCESS_OK;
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
    if (Flags & MO_ALICE_INTERNAL_CHANNEL_COMPRESSED || Length - 8 > 1600)
    {
        return MO_ALICE_RESULT_PROTOCOL_ERROR;
    }
    return (Channel == Session->ClipboardChannel)
        ? MoAliceInternalClipboardReceive(Session, Data + 8, Length - 8, Flags)
        : MoAliceInternalAudioReceive(Session, Data + 8, Length - 8, Flags);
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
    Session->SendPosition = Session->SendCount = 0;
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
            if (3 != Data[0] || Target < 7)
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
                Session->ReceiveCount = Session->ReceivePosition = 0;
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
        ((MO_UINTN)First),
        FirstSize) &&
        MoMileFixedIntegerCheckedAddition(
            &SecondEnd,
            MO_FALSE,
            ((MO_UINTN)Second),
            SecondSize) &&
        (((MO_UINTN)First) >= SecondEnd || ((MO_UINTN)Second) >= FirstEnd);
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
    if (!Storage ||
        ((MO_UINTN)Storage) % MO_POINTER_SIZE ||
        !Configuration ||
        !Configuration->Read ||
        !Configuration->Write ||
        !Configuration->ReceiveBuffer ||
        !Configuration->SendBuffer ||
        Configuration->ReceiveCapacity < 4 ||
        Configuration->SendCapacity < 3252 ||
        Configuration->AudioWindow > 8 ||
        !MoAliceInternalDisjoint(
            Storage,
            sizeof(*Storage),
            Configuration,
            sizeof(*Configuration)) ||
        !MoAliceInternalDisjoint(
            Storage,
            sizeof(*Storage),
            Configuration->ReceiveBuffer,
            Configuration->ReceiveCapacity) ||
        !MoAliceInternalDisjoint(
            Storage,
            sizeof(*Storage),
            Configuration->SendBuffer,
            Configuration->SendCapacity) ||
        !MoAliceInternalDisjoint(
            Configuration->ReceiveBuffer,
            Configuration->ReceiveCapacity,
            Configuration->SendBuffer,
            Configuration->SendCapacity))
    {
        return MO_RESULT_ERROR_INVALID_PARAMETER;
    }
    MoAliceInternalMemoryFill(Storage, 0, sizeof(*Storage));
    MO_ALICE_SESSION_HANDLE Value = ((MO_ALICE_SESSION_HANDLE)Storage);
    Value->Configuration = *Configuration;
    if (!Value->Configuration.AudioWindow)
    {
        Value->Configuration.AudioWindow = 8;
    }
    Value->AudioNext = 1;
    Value->Phase = MO_ALICE_INTERNAL_PHASE_CONNECTION;
    *Session = Value;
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
    MO_ALICE_CAPABILITIES Value = {0};
    if (Session && !Session->Failure)
    {
        Value.Flags = (Session->SendCount > Session->SendPosition)
            ? MO_ALICE_CAPABILITY_WANTS_WRITE
            : 0;
        if (MO_ALICE_INTERNAL_PHASE_READY == Session->Phase)
        {
            Value.Flags |=
                MO_ALICE_CAPABILITY_READY |
                ((Session->AudioChannel &&
                    MO_ALICE_INTERNAL_AUDIO_AVAILABLE == Session->AudioStage)
                    ? MO_ALICE_CAPABILITY_AUDIO
                    : 0) |
                ((Session->Flags & MO_ALICE_INTERNAL_SESSION_BEEP)
                    ? MO_ALICE_CAPABILITY_BEEP
                    : 0) |
                ((Session->Flags & MO_ALICE_INTERNAL_SESSION_POINTER_SHAPE)
                    ? MO_ALICE_CAPABILITY_POINTER_SHAPE
                    : 0) |
                (Session->ClipboardChannel ? MO_ALICE_CAPABILITY_CLIPBOARD : 0);
            Value.Size = Session->Size;
            Value.BitsPerPixel = Session->BitsPerPixel;
        }
    }
    return Value;
}
