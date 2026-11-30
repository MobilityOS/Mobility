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

#include <Mile.Helpers.CppBase.h>

#include <Mile.Project.Version.h>

#define MOBILITY_ALICE_VERSION_UTF8_STRING \
    MILE_PROJECT_VERSION_UTF8_STRING " (Build " \
    MILE_PROJECT_MACRO_TO_UTF8_STRING(MILE_PROJECT_VERSION_BUILD) ")"

#include <Mobility.Alice.h>
#include <Mobility.BitmapFont.LaffStd.h>

#include "HelloWorldAudioData.h"

typedef struct _MO_ALICE_WINDOWS_DEMO
{
    MO_ALICE_TEXT_CURSOR Cursor;
    MO_UINT32 AudioPosition;
    MO_UINT32 AudioPhase;
    MO_UINT32 AudioStarted;
    MO_UINT32 AudioDue;
    MO_UINT8 Cue;
    MO_UINT8 Selection;
    MO_UINT8 PaintStep;
    MO_BOOL Closing;
    MO_BOOL Scheduled;
    MO_BOOL CopyRequested;
} MO_ALICE_WINDOWS_DEMO, * PMO_ALICE_WINDOWS_DEMO;

static MO_ALICE_WINDOWS_DEMO g_Demo = {};
static MO_CONST MO_WIDE_CHAR g_CopyText[] = L"Mobility Alice";

static MO_VOID ResetPaint()
{
    g_Demo.PaintStep = 0;
    g_Demo.Cursor = {};
}

static MO_VOID MOAPI DemoEvent(
    MO_POINTER Context,
    MO_ALICE_SESSION_HANDLE Session,
    MO_CONST MO_ALICE_EVENT* Event)
{
    (void)Context;
    if (MO_ALICE_EVENT_READY == Event->Type ||
        MO_ALICE_EVENT_REPAINT == Event->Type ||
        MO_ALICE_EVENT_AUDIO_CHANGED == Event->Type)
    {
        ::ResetPaint();
    }
    if (MO_ALICE_EVENT_AUDIO_CHANGED == Event->Type &&
        !(::MoAliceGetCapabilities(Session).Flags & MO_ALICE_CAPABILITY_AUDIO))
    {
        g_Demo.Cue = 0;
        g_Demo.Closing = g_Demo.Scheduled = MO_FALSE;
    }
    if (MO_ALICE_EVENT_INPUT != Event->Type)
    {
        return;
    }
    MO_UINT8 Cue = 0;
    MO_UINT16 Key = Event->Payload.Input.First;
    MO_UINT16 Flags = Event->Payload.Input.Flags;
    if (MO_ALICE_INPUT_SCANCODE == Event->Payload.Input.Message &&
        !(Flags & MO_ALICE_KEYBOARD_RELEASE))
    {
        Cue = (0x11 == Key) ? 1 : ((0x12 == Key) ? 2 : 0); // W / E.
        if (0x2E == Key) // C: explicit publication, not OS clipboard access.
        {
            g_Demo.CopyRequested = MO_TRUE;
        }
    }
    if (MO_ALICE_INPUT_POINTER == Event->Payload.Input.Message &&
        (Flags & MO_ALICE_POINTER_LEFT_BUTTON) &&
        (Flags & MO_ALICE_POINTER_DOWN) &&
        Event->Payload.Input.Second >= 80 &&
        Event->Payload.Input.Second < 144)
    {
        Cue = (Key >= 16 && Key < 192) ? 1 :
            ((Key >= 208 && Key < 384) ? 2 : 0);
    }
    if (Cue)
    {
        g_Demo.Selection = Cue;
        if (::MoAliceGetCapabilities(Session).Flags & MO_ALICE_CAPABILITY_AUDIO)
        {
            // Replace only unaccepted work; never reset the protocol credits.
            g_Demo.Cue = Cue;
            g_Demo.AudioPosition = g_Demo.AudioPhase = 0;
            g_Demo.Closing = g_Demo.Scheduled = MO_FALSE;
        }
        ::ResetPaint();
    }
}

