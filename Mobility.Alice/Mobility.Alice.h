/*
 * PROJECT:    Mobility
 * FILE:       Mobility.Alice.h
 * PURPOSE:    Definition for Mobility Alice
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#ifndef MOBILITY_ALICE
#define MOBILITY_ALICE

#include <Mile.Mobility.Portable.Types.h>
#include <Mobility.Graphics.Core.h>

/**
 * @brief Borrowed connection; handle copies share state, not ownership.
 */
typedef struct _MO_ALICE_SESSION* MO_ALICE_SESSION_HANDLE;

/**
 * @brief Private storage. Use matching headers/library and this type's size.
 *        Honor its alignment; never clone a live connection.
 */
typedef struct MO_DECLSPEC_ALIGN(MO_POINTER_SIZE) _MO_ALICE_SESSION_STORAGE
{
    /**
     * @note Current 32/64-bit layouts require 168/240 bytes, respectively.
     */
    MO_UINT8 Reserved[96 + 18 * MO_POINTER_SIZE];
} MO_ALICE_SESSION_STORAGE, *PMO_ALICE_SESSION_STORAGE;

// Keep the existing x64 embedding within its 256-byte storage budget.
#if MO_POINTER_SIZE == 8
MO_C_STATIC_ASSERT(sizeof(MO_ALICE_SESSION_STORAGE) <= 256);
#endif

#define MO_ALICE_RESULT_CLOSED ((MO_RESULT)0x8004A001)
#define MO_ALICE_RESULT_PROTOCOL_ERROR ((MO_RESULT)0x8004A002)
#define MO_ALICE_RESULT_SECURITY_REQUIRED ((MO_RESULT)0x8004A003)
#define MO_ALICE_RESULT_CALLBACK_ERROR ((MO_RESULT)0x8004A004)

// MoAliceDispatch Mode selectors; not combinable flags.
#define MO_ALICE_DISPATCH_SEND_ONLY 0
#define MO_ALICE_DISPATCH_SEND_RECEIVE 1

// MO_ALICE_EVENT.Type selects the active Payload member, if any.
#define MO_ALICE_EVENT_READY 1
#define MO_ALICE_EVENT_INPUT 2
#define MO_ALICE_EVENT_REPAINT 3
#define MO_ALICE_EVENT_PRIMARY_ORDERS 4
#define MO_ALICE_EVENT_CLIPBOARD_CHANGED 5
#define MO_ALICE_EVENT_CLIPBOARD_TEXT 6
#define MO_ALICE_EVENT_CLIPBOARD_SENT 7
#define MO_ALICE_EVENT_AUDIO_CHANGED 8
#define MO_ALICE_EVENT_AUDIO_CONFIRMED 9

// INPUT Payload.Input.Message selectors. SYNCHRONIZE reports toggle-key state,
// not display/transport synchronization; First/Second hold its low/high words.
#define MO_ALICE_INPUT_SYNCHRONIZE 0
#define MO_ALICE_INPUT_SCANCODE 4
#define MO_ALICE_INPUT_UNICODE 5
#define MO_ALICE_INPUT_POINTER 0x8001

// Keyboard Payload.Input.Flags; First is a scancode or one UTF-16 unit.
// EXTENDED marks an extended scancode; RELEASE distinguishes key-up.
#define MO_ALICE_KEYBOARD_EXTENDED 0x0100
#define MO_ALICE_KEYBOARD_RELEASE 0x8000

// Pointer Payload.Input.Flags; First/Second are X/Y. A button flag plus DOWN
// means press; the same button flag without DOWN means release. WHEEL carries
// rotation in the low flag bits, not in First/Second.
#define MO_ALICE_POINTER_WHEEL 0x0200
#define MO_ALICE_POINTER_MOVE 0x0800
#define MO_ALICE_POINTER_LEFT_BUTTON 0x1000
#define MO_ALICE_POINTER_RIGHT_BUTTON 0x2000
#define MO_ALICE_POINTER_MIDDLE_BUTTON 0x4000
#define MO_ALICE_POINTER_DOWN 0x8000

// CLIPBOARD_TEXT Payload.Clipboard.Flags, not input or wire-fragment flags.
// BEGIN starts a reply, zero marks data spans; commit only on successful END.
#define MO_ALICE_CLIPBOARD_BEGIN 1
#define MO_ALICE_CLIPBOARD_END 2

