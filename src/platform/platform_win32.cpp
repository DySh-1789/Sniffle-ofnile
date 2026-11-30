#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>

#include <atomic>
#include <cstring>
#include <vector>

#include "engine/renderer.hpp"
#include "game/game.hpp"

namespace {

constexpr int kDefaultClientW = 1280;
constexpr int kDefaultClientH = 720;

// Audio streaming constants (winmm waveOut with native Win32 event thread)
constexpr int kAudioBuffers = 4;
constexpr int kAudioFramesPerBuf = 1024;

struct Win32Audio {
    HWAVEOUT hWaveOut = nullptr;
    HANDLE hEvent = nullptr;
    HANDLE hThread = nullptr;
    std::atomic<bool> running{false};
    nb::AudioMixer* mixer = nullptr;
    WAVEHDR headers[kAudioBuffers]{};
    std::vector<int16_t> buffers[kAudioBuffers];

    static DWORD WINAPI audioThreadProc(LPVOID param) {
        auto* self = static_cast<Win32Audio*>(param);
        while (self->running.load(std::memory_order_relaxed)) {
            bool queuedAny = false;
            for (int i = 0; i < kAudioBuffers; ++i) {
                if (self->headers[i].dwFlags & WHDR_DONE) {
                    self->mixer->mixStereo(self->buffers[i].data(), kAudioFramesPerBuf);
                    self->headers[i].dwFlags &= ~WHDR_DONE;
                    waveOutWrite(self->hWaveOut, &self->headers[i], sizeof(WAVEHDR));
                    queuedAny = true;
                }
            }
            if (!queuedAny) {
                WaitForSingleObject(self->hEvent, 20);
            }
        }
        return 0;
    }

    bool start(nb::AudioMixer* targetMixer) {
        mixer = targetMixer;
        hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!hEvent) return false;

        WAVEFORMATEX wfx{};
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = 2;
        wfx.nSamplesPerSec = nb::AUDIO_SAMPLE_RATE;
        wfx.wBitsPerSample = 16;
        wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
        wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

        MMRESULT res = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx,
                                   reinterpret_cast<DWORD_PTR>(hEvent), 0, CALLBACK_EVENT);
        if (res != MMSYSERR_NOERROR) {
            CloseHandle(hEvent);
            hEvent = nullptr;
            return false;
        }

        for (int i = 0; i < kAudioBuffers; ++i) {
            buffers[i].assign(static_cast<size_t>(kAudioFramesPerBuf * 2), 0);
            std::memset(&headers[i], 0, sizeof(WAVEHDR));
            headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i].data());
            headers[i].dwBufferLength = static_cast<DWORD>(buffers[i].size() * sizeof(int16_t));
            waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            mixer->mixStereo(buffers[i].data(), kAudioFramesPerBuf);
            waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
        }

        running.store(true, std::memory_order_release);
        hThread = CreateThread(nullptr, 0, audioThreadProc, this, 0, nullptr);
        return true;
    }

    void stop() {
        running.store(false, std::memory_order_release);
        if (hEvent) SetEvent(hEvent);
        if (hThread) {
            WaitForSingleObject(hThread, 1000);
            CloseHandle(hThread);
            hThread = nullptr;
        }
        if (hWaveOut) {
            waveOutReset(hWaveOut);
            for (int i = 0; i < kAudioBuffers; ++i) {
                waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            }
            waveOutClose(hWaveOut);
            hWaveOut = nullptr;
        }
        if (hEvent) {
            CloseHandle(hEvent);
            hEvent = nullptr;
        }
    }
};

struct AppPlatformState {
    HWND hwnd = nullptr;
    bool running = true;
    bool hasFocus = true;
    bool mouseCaptured = false;
    bool cursorHidden = false;
    bool fullscreen = false;
    WINDOWPLACEMENT prevPlacement{};

    bool keys[256]{};
    bool lmbHeld = false;

    // Edge-triggered events accumulated between frames
    bool firePressed = false;
    bool usePressed = false;
    bool toggleMapPressed = false;
    bool pausePressed = false;
    bool menuUpPressed = false;
    bool menuDownPressed = false;
    bool menuConfirmPressed = false;
    bool restartPressed = false;
    int weaponSelect = 0;
    int weaponCycle = 0;