static MO_RESULT Paint(MO_ALICE_SESSION_HANDLE Session, MO_UINT16 Flags)
{
    if (g_Demo.PaintStep >= 8)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    MO_ALICE_RECTANGLE Box = {};
    MO_RESULT Result;
    if (g_Demo.PaintStep < 3)
    {
        Box.Size = ::MoAliceGetCapabilities(Session).Size;
        MO_UINT32 Color = 0x182430;
        if (g_Demo.PaintStep)
        {
            Box.Position = { 16, 80 };
            if (2 == g_Demo.PaintStep)
            {
                Box.Position.X = 208;
            }
            Box.Size = { 176, 64 };
            Color = (1 == g_Demo.PaintStep) ? 0x986020 : 0x983030;
            if (g_Demo.Selection == g_Demo.PaintStep)
            {
                Color += 0x202020;
            }
        }
        Result = ::MoAliceDrawRectangle(Session, &Box, Color, MO_TRUE, nullptr);
    }
    else
    {
        MO_GRAPHICS_POINT Position = { 16, 16 };
        PMO_CONSTANT_CHAR Label = "Mobility Alice";
        switch (g_Demo.PaintStep)
        {
        case 4: Position = { 32, 102 }; Label = "WARNING [W]"; break;
        case 5: Position = { 224, 102 }; Label = "ERROR [E]"; break;
        case 6:
            Position.Y = 176;
            Label = (Flags & MO_ALICE_CAPABILITY_AUDIO)
                ? "PCM ready: click a tile or press W / E"
                : "PCM unavailable: enable client audio redirection";
            break;
        case 7:
            Position.Y = 208;
            Label = (Flags & MO_ALICE_CAPABILITY_CLIPBOARD)
                ? "C: copy demo text to the RDP clipboard"
                : "Clipboard channel unavailable";
            break;
        }
        MO_WIDE_CHAR Text[64] = {};
        MO_UINTN Count = 0;
        while (Label[Count] && Count < MO_ARRAY_SIZE(Text))
        {
            Text[Count] = ((MO_WIDE_CHAR)Label[Count]);
            ++Count;
        }
        Result = ::MoAliceDrawText(Session, &MoBitmapFontLaffStd, Position,
            Text, Count, 0xFFFFFF, 1, nullptr, &g_Demo.Cursor);
        if (MO_RESULT_SUCCESS_OK == Result && g_Demo.Cursor.Index < Count)
        {
            return Result; // OK can complete just one bounded text slice.
        }
    }
    if (MO_RESULT_SUCCESS_OK == Result)
    {
        ++g_Demo.PaintStep;
        g_Demo.Cursor = {};
    }
    return Result;
}

static MO_UINT32 AudioDelay(MO_UINT32 Now)
{
    if (!g_Demo.Scheduled || (!g_Demo.Cue && !g_Demo.Closing))
    {
        return 0;
    }
    MO_UINT32 Delay = g_Demo.AudioDue - Now;
    return (Delay < 0x80000000U) ? Delay : 0;
}

static MO_RESULT Audio(MO_ALICE_SESSION_HANDLE Session, MO_UINT32 Now)
{
    if (!g_Demo.Cue && !g_Demo.Closing)
    {
        return MO_RESULT_ERROR_PENDING;
    }
    if (::AudioDelay(Now))
    {
        return MO_RESULT_ERROR_PENDING;
    }
    if (g_Demo.Cue)
    {
        MO_CONST MO_UINT8* Samples = (1 == g_Demo.Cue)
            ? g_WarningSamples : g_ErrorSamples;
        MO_UINT32 Total = ((MO_UINT32)((1 == g_Demo.Cue)
            ? sizeof(g_WarningSamples) : sizeof(g_ErrorSamples))) / 2;
        MO_UINT32 Previous = g_Demo.AudioPosition;
        MO_UINTN Remaining = (Total - Previous) * 2;
        MO_UINTN Length = (Remaining < 398) ? Remaining : 398;
        if (Remaining > Length && Remaining - Length < 8)
        {
            Length = Remaining - 8;
        }
        MO_UINTN Accepted = 0;
        MO_RESULT Result = ::MoAliceWriteAudio(Session, 22050, 1, 16,
            Samples + Previous * 2, Length, &g_Demo.AudioPhase,
            Length == Remaining, ((MO_UINT16)Now), &Accepted);
        if (MO_RESULT_SUCCESS_OK != Result)
        {
            return Result;
        }
        // Match the existing demo: 199 source frames, two-piece priming,
        // sample-based deadlines, and bounded recovery after >9 ms lateness.
        if (!g_Demo.Scheduled || Now - g_Demo.AudioDue > 9)
        {
            g_Demo.AudioStarted = Now - Previous * 1000 / 22050;
        }
        g_Demo.Scheduled = MO_TRUE;
        g_Demo.AudioPosition += ((MO_UINT32)Accepted) / 2;
        MO_UINT32 Position = g_Demo.AudioPosition;
        MO_UINT32 Due = (Position == Total) ? Position :
            ((Position > 199) ? (Position - 199) : 0);
        g_Demo.AudioDue = g_Demo.AudioStarted + Due * 1000 / 22050;
        if (Position < Total)
        {
            return MO_RESULT_SUCCESS_OK;
        }
        g_Demo.Cue = 0;
        g_Demo.Closing = MO_TRUE;
        return MO_RESULT_SUCCESS_OK;
    }
    MO_RESULT Result = ::MoAliceCloseAudio(Session);
    if (MO_RESULT_SUCCESS_OK == Result)
    {
        g_Demo.Closing = MO_FALSE;
    }
    return Result;
}