// MoAliceOperateRectangle Operation selectors; not arbitrary ROP3 values.
#define MO_ALICE_DESTINATION_BLACK 0
#define MO_ALICE_DESTINATION_INVERT 0x55
#define MO_ALICE_DESTINATION_UNCHANGED 0xAA
#define MO_ALICE_DESTINATION_WHITE 0xFF

// MoAliceSetSystemPointer appearance selectors, not pointer input flags.
#define MO_ALICE_POINTER_HIDDEN 0
#define MO_ALICE_POINTER_DEFAULT 1

/**
 * @brief Exclusive rectangle using shared signed16 position and size.
 *        Negative dimensions are invalid; a zero dimension is empty.
 */
typedef struct _MO_ALICE_RECTANGLE
{
    MO_GRAPHICS_POINT Position;
    MO_GRAPHICS_SIZE Size;
} MO_ALICE_RECTANGLE, *PMO_ALICE_RECTANGLE;

/**
 * @brief First unaccepted unit/pixel. Zero for new text; preserve to continue.
 */
typedef struct _MO_ALICE_TEXT_CURSOR
{
    MO_UINTN Index;
    /**
     * @remarks X is glyph column, Y is glyph row.
     */
    MO_GRAPHICS_POINT Position;
} MO_ALICE_TEXT_CURSOR, *PMO_ALICE_TEXT_CURSOR;

#define MO_ALICE_CAPABILITY_READY 0x0001
#define MO_ALICE_CAPABILITY_WANTS_WRITE 0x0002
#define MO_ALICE_CAPABILITY_AUDIO 0x0004
#define MO_ALICE_CAPABILITY_BEEP 0x0008
#define MO_ALICE_CAPABILITY_CLIPBOARD 0x0010
#define MO_ALICE_CAPABILITY_POINTER_SHAPE 0x0020

/**
 * @brief Value snapshot, not an operation permit or TX/credit guarantee.
 *        Flags uses MO_ALICE_CAPABILITY_* macros. Dimensions/depth are zero
 *        until READY; only WANTS_WRITE can be set before activation.
 */
typedef struct _MO_ALICE_CAPABILITIES
{
    MO_UINT16 Flags;
    /**
     * @note Ready desktop dimensions: 1..32767.
     */
    MO_GRAPHICS_SIZE Size;
    MO_UINT16 BitsPerPixel;
} MO_ALICE_CAPABILITIES, *PMO_ALICE_CAPABILITIES;

/**
 * @brief Synchronous event; MO_ALICE_EVENT_* Type selects its Payload member.
 *        Input/PrimaryOrders/AudioConfirmed match their event Types; Clipboard
 *        belongs only to ClipboardText. All other Types have no payload.
 *        Descriptors are inline, but Data/Support expire on callback return.
 */
typedef struct _MO_ALICE_EVENT
{
    MO_UINT32 Type;
    union
    {
        /**
         * @brief Slow-path input, preserving protocol units and flag meanings.
         */
        struct
        {
            MO_UINT32 Time;
            MO_UINT16 Message;
            MO_UINT16 Flags;
            MO_UINT16 First;
            MO_UINT16 Second;
        } Input;
        /**
         * @brief Pre-Ready hints; Support is null or borrows 32 callback bytes.
         */
        struct
        {
            MO_CONST MO_UINT8* Support;
            MO_UINT16 Flags;
            MO_UINT16 ExtendedFlags;
        } PrimaryOrders;
        /**
         * @brief Borrowed raw UTF16LE span; commit only on successful End.
         */
        struct
        {
            MO_CONST MO_UINT8* Data;
            MO_UINTN Length;
            MO_UINT32 TotalLength;
            MO_RESULT Result;
            MO_UINT32 Flags;
        } Clipboard;
        /**
         * @brief Reported block and client milliseconds modulo 65536.
         *        Progress is not physical completion or a sample clock.
         */
        struct
        {
            MO_UINT16 Timestamp;
            MO_UINT8 BlockId;
        } AudioConfirmed;
    } Payload;
} MO_ALICE_EVENT, *PMO_ALICE_EVENT;

/**
 * @brief Short reads allowed; adopt Transferred only on OK, OK/0 means wait.
 *        Buffers expire on return. No recursive Dispatch/Initialize.
 * @param Context Caller transport context.
 * @param Buffer Borrowed destination, not retained after callback return.
 * @param Capacity Maximum writable bytes.
 * @param Transferred Receives bytes actually read, never above Capacity.
 * @return OK, PENDING, MO_ALICE_RESULT_CLOSED for EOF, or transport error.
 */
