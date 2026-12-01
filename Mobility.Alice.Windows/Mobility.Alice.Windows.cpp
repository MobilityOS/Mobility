/*
 * PROJECT:    Mobility
 * FILE:       Mobility.Alice.Windows.cpp
 * PURPOSE:    Implementation for Mobility.Alice.Windows
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#include <Mile.Mobility.Portable.Types.h>

#define _WINSOCKAPI_
#include <Windows.h>
#include <WinSock2.h>
#pragma comment(lib, "Ws2_32.lib")

#include <Mile.Helpers.CppBase.h>
#include <Mile.Project.Version.h>

#define MOBILITY_ALICE_VERSION_UTF8_STRING \
    MILE_PROJECT_VERSION_UTF8_STRING " (Build " \
    MILE_PROJECT_MACRO_TO_UTF8_STRING(MILE_PROJECT_VERSION_BUILD) ")"

#include <Mobility.Alice.h>
#include <Mobility.BitmapFont.LaffStd.h>

#include "HelloWorldAudioData.h"

#include <cstdio>
#include <cstring>
#include <cwchar>

// Keyboard Set 1 scancodes used by the interactive Metro tiles and toggles.

#define DEMO_SCANCODE_W 0x11
#define DEMO_SCANCODE_E 0x12
#define DEMO_SCANCODE_I 0x17
#define DEMO_SCANCODE_P 0x19
#define DEMO_SCANCODE_C 0x2E
#define DEMO_SCANCODE_V 0x2F
#define DEMO_SCANCODE_B 0x30

// Metro palette (0x00RRGGBB), pointer modes, and paint pipeline step count.

#define DEMO_COLOR_CANVAS 0x1D1D1D
#define DEMO_COLOR_CARD 0x252526
#define DEMO_COLOR_BORDER 0x3E3E42
#define DEMO_COLOR_DIVIDER 0x3A3A3A
#define DEMO_COLOR_ACCENT 0x00ABA9
#define DEMO_COLOR_ACCENT_DARK 0x163236
#define DEMO_COLOR_WHITE 0xFFFFFF
#define DEMO_COLOR_MUTED 0xB8C4D0
#define DEMO_COLOR_HIGHLIGHT 0x4CC2FF

#define DEMO_POINTER_MODE_DEFAULT 0
#define DEMO_POINTER_MODE_CUSTOM 1
#define DEMO_POINTER_MODE_HIDDEN 2

// Retained-surface dirty flags; full redraw occurs only on READY or REPAINT.

#define DEMO_DIRTY_FULL 0x01
#define DEMO_DIRTY_SELECTION 0x02
#define DEMO_DIRTY_SHOWCASE_INVERT 0x04
#define DEMO_DIRTY_SHOWCASE_CAPTION 0x08
#define DEMO_DIRTY_TELEMETRY 0x10
#define DEMO_DIRTY_CLIPBOARD 0x20
#define DEMO_DIRTY_INPUT 0x40

#define DEMO_PAINT_STEP_COUNT 36

namespace
{
    typedef struct _MO_ALICE_TILE_DESCRIPTOR
    {
        MO_INT16 Left;
        MO_INT16 Top;
        MO_UINT16 Scancode;
        MO_UINT32 Color;
        MO_CONSTANT_WIDE_STRING Badge;
        MO_CONSTANT_WIDE_STRING Title;
    } MO_ALICE_TILE_DESCRIPTOR;

    MO_ALICE_TILE_DESCRIPTOR MakeTile(
        _In_ MO_INT16 Left,
        _In_ MO_INT16 Top,
        _In_ MO_UINT16 Scancode,
        _In_ MO_UINT32 Color,
        _In_ MO_CONSTANT_WIDE_STRING Badge,
        _In_ MO_CONSTANT_WIDE_STRING Title)
    {
        MO_ALICE_TILE_DESCRIPTOR Tile = {};
        Tile.Left = Left;
        Tile.Top = Top;
        Tile.Scancode = Scancode;
        Tile.Color = Color;
        Tile.Badge = Badge;
        Tile.Title = Title;
        return Tile;
    }

    typedef struct _MO_ALICE_WINDOWS_DEMO
    {
        MO_ALICE_TEXT_CURSOR Cursor;
        MO_UINT64 AudioStartedTick;
        MO_UINT64 AudioDueTick;
        MO_UINT32 AudioPosition;
        MO_UINT32 AudioPhase;
        MO_UINT16 PrimaryOrderFlags;
        MO_UINT16 PrimaryOrderCount;
        MO_UINT16 LastAudioTimestamp;
        MO_UINT8 LastAudioBlockId;
        MO_BOOL HasAudioConfirmation;
        MO_UINT8 Cue;
        MO_UINT8 ActiveTile;
        MO_UINT8 DisplayedTile;
        MO_UINT8 PointerMode;
        MO_UINT8 DirtyFlags;
        MO_UINT8 ActiveDirtyBit;
        MO_UINT8 PaintStep;
        MO_BOOL StripCleared;
        MO_BOOL SelectionErased;
        MO_BOOL Closing;
        MO_BOOL Scheduled;
        MO_BOOL InvertShowcase;
        MO_BOOL BeepRequested;
        MO_BOOL CopyRequested;
        MO_BOOL PasteRequested;
        MO_BOOL PointerRequested;
        MO_UINTN PasteByteLength;
        MO_UINT8 PasteStaging[128];
        MO_WIDE_CHAR ClipboardStatus[72];
        MO_WIDE_CHAR InputStatus[72];
    } MO_ALICE_WINDOWS_DEMO, *PMO_ALICE_WINDOWS_DEMO;

    const MO_ALICE_TILE_DESCRIPTOR g_Tiles[6] =
    {
        ::MakeTile(24, 80, DEMO_SCANCODE_W, 0xD24726, L"W", L"Warning PCM"),
        ::MakeTile(226, 80, DEMO_SCANCODE_E, 0xAC193D, L"E", L"Error PCM"),
        ::MakeTile(428, 80, DEMO_SCANCODE_B, 0x2672EC, L"B", L"System Beep"),
        ::MakeTile(24, 168, DEMO_SCANCODE_C, 0x008299, L"C", L"Copy Text"),
        ::MakeTile(226, 168, DEMO_SCANCODE_V, 0x008A00, L"V", L"Paste Text"),
        ::MakeTile(428, 168, DEMO_SCANCODE_P, 0x8C0095, L"P", L"Pointer Mode")
    };

    const MO_UINT8 g_BannerPatternRows[8] =
    {
        0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11
    };

    MO_CONST MO_WIDE_CHAR g_CopyText[] = L"Mobility Alice Metro Demo";

    MO_ALICE_WINDOWS_DEMO g_Demo = {};
    MO_UINT8 g_SwatchPixels[40 * 40 * 3] = {};
    MO_UINT8 g_PointerPixels[16 * 16 * 4] = {};

    SOCKET g_ListenerSocket = INVALID_SOCKET;
    SOCKET g_ClientSocket = INVALID_SOCKET;
    WSAEVENT g_ListenerEvent = WSA_INVALID_EVENT;
    WSAEVENT g_ClientEvent = WSA_INVALID_EVENT;
    HANDLE g_TimerHandle = nullptr;
    MO_ALICE_SESSION_STORAGE g_SessionStorage = {};
    MO_ALICE_SESSION_HANDLE g_SessionHandle = nullptr;
    MO_UINT8 g_ReceiveBuffer[16384] = {};
    MO_UINT8 g_SendBuffer[16384] = {};
    MO_UINT64 g_ConnectedTick = 0;
    volatile LONG g_StopRequested = 0;
    MO_BOOL g_IoProgress = MO_FALSE;

    MO_VOID InitializeDemoAssets()
    {
        // Top-down 40x40 BGR24 color gradient swatch for MoAliceDrawBitmap.
        for (MO_UINT32 Row = 0; Row < 40; ++Row)
        {
            for (MO_UINT32 Column = 0; Column < 40; ++Column)
            {
                PMO_UINT8 Pixel = g_SwatchPixels + (Row * 40 + Column) * 3;
                Pixel[0] = static_cast<MO_UINT8>(220 - Row * 4); // Blue
                Pixel[1] = static_cast<MO_UINT8>(Column * 6); // Green
                Pixel[2] = static_cast<MO_UINT8>(Row * 6); // Red
            }
        }

        // Top-down 16x16 BGRA crosshair cursor for MoAliceSetPointerShape.
        for (MO_UINT32 Row = 0; Row < 16; ++Row)
        {
            for (MO_UINT32 Column = 0; Column < 16; ++Column)
            {
                PMO_UINT8 Pixel = g_PointerPixels + (Row * 16 + Column) * 4;
                MO_BOOL Crosshair = (7 == Row || 8 == Row ||
                    7 == Column || 8 == Column);
                MO_BOOL Ring = (Row >= 2 && Row <= 13 &&
                    Column >= 2 && Column <= 13 &&
                    (2 == Row || 13 == Row || 2 == Column || 13 == Column));
                if (Crosshair || Ring)
                {
                    Pixel[0] = Crosshair ? 0xFF : 0x20; // Blue
                    Pixel[1] = Crosshair ? 0xC2 : 0x20; // Green
                    Pixel[2] = Crosshair ? 0x4C : 0x20; // Red
                    Pixel[3] = 0xFF; // Opaque alpha
                }
            }
        }
    }

    MO_VOID InvalidateFullScreen()
    {
        g_Demo.DirtyFlags = DEMO_DIRTY_FULL;
        g_Demo.ActiveDirtyBit = 0;
        g_Demo.PaintStep = 0;
        g_Demo.StripCleared = MO_FALSE;
        g_Demo.SelectionErased = MO_FALSE;
        g_Demo.Cursor = {};
    }

    MO_VOID InvalidateDirty(_In_ MO_UINT8 Flags)
    {
        if (g_Demo.DirtyFlags & DEMO_DIRTY_FULL)
        {
            return;
        }
        g_Demo.DirtyFlags = static_cast<MO_UINT8>(g_Demo.DirtyFlags | Flags);
        if (g_Demo.ActiveDirtyBit & Flags)
        {
            g_Demo.StripCleared = MO_FALSE;
            g_Demo.SelectionErased = MO_FALSE;
            g_Demo.Cursor = {};
        }
    }

    MO_GRAPHICS_POINT MakePoint(
        _In_ MO_INT16 X,
        _In_ MO_INT16 Y)
    {
        MO_GRAPHICS_POINT Point = {};
        Point.X = X;
        Point.Y = Y;
        return Point;
    }

    MO_ALICE_RECTANGLE MakeRectangle(
        _In_ MO_INT16 X,
        _In_ MO_INT16 Y,
        _In_ MO_INT16 Width,
        _In_ MO_INT16 Height)
    {
        MO_ALICE_RECTANGLE Rectangle = {};
        Rectangle.Position.X = X;
        Rectangle.Position.Y = Y;
        Rectangle.Size.Width = Width;
        Rectangle.Size.Height = Height;
        return Rectangle;
    }

    MO_RESULT DrawLabel(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_INT16 X,
        _In_ MO_INT16 Y,
        _In_ MO_UINT16 Scale,
        _In_ MO_UINT32 Color,
        _In_ MO_CONSTANT_WIDE_STRING Text)
    {
        MO_UINTN Length = ::wcslen(Text);
        MO_RESULT Result = ::MoAliceDrawText(
            Session,
            &MoBitmapFontLaffStd,
            ::MakePoint(X, Y),
            Text,
            Length,
            Color,
            Scale,
            nullptr,
            &g_Demo.Cursor);
        if (MO_RESULT_SUCCESS_OK == Result && g_Demo.Cursor.Index >= Length)
        {
            g_Demo.Cursor = {};
        }
        return Result;
    }

    MO_VOID TriggerTileAction(
        _In_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT8 TileIndex)
    {
        if (g_Demo.ActiveTile != TileIndex)
        {
            g_Demo.ActiveTile = TileIndex;
            ::InvalidateDirty(DEMO_DIRTY_SELECTION);
        }
        MO_UINT16 Flags = ::MoAliceGetCapabilities(Session).Flags;

        switch (TileIndex)
        {
        case 1:
        case 2:
            if (Flags & MO_ALICE_CAPABILITY_AUDIO)
            {
                // Replace only unaccepted work; keep protocol credits intact.
                g_Demo.Cue = TileIndex;
                g_Demo.AudioPosition = 0;
                g_Demo.AudioPhase = 0;
                g_Demo.Closing = MO_FALSE;
                g_Demo.Scheduled = MO_FALSE;
            }
            break;
        case 3:
            g_Demo.BeepRequested = MO_TRUE;
            break;
        case 4:
            g_Demo.CopyRequested = MO_TRUE;
            break;
        case 5:
            g_Demo.PasteRequested = MO_TRUE;
            break;
        case 6:
            g_Demo.PointerMode = static_cast<MO_UINT8>(
                (g_Demo.PointerMode + 1) % 3);
            g_Demo.PointerRequested = MO_TRUE;
            break;
        default:
            break;
        }
    }

    MO_VOID HandleClipboardTextEvent(
        _In_ MO_CONST MO_ALICE_EVENT* Event)
    {
        MO_UINT32 Flags = Event->Payload.Clipboard.Flags;
        if (Flags & MO_ALICE_CLIPBOARD_BEGIN)
        {
            g_Demo.PasteByteLength = 0;
        }

        if (Event->Payload.Clipboard.Length && Event->Payload.Clipboard.Data)
        {
            MO_UINTN Available =
                sizeof(g_Demo.PasteStaging) - g_Demo.PasteByteLength;
            MO_UINTN CopyBytes = (Event->Payload.Clipboard.Length < Available)
                ? Event->Payload.Clipboard.Length : Available;
            if (CopyBytes)
            {
                ::memcpy(
                    g_Demo.PasteStaging + g_Demo.PasteByteLength,
                    Event->Payload.Clipboard.Data,
                    CopyBytes);
                g_Demo.PasteByteLength += CopyBytes;
            }
        }

        if (!(Flags & MO_ALICE_CLIPBOARD_END))
        {
            return;
        }

        if (MO_RESULT_SUCCESS_OK != Event->Payload.Clipboard.Result)
        {
            std::swprintf(
                g_Demo.ClipboardStatus,
                MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
                L"Paste failed (Result=0x%08X, Total=%u bytes)",
                static_cast<unsigned int>(Event->Payload.Clipboard.Result),
                static_cast<unsigned int>(
                    Event->Payload.Clipboard.TotalLength));
            ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
            return;
        }

        MO_WIDE_CHAR Preview[36] = {};
        MO_UINTN UnitCount = g_Demo.PasteByteLength / 2;
        MO_UINTN OutIndex = 0;
        for (MO_UINTN Index = 0;
            Index < UnitCount && OutIndex + 1 < MO_ARRAY_SIZE(Preview);
            ++Index)
        {
            MO_WIDE_CHAR Character = static_cast<MO_WIDE_CHAR>(
                g_Demo.PasteStaging[Index * 2] |
                (static_cast<MO_UINT16>(
                    g_Demo.PasteStaging[Index * 2 + 1]) << 8));
            if (!Character)
            {
                break;
            }
            Preview[OutIndex++] = (Character >= 0x20 && Character <= 0x7E)
                ? Character : L'?';
        }

        std::swprintf(
            g_Demo.ClipboardStatus,
            MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
            L"Pasted (%u B): \"%ls\"",
            static_cast<unsigned int>(Event->Payload.Clipboard.TotalLength),
            Preview);
        ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
    }

    MO_VOID MOAPI OnAliceEvent(
        _In_opt_ MO_POINTER Context,
        _In_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_CONST MO_ALICE_EVENT* Event)
    {
        UNREFERENCED_PARAMETER(Context);

        switch (Event->Type)
        {
        case MO_ALICE_EVENT_PRIMARY_ORDERS:
            g_Demo.PrimaryOrderFlags = Event->Payload.PrimaryOrders.Flags;
            g_Demo.PrimaryOrderCount = 0;
            if (Event->Payload.PrimaryOrders.Support)
            {
                for (MO_UINTN Index = 0; Index < 32; ++Index)
                {
                    if (Event->Payload.PrimaryOrders.Support[Index])
                    {
                        ++g_Demo.PrimaryOrderCount;
                    }
                }
            }
            return;

        case MO_ALICE_EVENT_READY:
        case MO_ALICE_EVENT_REPAINT:
            ::InvalidateFullScreen();
            return;

        case MO_ALICE_EVENT_CLIPBOARD_CHANGED:
            std::swprintf(
                g_Demo.ClipboardStatus,
                MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
                L"Clipboard updated; press C to copy or V to paste");
            ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
            return;

        case MO_ALICE_EVENT_CLIPBOARD_SENT:
            std::swprintf(
                g_Demo.ClipboardStatus,
                MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
                L"Client pasted server text: \"%ls\"",
                g_CopyText);
            ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
            return;

        case MO_ALICE_EVENT_CLIPBOARD_TEXT:
            ::HandleClipboardTextEvent(Event);
            return;

        case MO_ALICE_EVENT_AUDIO_CHANGED:
            if (!(::MoAliceGetCapabilities(Session).Flags &
                MO_ALICE_CAPABILITY_AUDIO))
            {
                g_Demo.Cue = 0;
                g_Demo.Closing = MO_FALSE;
                g_Demo.Scheduled = MO_FALSE;
            }
            ::InvalidateDirty(DEMO_DIRTY_TELEMETRY);
            return;

        case MO_ALICE_EVENT_AUDIO_CONFIRMED:
            g_Demo.HasAudioConfirmation = MO_TRUE;
            g_Demo.LastAudioBlockId = Event->Payload.AudioConfirmed.BlockId;
            g_Demo.LastAudioTimestamp = Event->Payload.AudioConfirmed.Timestamp;
            ::InvalidateDirty(DEMO_DIRTY_TELEMETRY);
            return;

        case MO_ALICE_EVENT_INPUT:
            break;

        default:
            return;
        }

        MO_UINT16 Message = Event->Payload.Input.Message;
        MO_UINT16 Flags = Event->Payload.Input.Flags;
        MO_UINT16 First = Event->Payload.Input.First;
        MO_UINT16 Second = Event->Payload.Input.Second;

        if (MO_ALICE_INPUT_SYNCHRONIZE == Message)
        {
            std::swprintf(
                g_Demo.InputStatus,
                MO_ARRAY_SIZE(g_Demo.InputStatus),
                L"Synchronize toggle state: 0x%04X",
                First);
            ::InvalidateDirty(DEMO_DIRTY_INPUT);
            return;
        }

        if (MO_ALICE_INPUT_UNICODE == Message &&
            !(Flags & MO_ALICE_KEYBOARD_RELEASE))
        {
            std::swprintf(
                g_Demo.InputStatus,
                MO_ARRAY_SIZE(g_Demo.InputStatus),
                L"Unicode input: U+%04X",
                First);
            ::InvalidateDirty(DEMO_DIRTY_INPUT);
            return;
        }

        if (MO_ALICE_INPUT_SCANCODE == Message &&
            !(Flags & MO_ALICE_KEYBOARD_RELEASE))
        {
            std::swprintf(
                g_Demo.InputStatus,
                MO_ARRAY_SIZE(g_Demo.InputStatus),
                L"Keyboard scancode: 0x%02X (Flags=0x%04X)",
                First,
                Flags);
            ::InvalidateDirty(DEMO_DIRTY_INPUT);

            for (MO_UINT8 Index = 0; Index < 6; ++Index)
            {
                if (g_Tiles[Index].Scancode == First)
                {
                    ::TriggerTileAction(
                        Session,
                        static_cast<MO_UINT8>(Index + 1));
                    return;
                }
            }

            if (DEMO_SCANCODE_I == First)
            {
                g_Demo.InvertShowcase = !g_Demo.InvertShowcase;
                ::InvalidateDirty(
                    DEMO_DIRTY_SHOWCASE_INVERT | DEMO_DIRTY_SHOWCASE_CAPTION);
            }
            return;
        }

        if (MO_ALICE_INPUT_POINTER == Message)
        {
            if (!(Flags & (MO_ALICE_POINTER_DOWN | MO_ALICE_POINTER_WHEEL)))
            {
                return;
            }

            std::swprintf(
                g_Demo.InputStatus,
                MO_ARRAY_SIZE(g_Demo.InputStatus),
                L"Pointer: X=%u, Y=%u, Flags=0x%04X",
                First,
                Second,
                Flags);
            ::InvalidateDirty(DEMO_DIRTY_INPUT);

            if ((Flags & MO_ALICE_POINTER_LEFT_BUTTON) &&
                (Flags & MO_ALICE_POINTER_DOWN))
            {
                for (MO_UINT8 Index = 0; Index < 6; ++Index)
                {
                    MO_UINT16 Left = static_cast<MO_UINT16>(
                        g_Tiles[Index].Left);
                    MO_UINT16 Top = static_cast<MO_UINT16>(g_Tiles[Index].Top);
                    if (First >= Left && First < Left + 188U &&
                        Second >= Top && Second < Top + 76U)
                    {
                        ::TriggerTileAction(
                            Session,
                            static_cast<MO_UINT8>(Index + 1));
                        return;
                    }
                }

                if (First >= 24 && First < 616 && Second >= 258 && Second < 338)
                {
                    g_Demo.InvertShowcase = !g_Demo.InvertShowcase;
                    ::InvalidateDirty(
                        DEMO_DIRTY_SHOWCASE_INVERT |
                        DEMO_DIRTY_SHOWCASE_CAPTION);
                }
            }
        }
    }

    MO_CONSTANT_WIDE_STRING GetShowcaseCaption()
    {
        return g_Demo.InvertShowcase
            ? L"GDI Showcase [I: Inverted]" : L"GDI Showcase [I: Invert]";
    }

    MO_CONSTANT_WIDE_STRING GetClipboardLine(
        _In_ MO_CONST MO_ALICE_CAPABILITIES* Capabilities)
    {
        if (g_Demo.ClipboardStatus[0])
        {
            return g_Demo.ClipboardStatus;
        }
        return (Capabilities->Flags & MO_ALICE_CAPABILITY_CLIPBOARD)
            ? L"Clipboard ready: press C to copy or V to paste"
            : L"Clipboard channel unavailable";
    }

    MO_CONSTANT_WIDE_STRING GetInputLine()
    {
        return g_Demo.InputStatus[0]
            ? g_Demo.InputStatus
            : L"Input ready: click any Metro tile or press W/E/B/C/V/P/I";
    }

    MO_VOID FormatTelemetryLine(
        _In_ MO_CONST MO_ALICE_CAPABILITIES* Capabilities,
        _Out_ PMO_WIDE_CHAR Buffer,
        _In_ MO_UINTN Capacity)
    {
        MO_CONSTANT_WIDE_STRING PointerLabel =
            (DEMO_POINTER_MODE_CUSTOM == g_Demo.PointerMode) ? L"Custom"
            : ((DEMO_POINTER_MODE_HIDDEN == g_Demo.PointerMode)
                ? L"Hidden" : L"Default");
        if (g_Demo.HasAudioConfirmation)
        {
            std::swprintf(
                Buffer,
                Capacity,
                L"%dx%d %ubpp | Orders:%u (0x%02X) | Audio:ACK #%u @%ums | "
                L"Ptr:%ls",
                Capabilities->Size.Width,
                Capabilities->Size.Height,
                Capabilities->BitsPerPixel,
                g_Demo.PrimaryOrderCount,
                g_Demo.PrimaryOrderFlags,
                g_Demo.LastAudioBlockId,
                g_Demo.LastAudioTimestamp,
                PointerLabel);
        }
        else
        {
            std::swprintf(
                Buffer,
                Capacity,
                L"%dx%d %ubpp | Orders:%u (0x%02X) | Audio:%ls | "
                L"Beep:%ls | Ptr:%ls",
                Capabilities->Size.Width,
                Capabilities->Size.Height,
                Capabilities->BitsPerPixel,
                g_Demo.PrimaryOrderCount,
                g_Demo.PrimaryOrderFlags,
                (Capabilities->Flags & MO_ALICE_CAPABILITY_AUDIO)
                    ? L"Ready" : L"Off",
                (Capabilities->Flags & MO_ALICE_CAPABILITY_BEEP)
                    ? L"On" : L"Off",
                PointerLabel);
        }
    }

    MO_RESULT DrawTileFrame(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT8 TileIndex,
        _In_ MO_UINT32 Color)
    {
        if (TileIndex < 1 || TileIndex > 6)
        {
            return MO_RESULT_SUCCESS_OK;
        }
        const MO_ALICE_TILE_DESCRIPTOR& Tile = g_Tiles[TileIndex - 1];
        MO_ALICE_RECTANGLE Frame = ::MakeRectangle(
            static_cast<MO_INT16>(Tile.Left - 2),
            static_cast<MO_INT16>(Tile.Top - 2),
            192,
            80);
        return ::MoAliceDrawRectangle(
            Session,
            &Frame,
            Color,
            MO_FALSE,
            nullptr);
    }

    MO_RESULT PaintFullStep(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_CONST MO_ALICE_CAPABILITIES* Capabilities)
    {
        MO_RESULT Result = MO_RESULT_SUCCESS_OK;
        MO_UINT8 Step = g_Demo.PaintStep;

        if (0 == Step)
        {
            MO_ALICE_RECTANGLE Canvas = ::MakeRectangle(
                0,
                0,
                Capabilities->Size.Width,
                Capabilities->Size.Height);
            Result = ::MoAliceDrawRectangle(
                Session,
                &Canvas,
                DEMO_COLOR_CANVAS,
                MO_TRUE,
                nullptr);
        }
        else if (1 == Step)
        {
            MO_ALICE_RECTANGLE Ribbon = ::MakeRectangle(460, 18, 156, 38);
            Result = ::MoAliceFillPatternRectangle(
                Session,
                &Ribbon,
                DEMO_COLOR_ACCENT,
                DEMO_COLOR_ACCENT_DARK,
                g_BannerPatternRows,
                ::MakePoint(0, 0),
                nullptr);
        }
        else if (2 == Step)
        {
            MO_GRAPHICS_POINT Line[2] = {};
            Line[0] = ::MakePoint(24, 66);
            Line[1] = ::MakePoint(616, 66);
            Result = ::MoAliceDrawPolyline(
                Session,
                Line,
                2,
                DEMO_COLOR_DIVIDER,
                MO_FALSE,
                nullptr);
        }
        else if (Step >= 3 && Step <= 8)
        {
            const MO_ALICE_TILE_DESCRIPTOR& Tile = g_Tiles[Step - 3];
            MO_ALICE_RECTANGLE Box = ::MakeRectangle(
                Tile.Left,
                Tile.Top,
                188,
                76);
            Result = ::MoAliceDrawRectangle(
                Session,
                &Box,
                Tile.Color,
                MO_TRUE,
                nullptr);
        }
        else if (9 == Step)
        {
            Result = ::DrawTileFrame(
                Session,
                g_Demo.ActiveTile,
                DEMO_COLOR_WHITE);
        }
        else if (10 == Step)
        {
            MO_ALICE_RECTANGLE Card = ::MakeRectangle(24, 258, 592, 80);
            Result = ::MoAliceDrawRectangle(
                Session,
                &Card,
                DEMO_COLOR_CARD,
                MO_TRUE,
                nullptr);
        }
        else if (11 == Step)
        {
            MO_ALICE_RECTANGLE Border = ::MakeRectangle(24, 258, 592, 80);
            Result = ::MoAliceDrawRectangle(
                Session,
                &Border,
                DEMO_COLOR_BORDER,
                MO_FALSE,
                nullptr);
        }
        else if (12 == Step)
        {
            if (Capabilities->Size.Width >= 80 &&
                Capabilities->Size.Height >= 310)
            {
                MO_ALICE_RECTANGLE Swatch = ::MakeRectangle(40, 270, 40, 40);
                Result = ::MoAliceDrawBitmap(
                    Session,
                    &Swatch,
                    g_SwatchPixels,
                    sizeof(g_SwatchPixels),
                    40 * 3);
            }
        }
        else if (13 == Step)
        {
            MO_ALICE_RECTANGLE Target = ::MakeRectangle(136, 270, 40, 40);
            MO_GRAPHICS_POINT Source = ::MakePoint(40, 270);
            Result = ::MoAliceCopyRectangle(Session, &Target, &Source, nullptr);
        }
        else if (14 == Step)
        {
            MO_GRAPHICS_POINT Diamond[4] = {};
            Diamond[0] = ::MakePoint(252, 270);
            Diamond[1] = ::MakePoint(272, 290);
            Diamond[2] = ::MakePoint(252, 310);
            Diamond[3] = ::MakePoint(232, 290);
            Result = ::MoAliceDrawPolyline(
                Session,
                Diamond,
                4,
                DEMO_COLOR_HIGHLIGHT,
                MO_TRUE,
                nullptr);
        }
        else if (15 == Step)
        {
            MO_ALICE_RECTANGLE FullBox = ::MakeRectangle(316, 270, 40, 40);
            MO_ALICE_RECTANGLE HalfClip = ::MakeRectangle(316, 270, 26, 26);
            Result = ::MoAliceDrawRectangle(
                Session,
                &FullBox,
                DEMO_COLOR_ACCENT,
                MO_FALSE,
                &HalfClip);
        }
        else if (16 == Step)
        {
            MO_ALICE_RECTANGLE Region = ::MakeRectangle(36, 266, 324, 48);
            Result = ::MoAliceOperateRectangle(
                Session,
                &Region,
                g_Demo.InvertShowcase
                    ? MO_ALICE_DESTINATION_INVERT
                    : MO_ALICE_DESTINATION_UNCHANGED,
                nullptr);
        }
        else if (17 == Step)
        {
            Result = ::DrawLabel(
                Session,
                24,
                18,
                2,
                DEMO_COLOR_WHITE,
                L"Mobility Alice");
        }
        else if (18 == Step)
        {
            Result = ::DrawLabel(
                Session,
                264,
                34,
                1,
                DEMO_COLOR_MUTED,
                L"Metro Feature Showcase");
        }
        else if (Step >= 19 && Step <= 24)
        {
            const MO_ALICE_TILE_DESCRIPTOR& Tile = g_Tiles[Step - 19];
            Result = ::DrawLabel(
                Session,
                static_cast<MO_INT16>(Tile.Left + 12),
                static_cast<MO_INT16>(Tile.Top + 8),
                2,
                DEMO_COLOR_WHITE,
                Tile.Badge);
        }
        else if (Step >= 25 && Step <= 30)
        {
            const MO_ALICE_TILE_DESCRIPTOR& Tile = g_Tiles[Step - 25];
            Result = ::DrawLabel(
                Session,
                static_cast<MO_INT16>(Tile.Left + 12),
                static_cast<MO_INT16>(Tile.Top + 50),
                1,
                DEMO_COLOR_WHITE,
                Tile.Title);
        }
        else if (31 == Step)
        {
            Result = ::DrawLabel(
                Session,
                376,
                276,
                1,
                DEMO_COLOR_WHITE,
                ::GetShowcaseCaption());
        }
        else if (32 == Step)
        {
            Result = ::DrawLabel(
                Session,
                40,
                314,
                1,
                DEMO_COLOR_MUTED,
                L"Bitmap      ScrBlt      Polyline     Clipped");
        }
        else if (33 == Step)
        {
            MO_WIDE_CHAR Telemetry[96] = {};
            ::FormatTelemetryLine(
                Capabilities,
                Telemetry,
                MO_ARRAY_SIZE(Telemetry));
            Result = ::DrawLabel(
                Session,
                24,
                354,
                1,
                DEMO_COLOR_HIGHLIGHT,
                Telemetry);
        }
        else if (34 == Step)
        {
            Result = ::DrawLabel(
                Session,
                24,
                380,
                1,
                DEMO_COLOR_WHITE,
                ::GetClipboardLine(Capabilities));
        }
        else
        {
            Result = ::DrawLabel(
                Session,
                24,
                406,
                1,
                DEMO_COLOR_MUTED,
                ::GetInputLine());
        }

        if (MO_RESULT_SUCCESS_OK == Result &&
            !g_Demo.Cursor.Index &&
            !g_Demo.Cursor.Position.X &&
            !g_Demo.Cursor.Position.Y)
        {
            ++g_Demo.PaintStep;
            if (g_Demo.PaintStep >= DEMO_PAINT_STEP_COUNT)
            {
                g_Demo.DisplayedTile = g_Demo.ActiveTile;
                g_Demo.DirtyFlags = 0;
                g_Demo.PaintStep = 0;
            }
        }
        return Result;
    }

    MO_RESULT PaintLabelStrip(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_ALICE_RECTANGLE Strip,
        _In_ MO_UINT32 StripColor,
        _In_ MO_UINT32 TextColor,
        _In_ MO_CONSTANT_WIDE_STRING Text,
        _In_ MO_UINT8 DirtyBit)
    {
        if (!g_Demo.StripCleared)
        {
            MO_RESULT Result = ::MoAliceDrawRectangle(
                Session,
                &Strip,
                StripColor,
                MO_TRUE,
                nullptr);
            if (MO_RESULT_SUCCESS_OK != Result)
            {
                return Result;
            }
            g_Demo.StripCleared = MO_TRUE;
        }

        MO_RESULT Result = ::DrawLabel(
            Session,
            Strip.Position.X,
            Strip.Position.Y,
            1,
            TextColor,
            Text);
        if (MO_RESULT_SUCCESS_OK == Result &&
            !g_Demo.Cursor.Index &&
            !g_Demo.Cursor.Position.X &&
            !g_Demo.Cursor.Position.Y)
        {
            g_Demo.StripCleared = MO_FALSE;
            g_Demo.DirtyFlags = static_cast<MO_UINT8>(
                g_Demo.DirtyFlags & ~DirtyBit);
            g_Demo.ActiveDirtyBit = 0;
        }
        return Result;
    }

    MO_RESULT PaintDirtyInterface(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_CONST MO_ALICE_CAPABILITIES* Capabilities)
    {
        if (!g_Demo.DirtyFlags)
        {
            return MO_RESULT_ERROR_PENDING;
        }

        // Batch all dirty GDI orders into SendBuffer before MoAliceDispatch
        // seals the MCS packet, preventing intermediate blank-frame flashes.
        MO_BOOL MadeProgress = MO_FALSE;
        while (g_Demo.DirtyFlags)
        {
            if (g_Demo.DirtyFlags & DEMO_DIRTY_FULL)
            {
                MO_RESULT Result = ::PaintFullStep(Session, Capabilities);
                if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return (MO_RESULT_ERROR_PENDING == Result && MadeProgress)
                        ? MO_RESULT_SUCCESS_OK : Result;
                }
                MadeProgress = MO_TRUE;
                continue;
            }

            if (!g_Demo.ActiveDirtyBit)
            {
                for (MO_UINT8 Bit = 0x02; Bit <= 0x40; Bit <<= 1)
                {
                    if (g_Demo.DirtyFlags & Bit)
                    {
                        g_Demo.ActiveDirtyBit = Bit;
                        break;
                    }
                }
            }

            MO_RESULT Result = MO_RESULT_SUCCESS_OK;
            MO_UINT8 Bit = g_Demo.ActiveDirtyBit;
            if (DEMO_DIRTY_SELECTION == Bit)
            {
                if (!g_Demo.SelectionErased &&
                    g_Demo.DisplayedTile != g_Demo.ActiveTile)
                {
                    Result = ::DrawTileFrame(
                        Session,
                        g_Demo.DisplayedTile,
                        DEMO_COLOR_CANVAS);
                    if (MO_RESULT_SUCCESS_OK != Result)
                    {
                        return Result;
                    }
                    g_Demo.SelectionErased = MO_TRUE;
                }
                Result = ::DrawTileFrame(
                    Session,
                    g_Demo.ActiveTile,
                    DEMO_COLOR_WHITE);
                if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return Result;
                }
                g_Demo.DisplayedTile = g_Demo.ActiveTile;
                g_Demo.SelectionErased = MO_FALSE;
                g_Demo.DirtyFlags = static_cast<MO_UINT8>(
                    g_Demo.DirtyFlags & ~Bit);
                g_Demo.ActiveDirtyBit = 0;
            }
            else if (DEMO_DIRTY_SHOWCASE_INVERT == Bit)
            {
                MO_ALICE_RECTANGLE Region = ::MakeRectangle(36, 266, 324, 48);
                Result = ::MoAliceOperateRectangle(
                    Session,
                    &Region,
                    MO_ALICE_DESTINATION_INVERT,
                    nullptr);
                if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return Result;
                }
                g_Demo.DirtyFlags = static_cast<MO_UINT8>(
                    g_Demo.DirtyFlags & ~Bit);
                g_Demo.ActiveDirtyBit = 0;
            }
            else if (DEMO_DIRTY_SHOWCASE_CAPTION == Bit)
            {
                Result = ::PaintLabelStrip(
                    Session,
                    ::MakeRectangle(376, 276, 232, 19),
                    DEMO_COLOR_CARD,
                    DEMO_COLOR_WHITE,
                    ::GetShowcaseCaption(),
                    Bit);
            }
            else if (DEMO_DIRTY_TELEMETRY == Bit)
            {
                MO_WIDE_CHAR Telemetry[96] = {};
                ::FormatTelemetryLine(
                    Capabilities,
                    Telemetry,
                    MO_ARRAY_SIZE(Telemetry));
                Result = ::PaintLabelStrip(
                    Session,
                    ::MakeRectangle(24, 354, 592, 19),
                    DEMO_COLOR_CANVAS,
                    DEMO_COLOR_HIGHLIGHT,
                    Telemetry,
                    Bit);
            }
            else if (DEMO_DIRTY_CLIPBOARD == Bit)
            {
                Result = ::PaintLabelStrip(
                    Session,
                    ::MakeRectangle(24, 380, 592, 19),
                    DEMO_COLOR_CANVAS,
                    DEMO_COLOR_WHITE,
                    ::GetClipboardLine(Capabilities),
                    Bit);
            }
            else
            {
                Result = ::PaintLabelStrip(
                    Session,
                    ::MakeRectangle(24, 406, 592, 19),
                    DEMO_COLOR_CANVAS,
                    DEMO_COLOR_MUTED,
                    ::GetInputLine(),
                    Bit);
            }

            if (MO_RESULT_SUCCESS_OK != Result)
            {
                return (MO_RESULT_ERROR_PENDING == Result && MadeProgress)
                    ? MO_RESULT_SUCCESS_OK : Result;
            }
            MadeProgress = MO_TRUE;
        }

        return MO_RESULT_SUCCESS_OK;
    }

    MO_UINT64 GetRemainingAudioDelay(_In_ MO_UINT64 CurrentTick)
    {
        if (!g_Demo.Scheduled || (!g_Demo.Cue && !g_Demo.Closing))
        {
            return 0;
        }

        return (g_Demo.AudioDueTick > CurrentTick)
            ? (g_Demo.AudioDueTick - CurrentTick) : 0;
    }

    MO_RESULT PumpAudioStream(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT64 CurrentTick)
    {
        if ((!g_Demo.Cue && !g_Demo.Closing) ||
            ::GetRemainingAudioDelay(CurrentTick))
        {
            return MO_RESULT_ERROR_PENDING;
        }

        if (g_Demo.Cue)
        {
            MO_CONST MO_UINT8* Samples = (1 == g_Demo.Cue)
                ? g_WarningSamples : g_ErrorSamples;
            MO_UINT32 TotalFrames = static_cast<MO_UINT32>(
                ((1 == g_Demo.Cue)
                    ? sizeof(g_WarningSamples)
                    : sizeof(g_ErrorSamples)) / 2);
            MO_UINT32 PreviousFrame = g_Demo.AudioPosition;
            MO_UINTN RemainingBytes = (TotalFrames - PreviousFrame) * 2;
            MO_UINTN SliceLength = (RemainingBytes < 398)
                ? RemainingBytes : 398;
            if (RemainingBytes > SliceLength &&
                RemainingBytes - SliceLength < 8)
            {
                SliceLength = RemainingBytes - 8;
            }

            MO_UINTN AcceptedBytes = 0;
            MO_RESULT Result = ::MoAliceWriteAudio(
                Session,
                22050,
                1,
                16,
                Samples + PreviousFrame * 2,
                SliceLength,
                &g_Demo.AudioPhase,
                SliceLength == RemainingBytes,
                static_cast<MO_UINT16>(CurrentTick),
                &AcceptedBytes);
            if (MO_RESULT_SUCCESS_OK != Result)
            {
                return Result;
            }

            // Preserve 199-frame two-piece priming, sample-based deadlines,
            // and bounded recovery after >9 ms lateness.
            if (!g_Demo.Scheduled || CurrentTick > g_Demo.AudioDueTick + 9)
            {
                g_Demo.AudioStartedTick =
                    CurrentTick -
                    static_cast<MO_UINT64>(PreviousFrame) * 1000 / 22050;
            }

            g_Demo.Scheduled = MO_TRUE;
            g_Demo.AudioPosition += static_cast<MO_UINT32>(AcceptedBytes) / 2;

            MO_UINT32 CurrentFrame = g_Demo.AudioPosition;
            MO_UINT32 DueFrames = (CurrentFrame == TotalFrames)
                ? CurrentFrame
                : ((CurrentFrame > 199) ? (CurrentFrame - 199) : 0);
            g_Demo.AudioDueTick =
                g_Demo.AudioStartedTick +
                static_cast<MO_UINT64>(DueFrames) * 1000 / 22050;

            if (CurrentFrame >= TotalFrames)
            {
                g_Demo.Cue = 0;
                g_Demo.Closing = MO_TRUE;
            }
            return MO_RESULT_SUCCESS_OK;
        }

        MO_RESULT CloseResult = ::MoAliceCloseAudio(Session);
        if (MO_RESULT_SUCCESS_OK == CloseResult)
        {
            g_Demo.Closing = MO_FALSE;
        }
        return CloseResult;
    }

    MO_RESULT ProcessQueuedActions(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT16 CapabilityFlags)
    {
        MO_RESULT Aggregate = MO_RESULT_ERROR_PENDING;

        if (g_Demo.BeepRequested)
        {
            if (CapabilityFlags & MO_ALICE_CAPABILITY_BEEP)
            {
                MO_RESULT Result = ::MoAliceBeep(Session, 880, 120);
                if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return Result;
                }
                Aggregate = MO_RESULT_SUCCESS_OK;
            }
            g_Demo.BeepRequested = MO_FALSE;
        }

        if (g_Demo.PointerRequested)
        {
            MO_RESULT Result = MO_RESULT_SUCCESS_OK;
            if (DEMO_POINTER_MODE_CUSTOM == g_Demo.PointerMode &&
                (CapabilityFlags & MO_ALICE_CAPABILITY_POINTER_SHAPE))
            {
                MO_GRAPHICS_SIZE Dimensions = {};
                Dimensions.Width = 16;
                Dimensions.Height = 16;
                Result = ::MoAliceSetPointerShape(
                    Session,
                    Dimensions,
                    ::MakePoint(7, 7),
                    g_PointerPixels,
                    sizeof(g_PointerPixels),
                    16 * 4);
            }
            else
            {
                if (DEMO_POINTER_MODE_CUSTOM == g_Demo.PointerMode)
                {
                    g_Demo.PointerMode = DEMO_POINTER_MODE_HIDDEN;
                }
                Result = ::MoAliceSetSystemPointer(
                    Session,
                    (DEMO_POINTER_MODE_HIDDEN == g_Demo.PointerMode)
                        ? MO_ALICE_POINTER_HIDDEN
                        : MO_ALICE_POINTER_DEFAULT);
            }
            if (MO_RESULT_SUCCESS_OK != Result)
            {
                return Result;
            }
            g_Demo.PointerRequested = MO_FALSE;
            ::InvalidateDirty(DEMO_DIRTY_TELEMETRY);
            Aggregate = MO_RESULT_SUCCESS_OK;
        }

        if (g_Demo.CopyRequested)
        {
            if (CapabilityFlags & MO_ALICE_CAPABILITY_CLIPBOARD)
            {
                MO_RESULT Result = ::MoAliceWriteClipboard(
                    Session,
                    g_CopyText,
                    MO_ARRAY_SIZE(g_CopyText) - 1);
                if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return Result;
                }
                std::swprintf(
                    g_Demo.ClipboardStatus,
                    MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
                    L"Published \"%ls\" to client clipboard",
                    g_CopyText);
                ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
                Aggregate = MO_RESULT_SUCCESS_OK;
            }
            g_Demo.CopyRequested = MO_FALSE;
        }

        if (g_Demo.PasteRequested)
        {
            if (CapabilityFlags & MO_ALICE_CAPABILITY_CLIPBOARD)
            {
                MO_RESULT Result = ::MoAliceRequestClipboardText(
                    Session,
                    65536);
                if (MO_RESULT_ERROR_PENDING == Result)
                {
                    return Result;
                }
                if (MO_RESULT_ERROR_NOT_IMPLEMENTED == Result)
                {
                    std::swprintf(
                        g_Demo.ClipboardStatus,
                        MO_ARRAY_SIZE(g_Demo.ClipboardStatus),
                        L"No remote Unicode text currently offered by client");
                    ::InvalidateDirty(DEMO_DIRTY_CLIPBOARD);
                }
                else if (MO_RESULT_SUCCESS_OK != Result)
                {
                    return Result;
                }
                else
                {
                    Aggregate = MO_RESULT_SUCCESS_OK;
                }
            }
            g_Demo.PasteRequested = MO_FALSE;
        }

        return Aggregate;
    }

    MO_RESULT StepSessionWork(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT64 CurrentTick)
    {
        MO_ALICE_CAPABILITIES Capabilities = ::MoAliceGetCapabilities(Session);
        if (!(Capabilities.Flags & MO_ALICE_CAPABILITY_READY))
        {
            return MO_RESULT_ERROR_PENDING;
        }

        // Process queued control/pointer/clipboard actions before painting so
        // status text updates are rendered in the same dispatch cycle.
        MO_RESULT Result = ::ProcessQueuedActions(Session, Capabilities.Flags);
        if (MO_RESULT_SUCCESS_OK != Result &&
            MO_RESULT_ERROR_PENDING != Result)
        {
            return Result;
        }

        MO_RESULT PaintResult = ::PaintDirtyInterface(Session, &Capabilities);
        if (MO_RESULT_SUCCESS_OK != PaintResult &&
            MO_RESULT_ERROR_PENDING != PaintResult)
        {
            return PaintResult;
        }
        if (MO_RESULT_SUCCESS_OK == PaintResult)
        {
            Result = MO_RESULT_SUCCESS_OK;
        }

        MO_RESULT AudioResult = ::PumpAudioStream(Session, CurrentTick);
        if (MO_RESULT_SUCCESS_OK != AudioResult &&
            MO_RESULT_ERROR_PENDING != AudioResult)
        {
            return AudioResult;
        }
        if (MO_RESULT_SUCCESS_OK == AudioResult)
        {
            Result = MO_RESULT_SUCCESS_OK;
        }

        return Result;
    }

    MO_RESULT TranslateSocketResult(
        _In_ int TransferredCount,
        _Out_ PMO_UINTN TransferredBytes)
    {
        if (TransferredCount > 0)
        {
            *TransferredBytes = static_cast<MO_UINTN>(TransferredCount);
            g_IoProgress = MO_TRUE;
            return MO_RESULT_SUCCESS_OK;
        }

        *TransferredBytes = 0;
        if (0 == TransferredCount)
        {
            return MO_ALICE_RESULT_CLOSED;
        }

        return (WSAEWOULDBLOCK == ::WSAGetLastError())
            ? MO_RESULT_ERROR_PENDING
            : MO_ALICE_RESULT_CALLBACK_ERROR;
    }

    MO_RESULT MOAPI OnTransportRead(
        _In_opt_ MO_POINTER Context,
        _Out_ MO_POINTER Buffer,
        _In_ MO_UINTN Capacity,
        _Out_ PMO_UINTN Transferred)
    {
        UNREFERENCED_PARAMETER(Context);

        int ReceivedBytes = ::recv(
            g_ClientSocket,
            static_cast<char*>(Buffer),
            static_cast<int>(Capacity),
            0);
        return ::TranslateSocketResult(ReceivedBytes, Transferred);
    }

    MO_RESULT MOAPI OnTransportWrite(
        _In_opt_ MO_POINTER Context,
        _In_ MO_CONSTANT_POINTER Buffer,
        _In_ MO_UINTN Length,
        _Out_ PMO_UINTN Transferred)
    {
        UNREFERENCED_PARAMETER(Context);

        int SentBytes = ::send(
            g_ClientSocket,
            static_cast<char const*>(Buffer),
            static_cast<int>(Length),
            0);
        return ::TranslateSocketResult(SentBytes, Transferred);
    }

    MO_VOID DisconnectClient()
    {
        g_SessionHandle = nullptr;
        if (INVALID_SOCKET != g_ClientSocket)
        {
            ::closesocket(g_ClientSocket);
            g_ClientSocket = INVALID_SOCKET;
            std::printf("Disconnected; waiting for the next client.\n");
            std::fflush(stdout);
        }
    }

    int RunServiceIteration()
    {
        WSANETWORKEVENTS NetworkEvents = {};
        SOCKET ActiveSocket = (INVALID_SOCKET == g_ClientSocket)
            ? g_ListenerSocket : g_ClientSocket;
        WSAEVENT ActiveEvent = (INVALID_SOCKET == g_ClientSocket)
            ? g_ListenerEvent : g_ClientEvent;

        if (SOCKET_ERROR == ::WSAEnumNetworkEvents(
            ActiveSocket,
            ActiveEvent,
            &NetworkEvents))
        {
            std::fprintf(stderr, "Cannot collect socket readiness.\n");
            return -1;
        }

        if (INVALID_SOCKET == g_ClientSocket)
        {
            g_ClientSocket = ::accept(g_ListenerSocket, nullptr, nullptr);
            if (INVALID_SOCKET == g_ClientSocket)
            {
                return 100;
            }

            u_long NonblockingMode = 1;
            int NoDelayEnabled = 1;
            if (::ioctlsocket(g_ClientSocket, FIONBIO, &NonblockingMode) ||
                ::WSAEventSelect(
                    g_ClientSocket,
                    g_ClientEvent,
                    FD_READ | FD_WRITE | FD_CLOSE) ||
                ::setsockopt(
                    g_ClientSocket,
                    IPPROTO_TCP,
                    TCP_NODELAY,
                    reinterpret_cast<char const*>(&NoDelayEnabled),
                    sizeof(NoDelayEnabled)))
            {
                ::DisconnectClient();
                return 0;
            }

            g_Demo = {};
            MO_ALICE_CONFIGURATION Configuration = {};
            Configuration.Read = ::OnTransportRead;
            Configuration.Write = ::OnTransportWrite;
            Configuration.Event = ::OnAliceEvent;
            Configuration.ReceiveBuffer = g_ReceiveBuffer;
            Configuration.ReceiveCapacity = sizeof(g_ReceiveBuffer);
            Configuration.SendBuffer = g_SendBuffer;
            Configuration.SendCapacity = sizeof(g_SendBuffer);

            if (::MoAliceInitialize(
                &g_SessionHandle,
                &g_SessionStorage,
                &Configuration))
            {
                ::DisconnectClient();
                return 0;
            }

            g_ConnectedTick = ::MileGetTickCount();
            std::printf("Client connected.\n");
            std::fflush(stdout);
        }

        for (unsigned int Budget = 0; Budget < 64; ++Budget)
        {
            MO_UINT64 CurrentTick = ::MileGetTickCount();
            g_IoProgress = MO_FALSE;

            MO_RESULT WorkResult = ::StepSessionWork(
                g_SessionHandle,
                CurrentTick);
            MO_RESULT DispatchResult = ::MoAliceDispatch(
                g_SessionHandle,
                MO_ALICE_DISPATCH_SEND_RECEIVE);

            MO_UINT16 CapabilityFlags =
                ::MoAliceGetCapabilities(g_SessionHandle).Flags;
            if ((MO_RESULT_SUCCESS_OK != WorkResult &&
                    MO_RESULT_ERROR_PENDING != WorkResult) ||
                (MO_RESULT_SUCCESS_OK != DispatchResult &&
                    MO_RESULT_ERROR_PENDING != DispatchResult) ||
                (!(CapabilityFlags & MO_ALICE_CAPABILITY_READY) &&
                    CurrentTick - g_ConnectedTick >= 30000))
            {
                ::DisconnectClient();
                return 0;
            }

            if (MO_RESULT_ERROR_PENDING == WorkResult &&
                MO_RESULT_ERROR_PENDING == DispatchResult &&
                !g_IoProgress)
            {
                if (!::GetRemainingAudioDelay(CurrentTick))
                {
                    return 100;
                }

                MO_UINT64 RemainingDelay = ::GetRemainingAudioDelay(
                    ::MileGetTickCount());
                return (RemainingDelay > 100)
                    ? 100 : static_cast<int>(RemainingDelay);
            }
        }

        return 0;
    }

    BOOL WaitForEventsOrDeadline(_In_ int DelayMilliseconds)
    {
        if (!DelayMilliseconds)
        {
            return TRUE;
        }

        LARGE_INTEGER DueTime = {};
        DueTime.QuadPart = -static_cast<LONGLONG>(DelayMilliseconds) * 10000;
        if (!::SetWaitableTimer(
            g_TimerHandle,
            &DueTime,
            0,
            nullptr,
            nullptr,
            FALSE))
        {
            return FALSE;
        }

        HANDLE WaitHandles[2] = {};
        WaitHandles[0] = (INVALID_SOCKET == g_ClientSocket)
            ? g_ListenerEvent : g_ClientEvent;
        WaitHandles[1] = g_TimerHandle;

        DWORD WaitStatus = ::WaitForMultipleObjects(
            2,
            WaitHandles,
            FALSE,
            INFINITE);
        ::CancelWaitableTimer(g_TimerHandle);

        return (
            WAIT_OBJECT_0 == WaitStatus ||
            WAIT_OBJECT_0 + 1 == WaitStatus);
    }

    BOOL WINAPI ConsoleControlHandler(_In_ DWORD ControlEvent)
    {
        if (CTRL_C_EVENT != ControlEvent &&
            CTRL_BREAK_EVENT != ControlEvent &&
            CTRL_CLOSE_EVENT != ControlEvent)
        {
            return FALSE;
        }

        ::InterlockedExchange(&g_StopRequested, 1);
        return TRUE;
    }
}

int main()
{
    std::printf(
        "Mobility Alice for Windows (Development Use)"
        " " MOBILITY_ALICE_VERSION_UTF8_STRING "\n"
        "(c) Kenji Mouri. All rights reserved.\n\n");

    ::InitializeDemoAssets();

    WSADATA WsaData = {};
    if (::WSAStartup(MAKEWORD(2, 2), &WsaData))
    {
        std::fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }

    auto CleanupGuard = Mile::ScopeExitTaskHandler([&]()
    {
        ::DisconnectClient();
        if (INVALID_SOCKET != g_ListenerSocket)
        {
            ::closesocket(g_ListenerSocket);
            g_ListenerSocket = INVALID_SOCKET;
        }
        if (WSA_INVALID_EVENT != g_ClientEvent)
        {
            ::WSACloseEvent(g_ClientEvent);
            g_ClientEvent = WSA_INVALID_EVENT;
        }
        if (WSA_INVALID_EVENT != g_ListenerEvent)
        {
            ::WSACloseEvent(g_ListenerEvent);
            g_ListenerEvent = WSA_INVALID_EVENT;
        }
        if (g_TimerHandle)
        {
            ::CloseHandle(g_TimerHandle);
            g_TimerHandle = nullptr;
        }
        ::WSACleanup();
    });

    g_ListenerEvent = ::WSACreateEvent();
    g_ClientEvent = ::WSACreateEvent();
    g_TimerHandle = ::CreateWaitableTimerExW(
        nullptr,
        nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
        TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (!g_TimerHandle && ERROR_INVALID_PARAMETER == ::GetLastError())
    {
        g_TimerHandle = ::CreateWaitableTimerW(nullptr, FALSE, nullptr);
        std::fprintf(
            stderr,
            "High-resolution timer unavailable; audio pacing may be coarse.\n");
    }

    g_ListenerSocket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    u_long NonblockingMode = 1;
    sockaddr_in ListenAddress = {};
    ListenAddress.sin_family = AF_INET;
    ListenAddress.sin_port = ::htons(13389);
    ListenAddress.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);

    if (INVALID_SOCKET == g_ListenerSocket ||
        WSA_INVALID_EVENT == g_ListenerEvent ||
        WSA_INVALID_EVENT == g_ClientEvent ||
        !g_TimerHandle ||
        ::ioctlsocket(g_ListenerSocket, FIONBIO, &NonblockingMode) ||
        ::bind(
            g_ListenerSocket,
            reinterpret_cast<sockaddr const*>(&ListenAddress),
            sizeof(ListenAddress)) ||
        ::listen(g_ListenerSocket, 1) ||
        ::WSAEventSelect(g_ListenerSocket, g_ListenerEvent, FD_ACCEPT) ||
        !::SetConsoleCtrlHandler(&::ConsoleControlHandler, TRUE))
    {
        std::fprintf(stderr, "Cannot start Alice on 127.0.0.1:13389.\n");
        return 1;
    }

    auto ConsoleHandlerGuard = Mile::ScopeExitTaskHandler([&]()
    {
        ::SetConsoleCtrlHandler(&::ConsoleControlHandler, FALSE);
    });

    std::printf(
        "Listening on 127.0.0.1:13389 (plaintext; no real credentials).\n"
        "Connect: mstsc /v:127.0.0.1:13389; enable audio and clipboard.\n"
        "Metro controls: click a tile or press W / E / B / C / V / P / I.\n"
        "Ctrl+C in this console stops the server.\n");
    std::fflush(stdout);

    while (!::InterlockedCompareExchange(&g_StopRequested, 0, 0))
    {
        int DelayMilliseconds = ::RunServiceIteration();
        if (DelayMilliseconds < 0 ||
            !::WaitForEventsOrDeadline(DelayMilliseconds))
        {
            std::fprintf(
                stderr,
                "Cannot wait for socket or audio deadline.\n");
            return 1;
        }
    }

    return 0;
}