static MO_RESULT Tick(MO_ALICE_SESSION_HANDLE Session, MO_UINT32 Now)
{
    MO_UINT16 Flags = ::MoAliceGetCapabilities(Session).Flags;
    if (!(Flags & MO_ALICE_CAPABILITY_READY))
    {
        return MO_RESULT_ERROR_PENDING;
    }
    MO_RESULT Result = ::Paint(Session, Flags);
    if (MO_RESULT_SUCCESS_OK != Result && MO_RESULT_ERROR_PENDING != Result)
    {
        return Result;
    }
    MO_RESULT Sound = ::Audio(Session, Now);
    if (MO_RESULT_SUCCESS_OK != Sound && MO_RESULT_ERROR_PENDING != Sound)
    {
        return Sound;
    }
    if (MO_RESULT_SUCCESS_OK == Sound && MO_RESULT_ERROR_PENDING == Result)
    {
        Result = Sound;
    }
    if (g_Demo.CopyRequested)
    {
        if (Flags & MO_ALICE_CAPABILITY_CLIPBOARD)
        {
            MO_RESULT Copy = ::MoAliceWriteClipboard(Session, g_CopyText,
                MO_ARRAY_SIZE(g_CopyText));
            if (MO_RESULT_SUCCESS_OK != Copy)
            {
                return Copy;
            }
            Result = Copy;
        }
        g_Demo.CopyRequested = MO_FALSE;
    }
    return Result;
}

static SOCKET g_Listener = INVALID_SOCKET;
static SOCKET g_Client = INVALID_SOCKET;
static WSAEVENT g_ListenerEvent = WSA_INVALID_EVENT;
static WSAEVENT g_ClientEvent = WSA_INVALID_EVENT;
static HANDLE g_Timer = nullptr;
static MO_ALICE_SESSION_STORAGE g_Storage = {};
static MO_ALICE_SESSION_HANDLE g_Session = nullptr;
static MO_UINT8 g_Receive[16384], g_Send[16384];
static LARGE_INTEGER g_Frequency = {};
static MO_UINT32 g_ConnectedAt = 0;
static volatile LONG g_Stop = 0;
static MO_BOOL g_IoProgress = MO_FALSE;

static MO_UINT32 Milliseconds()
{
    LARGE_INTEGER Counter;
    ::QueryPerformanceCounter(&Counter);
    return ((MO_UINT32)((Counter.QuadPart / g_Frequency.QuadPart) * 1000 +
        (Counter.QuadPart % g_Frequency.QuadPart) * 1000 /
        g_Frequency.QuadPart));
}

static MO_RESULT SocketResult(int Count, PMO_UINTN Transferred)
{
    if (Count > 0)
    {
        *Transferred = ((MO_UINTN)Count);
        g_IoProgress = MO_TRUE;
        return MO_RESULT_SUCCESS_OK;
    }
    *Transferred = 0;
    if (!Count)
    {
        return MO_ALICE_RESULT_CLOSED;
    }
    return (WSAEWOULDBLOCK == ::WSAGetLastError())
        ? MO_RESULT_ERROR_PENDING : MO_ALICE_RESULT_CALLBACK_ERROR;
}

