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
#include <cwchar>

namespace
{
    typedef struct _MO_ALICE_WINDOWS_DEMO
    {
        MO_ALICE_TEXT_CURSOR Cursor;
        MO_UINT64 AudioStartedTick;
        MO_UINT64 AudioDueTick;
        MO_UINT32 AudioPosition;
        MO_UINT32 AudioPhase;
        MO_UINT8 Cue;
        MO_UINT8 Selection;
        MO_UINT8 PaintStep;
        MO_BOOL Closing;
        MO_BOOL Scheduled;
        MO_BOOL CopyRequested;
    } MO_ALICE_WINDOWS_DEMO, *PMO_ALICE_WINDOWS_DEMO;

    MO_ALICE_WINDOWS_DEMO g_Demo = {};
    MO_CONST MO_WIDE_CHAR g_CopyText[] = L"Mobility Alice";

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

    MO_VOID ResetPaintState()
    {
        g_Demo.PaintStep = 0;
        g_Demo.Cursor = {};
    }

    MO_VOID MOAPI OnAliceEvent(
        _In_opt_ MO_POINTER Context,
        _In_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_CONST MO_ALICE_EVENT* Event)
    {
        UNREFERENCED_PARAMETER(Context);

        if (MO_ALICE_EVENT_READY == Event->Type ||
            MO_ALICE_EVENT_REPAINT == Event->Type ||
            MO_ALICE_EVENT_AUDIO_CHANGED == Event->Type)
        {
            ::ResetPaintState();
        }

        if (MO_ALICE_EVENT_AUDIO_CHANGED == Event->Type &&
            !(::MoAliceGetCapabilities(Session).Flags &
                MO_ALICE_CAPABILITY_AUDIO))
        {
            g_Demo.Cue = 0;
            g_Demo.Closing = MO_FALSE;
            g_Demo.Scheduled = MO_FALSE;
        }

        if (MO_ALICE_EVENT_INPUT != Event->Type)
        {
            return;
        }

        MO_UINT8 SelectedCue = 0;
        MO_UINT16 FirstValue = Event->Payload.Input.First;
        MO_UINT16 InputFlags = Event->Payload.Input.Flags;

        if (MO_ALICE_INPUT_SCANCODE == Event->Payload.Input.Message &&
            !(InputFlags & MO_ALICE_KEYBOARD_RELEASE))
        {
            if (0x11 == FirstValue) // W
            {
                SelectedCue = 1;
            }
            else if (0x12 == FirstValue) // E
            {
                SelectedCue = 2;
            }
            else if (0x2E == FirstValue) // C
            {
                g_Demo.CopyRequested = MO_TRUE;
            }
        }

        if (MO_ALICE_INPUT_POINTER == Event->Payload.Input.Message &&
            (InputFlags & MO_ALICE_POINTER_LEFT_BUTTON) &&
            (InputFlags & MO_ALICE_POINTER_DOWN) &&
            Event->Payload.Input.Second >= 80 &&
            Event->Payload.Input.Second < 144)
        {
            if (FirstValue >= 16 && FirstValue < 192)
            {
                SelectedCue = 1;
            }
            else if (FirstValue >= 208 && FirstValue < 384)
            {
                SelectedCue = 2;
            }
        }

        if (SelectedCue)
        {
            g_Demo.Selection = SelectedCue;
            if (::MoAliceGetCapabilities(Session).Flags &
                MO_ALICE_CAPABILITY_AUDIO)
            {
                // Replace only unaccepted work; keep protocol credits intact.
                g_Demo.Cue = SelectedCue;
                g_Demo.AudioPosition = 0;
                g_Demo.AudioPhase = 0;
                g_Demo.Closing = MO_FALSE;
                g_Demo.Scheduled = MO_FALSE;
            }
            ::ResetPaintState();
        }
    }

    MO_RESULT PaintInterfaceStep(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT16 CapabilityFlags)
    {
        if (g_Demo.PaintStep >= 8)
        {
            return MO_RESULT_ERROR_PENDING;
        }

        MO_RESULT Result = MO_RESULT_SUCCESS_OK;

        if (g_Demo.PaintStep < 3)
        {
            MO_ALICE_RECTANGLE Rectangle = {};
            Rectangle.Size = ::MoAliceGetCapabilities(Session).Size;
            MO_UINT32 Color = 0x182430;

            if (g_Demo.PaintStep)
            {
                Rectangle.Position.X = (2 == g_Demo.PaintStep) ? 208 : 16;
                Rectangle.Position.Y = 80;
                Rectangle.Size.Width = 176;
                Rectangle.Size.Height = 64;
                Color = (1 == g_Demo.PaintStep) ? 0x986020 : 0x983030;
                if (g_Demo.Selection == g_Demo.PaintStep)
                {
                    Color += 0x202020;
                }
            }

            Result = ::MoAliceDrawRectangle(
                Session,
                &Rectangle,
                Color,
                MO_TRUE,
                nullptr);
        }
        else
        {
            MO_GRAPHICS_POINT Position = {};
            Position.X = 16;
            Position.Y = 16;
            MO_CONSTANT_WIDE_STRING Label = L"Mobility Alice";

            switch (g_Demo.PaintStep)
            {
            case 4:
                Position.X = 32;
                Position.Y = 102;
                Label = L"WARNING [W]";
                break;
            case 5:
                Position.X = 224;
                Position.Y = 102;
                Label = L"ERROR [E]";
                break;
            case 6:
                Position.Y = 176;
                Label = (CapabilityFlags & MO_ALICE_CAPABILITY_AUDIO)
                    ? L"PCM ready: click a tile or press W / E"
                    : L"PCM unavailable: enable client audio redirection";
                break;
            case 7:
                Position.Y = 208;
                Label = (CapabilityFlags & MO_ALICE_CAPABILITY_CLIPBOARD)
                    ? L"C: copy demo text to the RDP clipboard"
                    : L"Clipboard channel unavailable";
                break;
            default:
                break;
            }

            MO_UINTN CharacterCount = ::wcslen(Label);
            Result = ::MoAliceDrawText(
                Session,
                &MoBitmapFontLaffStd,
                Position,
                Label,
                CharacterCount,
                0xFFFFFF,
                1,
                nullptr,
                &g_Demo.Cursor);
            if (MO_RESULT_SUCCESS_OK == Result &&
                g_Demo.Cursor.Index < CharacterCount)
            {
                return Result;
            }
        }

        if (MO_RESULT_SUCCESS_OK == Result)
        {
            ++g_Demo.PaintStep;
            g_Demo.Cursor = {};
        }

        return Result;
    }