typedef MO_RESULT (MOAPI* MO_ALICE_READ_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER Context,
    _Mo_Out_ MO_POINTER Buffer,
    _Mo_In_ MO_UINTN Capacity,
    _Mo_Out_ PMO_UINTN Transferred);

/**
 * @brief Short writes allowed; adopt Transferred only on OK, OK/0 means wait.
 *        Buffer expires on return. No recursive Dispatch/Initialize.
 * @param Context Caller transport context.
 * @param Buffer Borrowed source, not retained after callback return.
 * @param Length Maximum readable bytes.
 * @param Transferred Receives bytes actually accepted, never above Length.
 * @return OK, PENDING, MO_ALICE_RESULT_CLOSED, or another transport error.
 */
typedef MO_RESULT (MOAPI* MO_ALICE_WRITE_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER Context,
    _Mo_In_ MO_CONSTANT_POINTER Buffer,
    _Mo_In_ MO_UINTN Length,
    _Mo_Out_ PMO_UINTN Transferred);

/**
 * @brief Optional synchronous event; payload views expire on return.
 * @param Context Caller event context.
 * @param Session Borrowed connection; Ready handlers may query/queue work.
 * @param Event Borrowed event; no recursive Dispatch/Initialize is permitted.
 */
typedef MO_VOID (MOAPI* MO_ALICE_EVENT_CALLBACK)(
    _Mo_In_Opt_ MO_POINTER Context,
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_EVENT* Event);

/**
 * @brief Copied values; references outlive connection. Disjoint Storage/RX/TX.
 *        RX >= 4, TX >= 3252. RX must fit peer TPKTs. AudioWindow 0 means 8.
 */
typedef struct _MO_ALICE_CONFIGURATION
{
    MO_ALICE_READ_CALLBACK Read;
    MO_ALICE_WRITE_CALLBACK Write;
    MO_POINTER TransportContext;
    MO_ALICE_EVENT_CALLBACK Event;
    MO_POINTER EventContext;
    PMO_UINT8 ReceiveBuffer;
    MO_UINTN ReceiveCapacity;
    PMO_UINT8 SendBuffer;
    MO_UINTN SendCapacity;
    MO_UINT8 AudioWindow;
} MO_ALICE_CONFIGURATION, *PMO_ALICE_CONFIGURATION;

/**
 * @brief Borrows typed storage without I/O; failure clears *Session.
 * @param Session Receives the non-owning connection handle; cannot be null.
 * @param Storage Aligned caller storage, not an active connection copy.
 * @param Configuration Copied configuration; must not overlap Storage.
 * @return OK, or INVALID_PARAMETER without initializing a connection.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceInitialize(
    _Mo_Out_ MO_ALICE_SESSION_HANDLE* Session,
    _Mo_Out_ PMO_ALICE_SESSION_STORAGE Storage,
    _Mo_In_ MO_CONST MO_ALICE_CONFIGURATION* Configuration);

/**
 * @brief Sends entry batch; SendReceive then processes at most one TPKT.
 *        Short I/O preserves progress. Real driver failures latch.
 * @param Session Borrowed connection, externally serialized.
 * @param Mode MO_ALICE_DISPATCH_* selector; SEND_ONLY never reads.
 *             SEND_RECEIVE prioritizes pending output.
 * @return OK for progress/drain, PENDING for wait, or a latched driver error.
 *         Invalid arguments perform no I/O and do not latch a failure.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceDispatch(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Mode);

/**
 * @brief I/O-free independent snapshot; null/failed handles return zeros.
 * @param Session Borrowed connection, or null.
 * @return A value snapshot; availability does not guarantee TX or credits.
 */
MO_EXTERN_C MO_ALICE_CAPABILITIES MOAPI MoAliceGetCapabilities(
    _Mo_In_ MO_ALICE_SESSION_HANDLE Session);