static MO_RESULT MOAPI Read(
    MO_POINTER Context, MO_POINTER Buffer, MO_UINTN Capacity,
    PMO_UINTN Transferred)
{
    (void)Context;
    // Alice only supplies ranges within this demo's 16 KiB buffers.
    return ::SocketResult(::recv(g_Client, ((char*)Buffer), ((int)Capacity), 0),
        Transferred);
}

static MO_RESULT MOAPI Write(
    MO_POINTER Context, MO_CONSTANT_POINTER Buffer, MO_UINTN Length,
    PMO_UINTN Transferred)
{
    (void)Context;
    return ::SocketResult(::send(g_Client, ((const char*)Buffer),
        ((int)Length), 0), Transferred);
}

static MO_VOID Disconnect()
{
    g_Session = nullptr; // No active Dispatch/callback when this is called.
    if (INVALID_SOCKET != g_Client)
    {
        ::closesocket(g_Client);
        g_Client = INVALID_SOCKET;
        ::puts("Disconnected; waiting for the next client.");
        ::fflush(stdout);
    }
}

static int Service()
{
    WSANETWORKEVENTS Events = {};
    SOCKET Active = (INVALID_SOCKET == g_Client) ? g_Listener : g_Client;
    WSAEVENT Event = (INVALID_SOCKET == g_Client)
        ? g_ListenerEvent
        : g_ClientEvent;
    if (SOCKET_ERROR == ::WSAEnumNetworkEvents(Active, Event, &Events))
    {
        ::fputs("Cannot collect socket readiness.\n", stderr);
        return -1;
    }
    if (INVALID_SOCKET == g_Client)
    {
        g_Client = ::accept(g_Listener, nullptr, nullptr);
        if (INVALID_SOCKET == g_Client)
        {
            return 100;
        }
        u_long Nonblocking = 1;
        int Enabled = 1;
        if (::ioctlsocket(g_Client, FIONBIO, &Nonblocking) ||
            ::WSAEventSelect(
                g_Client,
                g_ClientEvent,
                FD_READ | FD_WRITE | FD_CLOSE) ||
            ::setsockopt(g_Client, IPPROTO_TCP, TCP_NODELAY,
                ((const char*)&Enabled), sizeof(Enabled)))
        {
            ::Disconnect();
            return 0;
        }
        g_Demo = {};
        MO_ALICE_CONFIGURATION Configuration = {};
        Configuration.Read = ::Read;
        Configuration.Write = ::Write;
        Configuration.Event = ::DemoEvent;
        Configuration.ReceiveBuffer = g_Receive;
        Configuration.ReceiveCapacity = sizeof(g_Receive);
        Configuration.SendBuffer = g_Send;
        Configuration.SendCapacity = sizeof(g_Send);
        if (::MoAliceInitialize(&g_Session, &g_Storage, &Configuration))
        {
            ::Disconnect();
            return 0;
        }
        g_ConnectedAt = ::Milliseconds();
        ::puts("Client connected.");
        ::fflush(stdout);
    }
    for (unsigned int Budget = 0; Budget < 64; ++Budget)
    {
        MO_UINT32 Now = ::Milliseconds();
        g_IoProgress = MO_FALSE;
        MO_RESULT Work = ::Tick(g_Session, Now);
        MO_RESULT Io = ::MoAliceDispatch(g_Session,
            MO_ALICE_DISPATCH_SEND_RECEIVE);
        if ((MO_RESULT_SUCCESS_OK != Work && MO_RESULT_ERROR_PENDING != Work) ||
            (MO_RESULT_SUCCESS_OK != Io && MO_RESULT_ERROR_PENDING != Io) ||
            (!(::MoAliceGetCapabilities(g_Session).Flags &
                MO_ALICE_CAPABILITY_READY) && Now - g_ConnectedAt >= 30000))
        {
            ::Disconnect();
            return 0;
        }
        if (MO_RESULT_ERROR_PENDING == Work &&
            MO_RESULT_ERROR_PENDING == Io && !g_IoProgress)
        {
            // No future audio deadline means wait for transport, not a spin.
            // Re-read time so work crossing a deadline is retried immediately.
            return ::AudioDelay(Now)
                ? ((int)::AudioDelay(::Milliseconds()))
                : 100;
        }
    }
    return 0; // A bounded batch exhausted its budget; continue without a wait.
}