    MO_UINT64 GetRemainingAudioDelay(
        _In_ MO_UINT64 CurrentTick)
    {
        if (!g_Demo.Scheduled || (!g_Demo.Cue && !g_Demo.Closing))
        {
            return 0;
        }

        return (g_Demo.AudioDueTick > CurrentTick)
            ? (g_Demo.AudioDueTick - CurrentTick)
            : 0;
    }

    MO_RESULT PumpAudioStream(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT64 CurrentTick)
    {
        if (!g_Demo.Cue && !g_Demo.Closing)
        {
            return MO_RESULT_ERROR_PENDING;
        }

        if (::GetRemainingAudioDelay(CurrentTick))
        {
            return MO_RESULT_ERROR_PENDING;
        }

        if (g_Demo.Cue)
        {
            MO_CONST MO_UINT8* Samples = (1 == g_Demo.Cue)
                ? g_WarningSamples
                : g_ErrorSamples;
            MO_UINT32 TotalFrames = static_cast<MO_UINT32>(
                ((1 == g_Demo.Cue)
                    ? sizeof(g_WarningSamples)
                    : sizeof(g_ErrorSamples)) / 2);
            MO_UINT32 PreviousFrame = g_Demo.AudioPosition;
            MO_UINTN RemainingBytes = (TotalFrames - PreviousFrame) * 2;
            MO_UINTN SliceLength = (RemainingBytes < 398)
                ? RemainingBytes
                : 398;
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

            if (CurrentFrame < TotalFrames)
            {
                return MO_RESULT_SUCCESS_OK;
            }

            g_Demo.Cue = 0;
            g_Demo.Closing = MO_TRUE;
            return MO_RESULT_SUCCESS_OK;
        }

        MO_RESULT CloseResult = ::MoAliceCloseAudio(Session);
        if (MO_RESULT_SUCCESS_OK == CloseResult)
        {
            g_Demo.Closing = MO_FALSE;
        }

        return CloseResult;
    }

    MO_RESULT StepSessionWork(
        _Inout_ MO_ALICE_SESSION_HANDLE Session,
        _In_ MO_UINT64 CurrentTick)
    {
        MO_UINT16 CapabilityFlags = ::MoAliceGetCapabilities(Session).Flags;
        if (!(CapabilityFlags & MO_ALICE_CAPABILITY_READY))
        {
            return MO_RESULT_ERROR_PENDING;
        }

        MO_RESULT Result = ::PaintInterfaceStep(Session, CapabilityFlags);
        if (MO_RESULT_SUCCESS_OK != Result &&
            MO_RESULT_ERROR_PENDING != Result)
        {
            return Result;
        }

        MO_RESULT AudioResult = ::PumpAudioStream(Session, CurrentTick);
        if (MO_RESULT_SUCCESS_OK != AudioResult &&
            MO_RESULT_ERROR_PENDING != AudioResult)
        {
            return AudioResult;
        }

        if (MO_RESULT_SUCCESS_OK == AudioResult &&
            MO_RESULT_ERROR_PENDING == Result)
        {
            Result = AudioResult;
        }

        if (g_Demo.CopyRequested)
        {
            if (CapabilityFlags & MO_ALICE_CAPABILITY_CLIPBOARD)
            {
                MO_RESULT CopyResult = ::MoAliceWriteClipboard(
                    Session,
                    g_CopyText,
                    MO_ARRAY_SIZE(g_CopyText) - 1);
                if (MO_RESULT_SUCCESS_OK != CopyResult)
                {
                    return CopyResult;
                }
                Result = CopyResult;
            }
            g_Demo.CopyRequested = MO_FALSE;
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
            ? g_ListenerSocket
            : g_ClientSocket;
        WSAEVENT ActiveEvent = (INVALID_SOCKET == g_ClientSocket)
            ? g_ListenerEvent
            : g_ClientEvent;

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
                // Re-read time so work crossing a deadline retries promptly.
                if (!::GetRemainingAudioDelay(CurrentTick))
                {
                    return 100;
                }

                MO_UINT64 RemainingDelay = ::GetRemainingAudioDelay(
                    ::MileGetTickCount());
                return (RemainingDelay > 100)
                    ? 100
                    : static_cast<int>(RemainingDelay);
            }
        }

        return 0;
    }

    BOOL WaitForEventsOrDeadline(
        _In_ int DelayMilliseconds)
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
            ? g_ListenerEvent
            : g_ClientEvent;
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

    BOOL WINAPI ConsoleControlHandler(
        _In_ DWORD ControlEvent)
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
        "Connect: mstsc /v:127.0.0.1:13389; enable client audio.\n"
        "In RDP: W / E or click a tile; C copies demo text.\n"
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