/**
 * @brief Atomic fill/original-edge outline; optional Clip intersects desktop.
 * @param Session Ready connection; no implicit I/O.
 * @param Rectangle Exclusive rectangle, copied into drawing orders.
 * @param Color Foreground 0x00RRGGBB.
 * @param Filled True for fill, false for one-pixel original-edge outline.
 * @param Clip Optional exclusive clipping rectangle; null means desktop.
 * @return OK, PENDING with no new shape accepted, or a parameter/state error.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_BOOL Filled,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip);

/**
 * @brief Atomic DstBlt; unchanged queues nothing. No implicit I/O.
 * @param Session Ready connection.
 * @param Rectangle Exclusive destination rectangle.
 * @param Operation One of the four MO_ALICE_DESTINATION_* selectors.
 * @param Clip Optional exclusive clipping rectangle.
 * @return OK, atomic PENDING, or a parameter/state error.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceOperateRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Operation,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip);

/**
 * @brief Atomic inline PatBlt, without a retained brush or input pointer.
 * @param Session Ready connection.
 * @param Rectangle Exclusive destination rectangle.
 * @param Foreground RGB color selected by a one bit.
 * @param Background RGB color selected by a zero bit.
 * @param Rows Eight readable top-down bytes, bit7 left; borrowed for this call.
 * @param Origin Signed pixel origin, interpreted modulo eight on both axes.
 * @param Clip Optional exclusive clipping rectangle.
 * @return OK, atomic PENDING, or a parameter/state error; no implicit I/O.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceFillPatternRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_UINT32 Foreground,
    _Mo_In_ MO_UINT32 Background,
    _Mo_In_ MO_CONST MO_UINT8* Rows,
    _Mo_In_ MO_GRAPHICS_POINT Origin,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip);

/**
 * @brief Existing client-screen copy; clips source/destination together.
 * @param Session Ready connection; no local framebuffer is accessed.
 * @param Rectangle Exclusive destination rectangle; overlap is permitted.
 * @param Source Source point corresponding to the unclipped destination.
 * @param Clip Optional exclusive destination clip.
 * @return OK, atomic PENDING, or a parameter/state error; no implicit I/O.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceCopyRectangle(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_ MO_CONST MO_GRAPHICS_POINT* Source,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip);

/**
 * @brief Atomic open/closed path; no splitting, filling or software fallback.
 * @param Session Ready connection.
 * @param Points Native signed16 points, borrowed only during this call.
 * @param Count At most 256 open or 255 closed points.
 * @param Color Foreground 0x00RRGGBB.
 * @param Closed True to add the last-to-first segment, not polygon fill.
 * @param Clip Optional exclusive clip; clipping does not alter delta limits.
 * @return OK, atomic PENDING, or a parameter/state/encoding-size error.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawPolyline(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONST MO_GRAPHICS_POINT* Points,
    _Mo_In_ MO_UINTN Count,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_BOOL Closed,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip);

/**
 * @brief Copies top-down BGR24; one uncompressed update, no clipping/tiling.
 * @param Session Ready connection; no implicit I/O.
 * @param Rectangle Exclusive destination, wholly within the desktop.
 * @param Pixels Source pixels, reusable after successful encoding.
 * @param Size Readable source bytes; last-row padding need not be readable.
 * @param Stride Source row stride in bytes.
 * @return OK, atomic PENDING, or a parameter/state/permanent-size error.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawBitmap(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_ALICE_RECTANGLE* Rectangle,
    _Mo_In_Opt_ MO_CONST MO_UINT8* Pixels,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride);

/**
 * @brief Transparent native16 text; at most 4096 pixel checks/Query work.
 *        Keep parameters/cursor across PENDING; OK may be incomplete.
 * @param Session Ready connection; no implicit I/O.
 * @param Font Actual stable descriptor/glyphs borrowed through continuation.
 * @param Position Signed pixel origin, copied by value.
 * @param Text Native16 units, including NUL/surrogates without decoding.
 * @param Count Explicit unit count, not a terminator-based length.
 * @param Color Foreground 0x00RRGGBB; zero glyph bits are transparent.
 * @param Scale Positive integer pixel scale.
 * @param Clip Optional exclusive clip, stable across continuation.
 * @param Cursor Zero for new work; retain Index/Position after each call.
 * @return OK may finish only a slice; PENDING can follow accepted runs.
 *         Other results report invalid parameters, state or size limits.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceDrawText(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_CONST MO_GRAPHICS_BITMAP_FONT* Font,
    _Mo_In_ MO_GRAPHICS_POINT Position,
    _Mo_In_Opt_ MO_CONSTANT_WIDE_STRING Text,
    _Mo_In_ MO_UINTN Count,
    _Mo_In_ MO_UINT32 Color,
    _Mo_In_ MO_UINT16 Scale,
    _Mo_In_Opt_ MO_CONST MO_ALICE_RECTANGLE* Clip,
    _Mo_InOut_ PMO_ALICE_TEXT_CURSOR Cursor);

/**
 * @brief Appearance only, independent of custom shape negotiation.
 * @param Session Ready connection.
 * @param Pointer MO_ALICE_POINTER_DEFAULT or MO_ALICE_POINTER_HIDDEN.
 *                Appearance only; does not warp the pointer position.
 * @return OK, atomic PENDING, or a parameter/state error; no implicit I/O.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceSetSystemPointer(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 Pointer);

/**
 * @brief Atomic top-down BGRA copy; 1..32 dimensions, any nonzero alpha opaque.
 * @param Session Ready connection with negotiated POINTER_SHAPE capability.
 * @param Dimensions Shape size, 1..32 pixels on both axes, copied by value.
 * @param Hotspot Nonnegative pixel position inside the shape, copied by value.
 * @param Pixels Top-down BGRA, reusable after successful encoding.
 * @param Size Readable source bytes, including only actual last-row pixels.
 * @param Stride Source row stride in bytes.
 * @return OK, atomic PENDING, or a parameter/state/unsupported error.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceSetPointerShape(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_GRAPHICS_SIZE Dimensions,
    _Mo_In_ MO_GRAPHICS_POINT Hotspot,
    _Mo_In_ MO_CONST MO_UINT8* Pixels,
    _Mo_In_ MO_UINTN Size,
    _Mo_In_ MO_UINTN Stride);

/**
 * @brief Borrows native16 text until replacement/withdrawal/teardown, not Sent.
 *        Nonnull/count0 offers empty; null/count0 withdraws. PENDING keeps old.
 * @param Session Ready connection with an actual clipboard channel.
 * @param Text Published source, stable through the complete borrowed lifetime.
 * @param Count Units excluding the generated NUL; entire reply must fit TX.
 * @return OK accepts the new borrow; PENDING/errors retain the old source.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceWriteClipboard(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_Opt_ MO_CONSTANT_WIDE_STRING Text,
    _Mo_In_ MO_UINTN Count);

/**
 * @brief Explicit single outstanding read through Begin/span/End events.
 * @param Session Ready connection with a remote Unicode-text offer.
 * @param MaximumBytes Positive byte limit, including any incoming terminator.
 * @return OK, PENDING for TX/read-slot wait, or a parameter/state/offer error.
 *         A successful request owns its slot until End or connection teardown.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceRequestClipboardText(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT32 MaximumBytes);

/**
 * @brief UInt16 metadata, including zero; no samples, clock or playback ACK.
 * @param Session Ready connection with negotiated Beep capability.
 * @param Frequency Original frequency value, including zero.
 * @param Milliseconds Original duration value, including zero.
 * @return OK, atomic PENDING, or a state/unsupported error; no implicit I/O.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceBeep(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session,
    _Mo_In_ MO_UINT16 Frequency,
    _Mo_In_ MO_UINT16 Milliseconds);

/**
 * @brief Real PCM 1..192000Hz/mono-stereo/u8-s16 to CD stereo/s16 in TX.
 *        Keep Phase and suffix. Accepted is source bytes, possibly 0 on OK.
 *        PENDING changes no progress. Final denotes the real source end.
 * @param Session Ready and trained PCM connection; no implicit I/O.
 * @param SamplesPerSecond Actual source rate, 1..192000.
 * @param Channels Source mono or interleaved L/R stereo.
 * @param BitsPerSample Source unsigned8 or signed16 LE.
 * @param Data Source bytes, not retained after this call.
 * @param Length Positive whole-source-frame byte length.
 * @param Phase Caller fraction below 44100; zero for an independent new source.
 * @param Final Span contains the actual end; never requests silence padding.
 * @param Timestamp Caller-supplied modulo-65536 millisecond metadata.
 * @param Accepted Reset to zero; on OK receives whole accepted source bytes.
 * @return OK queues one atomic WaveInfo/Wave pair; PENDING consumes nothing.
 *         Other results report parameters, state, negotiation or size errors.
 */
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
    _Mo_Out_ PMO_UINTN Accepted);

/**
 * @brief Waits for reported progress before Close; never cancels/resets IDs.
 * @param Session Ready and trained PCM connection; no implicit I/O.
 * @return OK if already stopped or Close queued; PENDING for credits/TX.
 *         Other results report unavailable state or negotiation.
 */
MO_EXTERN_C MO_RESULT MOAPI MoAliceCloseAudio(
    _Mo_InOut_ MO_ALICE_SESSION_HANDLE Session);

#endif // !MOBILITY_ALICE