static BOOL Wait(int Delay)
{
    if (!Delay)
    {
        return TRUE;
    }
    // This timer affects only this wait, not the system timer resolution.
    LARGE_INTEGER Due;
    Due.QuadPart = -((LONGLONG)Delay) * 10000; // Relative 100-ns units.
    if (!::SetWaitableTimer(g_Timer, &Due, 0, nullptr, nullptr, FALSE))
    {
        return FALSE;
    }
    HANDLE Handles[2] =
    {
        (INVALID_SOCKET == g_Client) ? g_ListenerEvent : g_ClientEvent,
        g_Timer
    };
    DWORD Result = ::WaitForMultipleObjects(2, Handles, FALSE, INFINITE);
    ::CancelWaitableTimer(g_Timer);
    return WAIT_OBJECT_0 == Result || WAIT_OBJECT_0 + 1 == Result;
}

static BOOL WINAPI ConsoleControl(DWORD Event)
{
    if (CTRL_C_EVENT != Event && CTRL_BREAK_EVENT != Event &&
        CTRL_CLOSE_EVENT != Event)
    {
        return FALSE;
    }
    // Signal only; the main thread owns all Alice/socket I/O.
    ::InterlockedExchange(&g_Stop, 1);
    return TRUE;
}

int main()
{
    WSADATA Data;
    if (::WSAStartup(MAKEWORD(2, 2), &Data))
    {
        ::fputs("WSAStartup failed.\n", stderr);
        return 1;
    }
    g_ListenerEvent = ::WSACreateEvent();
    g_ClientEvent = ::WSACreateEvent();
    g_Timer = ::CreateWaitableTimerExW(
        nullptr,
        nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
        TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (!g_Timer && ERROR_INVALID_PARAMETER == ::GetLastError())
    {
        g_Timer = ::CreateWaitableTimerW(nullptr, FALSE, nullptr);
        ::fputs(
            "High-resolution timer unavailable; audio pacing may be coarse.\n",
            stderr);
    }
    g_Listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    u_long Nonblocking = 1;
    sockaddr_in Address = {};
    Address.sin_family = AF_INET;
    Address.sin_port = ::htons(13389);
    Address.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    int Result = 1;
    if (INVALID_SOCKET != g_Listener &&
        WSA_INVALID_EVENT != g_ListenerEvent &&
        WSA_INVALID_EVENT != g_ClientEvent &&
        g_Timer &&
        !::ioctlsocket(g_Listener, FIONBIO, &Nonblocking) &&
        !::bind(g_Listener, ((const sockaddr*)&Address), sizeof(Address)) &&
        !::listen(g_Listener, 1) &&
        !::WSAEventSelect(g_Listener, g_ListenerEvent, FD_ACCEPT) &&
        ::QueryPerformanceFrequency(&g_Frequency) &&
        ::SetConsoleCtrlHandler(::ConsoleControl, TRUE))
    {
        ::puts("Mobility Alice - Windows console demo\n"
            "Listening on 127.0.0.1:13389 (plaintext; no real credentials).\n"
            "Connect: mstsc /v:127.0.0.1:13389; enable client audio.\n"
            "In RDP: W / E or click a tile; C copies demo text.\n"
            "Ctrl+C in this console stops the server.");
        ::fflush(stdout);
        Result = 0;
        while (!::InterlockedCompareExchange(&g_Stop, 0, 0))
        {
            int Delay = ::Service();
            if (Delay < 0 || !::Wait(Delay))
            {
                ::fputs("Cannot wait for socket or audio deadline.\n", stderr);
                Result = 1;
                break;
            }
        }
        ::SetConsoleCtrlHandler(::ConsoleControl, FALSE);
    }
    else
    {
        ::fputs("Cannot start Alice on 127.0.0.1:13389.\n", stderr);
    }
    ::Disconnect();
    if (INVALID_SOCKET != g_Listener)
    {
        ::closesocket(g_Listener);
    }
    if (WSA_INVALID_EVENT != g_ClientEvent)
    {
        ::WSACloseEvent(g_ClientEvent);
    }
    if (WSA_INVALID_EVENT != g_ListenerEvent)
    {
        ::WSACloseEvent(g_ListenerEvent);
    }
    if (g_Timer)
    {
        ::CloseHandle(g_Timer);
    }
    ::WSACleanup();
    return Result;
}