    // Raw Input (WM_INPUT) mouse deltas
    float rawMouseDX = 0.0f;
    float rawMouseDY = 0.0f;

    nb::Game* game = nullptr;
    nb::Renderer* renderer = nullptr;
};

AppPlatformState g_app;

void enableDpiAwareness() {
    // Prefer Per-Monitor V2 DPI awareness on Windows 10/11 via dynamic lookup for broad compatibility
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto rawFn = reinterpret_cast<void*>(GetProcAddress(hUser32, "SetProcessDpiAwarenessContext"));
        auto fn = reinterpret_cast<SetDpiCtxFn>(rawFn);
        if (fn) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (HANDLE)-4
            if (fn(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4)))) {
                return;
            }
        }
    }
    SetProcessDPIAware();
}

void updateCursorClipRect(HWND hwnd) {
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return;
    POINT tl{rc.left, rc.top};
    POINT br{rc.right, rc.bottom};
    ClientToScreen(hwnd, &tl);
    ClientToScreen(hwnd, &br);
    RECT clip{tl.x, tl.y, br.x, br.y};
    if (clip.right > clip.left && clip.bottom > clip.top) {
        ClipCursor(&clip);
    }
}

void setMouseCapture(HWND hwnd, bool capture) {
    if (capture) {
        if (!g_app.hasFocus) return;
        updateCursorClipRect(hwnd);
        if (!g_app.cursorHidden) {
            ShowCursor(FALSE);
            g_app.cursorHidden = true;
        }
        g_app.mouseCaptured = true;
    } else {
        ClipCursor(nullptr);
        if (g_app.cursorHidden) {
            ShowCursor(TRUE);
            g_app.cursorHidden = false;
        }
        g_app.mouseCaptured = false;
        g_app.rawMouseDX = 0.0f;
        g_app.rawMouseDY = 0.0f;
    }
}

void clearHeldInputs() {
    std::memset(g_app.keys, 0, sizeof(g_app.keys));
    g_app.lmbHeld = false;
    g_app.rawMouseDX = 0.0f;
    g_app.rawMouseDY = 0.0f;
}

void toggleFullscreen(HWND hwnd) {
    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    if (!g_app.fullscreen) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(MONITORINFO);
        g_app.prevPlacement.length = sizeof(WINDOWPLACEMENT);
        if (GetWindowPlacement(hwnd, &g_app.prevPlacement) &&
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_app.fullscreen = true;
        }
    } else {
        SetWindowLongPtrW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &g_app.prevPlacement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_app.fullscreen = false;
    }
    if (g_app.mouseCaptured) {
        updateCursorClipRect(hwnd);
    }
}

void registerMouseRawInput(HWND hwnd) {
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;  // HID_USAGE_PAGE_GENERIC
    rid.usUsage = 0x02;      // HID_USAGE_GENERIC_MOUSE
    rid.dwFlags = 0;
    rid.hwndTarget = hwnd;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
}

void presentFramebuffer(HDC hdc, HWND hwnd, const uint32_t* pixels) {
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return;
    int winW = rc.right - rc.left;
    int winH = rc.bottom - rc.top;
    if (winW <= 0 || winH <= 0) return;

    // Preserve exact 16:9 aspect ratio with letterbox/pillarbox black bars
    int dstW = winW;
    int dstH = (winW * nb::SCREEN_H) / nb::SCREEN_W;
    if (dstH > winH) {
        dstH = winH;
        dstW = (winH * nb::SCREEN_W) / nb::SCREEN_H;
    }
    int dstX = (winW - dstW) / 2;
    int dstY = (winH - dstH) / 2;

    HBRUSH blackBrush = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    if (dstY > 0) {
        RECT topBar{0, 0, winW, dstY};
        RECT botBar{0, dstY + dstH, winW, winH};
        FillRect(hdc, &topBar, blackBrush);
        FillRect(hdc, &botBar, blackBrush);
    }
    if (dstX > 0) {
        RECT leftBar{0, dstY, dstX, dstY + dstH};
        RECT rightBar{dstX + dstW, dstY, winW, dstY + dstH};
        FillRect(hdc, &leftBar, blackBrush);
        FillRect(hdc, &rightBar, blackBrush);
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = nb::SCREEN_W;
    bmi.bmiHeader.biHeight = -nb::SCREEN_H;  // Top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    // Nearest-neighbor scaling to keep crisp Doom-style pixels at any window size
    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, dstX, dstY, dstW, dstH,
                  0, 0, nb::SCREEN_W, nb::SCREEN_H,
                  pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE:
            g_app.running = false;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            setMouseCapture(hwnd, false);
            g_app.running = false;
            PostQuitMessage(0);
            return 0;

        case WM_KILLFOCUS:
            g_app.hasFocus = false;
            setMouseCapture(hwnd, false);  // Guarantees ClipCursor(nullptr) on Alt+Tab
            clearHeldInputs();
            return 0;

        case WM_SETFOCUS:
            g_app.hasFocus = true;
            if (g_app.game && g_app.game->wantsMouseCapture()) {
                setMouseCapture(hwnd, true);
            }
            return 0;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                g_app.hasFocus = false;
                setMouseCapture(hwnd, false);
                clearHeldInputs();
            } else {
                g_app.hasFocus = true;
                if (g_app.game && g_app.game->wantsMouseCapture()) {
                    setMouseCapture(hwnd, true);
                }
            }
            return 0;

        case WM_SIZE:
        case WM_MOVE:
            if (g_app.mouseCaptured) {
                updateCursorClipRect(hwnd);
            }
            return 0;

        case WM_ERASEBKGND:
            return 1;  // Prevent flicker; presentFramebuffer paints everything cleanly

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (g_app.renderer) {
                presentFramebuffer(hdc, hwnd, g_app.renderer->framebuffer().data());
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_INPUT: {
            if (!g_app.mouseCaptured || !g_app.hasFocus) return 0;
            UINT size = 0;
            GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER));
            if (size == 0 || size > 256) return 0;
            alignas(8) BYTE buf[256];
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, buf, &size, sizeof(RAWINPUTHEADER)) == size) {
                const RAWINPUT* raw = reinterpret_cast<const RAWINPUT*>(buf);
                if (raw->header.dwType == RIM_TYPEMOUSE) {
                    if ((raw->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                        g_app.rawMouseDX += static_cast<float>(raw->data.mouse.lLastX);
                        g_app.rawMouseDY += static_cast<float>(raw->data.mouse.lLastY);
                    }
                }
            }
            return 0;
        }

        case WM_LBUTTONDOWN:
            if (g_app.game && g_app.game->wantsMouseCapture() && !g_app.mouseCaptured && g_app.hasFocus) {
                setMouseCapture(hwnd, true);
            }
            g_app.lmbHeld = true;
            g_app.firePressed = true;
            if (g_app.game && !g_app.game->wantsMouseCapture()) {
                g_app.menuConfirmPressed = true;
            }
            return 0;

        case WM_LBUTTONUP:
            g_app.lmbHeld = false;
            return 0;

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (delta > 0) g_app.weaponCycle += 1;
            else if (delta < 0) g_app.weaponCycle -= 1;
            return 0;
        }

        case WM_SYSKEYDOWN:
            if (wParam == VK_RETURN && (lParam & (1 << 29))) {
                toggleFullscreen(hwnd);
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        case WM_KEYDOWN: {
            bool repeat = (lParam & (1 << 30)) != 0;
            if (wParam < 256) g_app.keys[wParam] = true;

            if (!repeat) {
                switch (wParam) {
                    case VK_F11:
                        toggleFullscreen(hwnd);
                        break;
                    case VK_ESCAPE:
                        g_app.pausePressed = true;
                        break;
                    case VK_RETURN:
                        g_app.menuConfirmPressed = true;
                        break;
                    case VK_SPACE:
                        g_app.usePressed = true;
                        g_app.menuConfirmPressed = true;
                        break;
                    case 'E':
                        g_app.usePressed = true;
                        break;
                    case 'M':
                    case VK_TAB:
                        g_app.toggleMapPressed = true;
                        break;
                    case 'R':
                        g_app.restartPressed = true;
                        break;
                    case VK_UP:
                    case 'W':
                        g_app.menuUpPressed = true;
                        break;
                    case VK_DOWN:
                    case 'S':
                        g_app.menuDownPressed = true;
                        break;
                    case '1':
                        g_app.weaponSelect = 1;
                        break;
                    case '2':
                        g_app.weaponSelect = 2;
                        break;
                    case '3':
                        g_app.weaponSelect = 3;
                        break;
                    case VK_CONTROL:
                        g_app.firePressed = true;
                        break;
                    default:
                        break;
                }
            }
            return 0;
        }

        case WM_KEYUP:
            if (wParam < 256) g_app.keys[wParam] = false;
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    enableDpiAwareness();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = L"NeonBreach2089WindowClass";

    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    RECT wr{0, 0, kDefaultClientW, kDefaultClientH};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"NEON BREACH // 2089",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, winW, winH,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        return 1;
    }

    g_app.hwnd = hwnd;
    registerMouseRawInput(hwnd);

    nb::Game game;
    nb::Renderer renderer;
    game.init();
    g_app.game = &game;
    g_app.renderer = &renderer;

    Win32Audio audioOut;
    audioOut.start(&game.audio());

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    LARGE_INTEGER freq{};
    LARGE_INTEGER lastTime{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&lastTime);

    HDC hdc = GetDC(hwnd);

    while (g_app.running && !game.shouldQuit()) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                g_app.running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!g_app.running) break;

        // Sync mouse capture with current game state and window focus
        bool wantCapture = game.wantsMouseCapture() && g_app.hasFocus;
        if (wantCapture != g_app.mouseCaptured) {
            setMouseCapture(hwnd, wantCapture);
        }

        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        float dt = static_cast<float>(now.QuadPart - lastTime.QuadPart) / static_cast<float>(freq.QuadPart);
        lastTime = now;
        if (dt > 0.05f) dt = 0.05f;

        nb::InputState input{};
        input.forward = g_app.keys['W'] || g_app.keys[VK_UP];
        input.backward = g_app.keys['S'] || g_app.keys[VK_DOWN];
        input.strafeLeft = g_app.keys['A'];
        input.strafeRight = g_app.keys['D'];
        input.turnLeft = g_app.keys[VK_LEFT];
        input.turnRight = g_app.keys[VK_RIGHT];
        input.sprint = g_app.keys[VK_SHIFT];
        input.fireHeld = g_app.lmbHeld || g_app.keys[VK_CONTROL];
        input.firePressed = g_app.firePressed;
        input.usePressed = g_app.usePressed;
        input.toggleMapPressed = g_app.toggleMapPressed;
        input.pausePressed = g_app.pausePressed;
        input.menuUpPressed = g_app.menuUpPressed;
        input.menuDownPressed = g_app.menuDownPressed;
        input.menuConfirmPressed = g_app.menuConfirmPressed;
        input.restartPressed = g_app.restartPressed;
        input.weaponSelect = g_app.weaponSelect;
        input.weaponCycle = g_app.weaponCycle;
        input.mouseDX = g_app.rawMouseDX;
        input.mouseDY = g_app.rawMouseDY;

        // Reset per-frame edge flags and Raw Input accumulators
        g_app.firePressed = false;
        g_app.usePressed = false;
        g_app.toggleMapPressed = false;
        g_app.pausePressed = false;
        g_app.menuUpPressed = false;
        g_app.menuDownPressed = false;
        g_app.menuConfirmPressed = false;
        g_app.restartPressed = false;
        g_app.weaponSelect = 0;
        g_app.weaponCycle = 0;
        g_app.rawMouseDX = 0.0f;
        g_app.rawMouseDY = 0.0f;

        game.update(dt, input);
        renderer.render(game);
        presentFramebuffer(hdc, hwnd, renderer.framebuffer().data());

        // Gentle pacing when running above ~120 FPS to avoid burning 100% CPU
        LARGE_INTEGER endFrame{};
        QueryPerformanceCounter(&endFrame);
        double frameMs = static_cast<double>(endFrame.QuadPart - now.QuadPart) * 1000.0 /
                         static_cast<double>(freq.QuadPart);
        if (frameMs < 8.0) {
            Sleep(1);
        }
    }

    ReleaseDC(hwnd, hdc);
    setMouseCapture(hwnd, false);
    audioOut.stop();
    return 0;
}
