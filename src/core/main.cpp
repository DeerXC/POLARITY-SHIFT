#include <Windows.h>
#include <imm.h>
#include <combaseapi.h>

#include <thread>

#include "core/DirectX.h"
#include "core/Renderer2D.h"
#include "game/Game.h"
#include "core/AssetManager.h"
#include "resource.h"
#include "core/GameTimer.h"
#include "core/GameInput.h"
#include "core/GameAudio.h"
#include "core/DisplaySystem.h"
#include "game/GameSave.h"
#include "core/TextRenderer.h"
#include "core/PostFx.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "imm32.lib")

namespace
{
constexpr int SCREEN_WIDTH = 1280;
constexpr int SCREEN_HEIGHT = 720;

constexpr int MAX_UPDATES_PER_FRAME = 5;

constexpr char WINDOW_CLASS[] = "DirectXShootingWindow";

constexpr char WINDOW_TITLE[] = "POLARITY SHIFT";

// the arrow, or no cursor while the game hides it (the arrow is loaded once)
void ApplyGameCursor()
{
    static const HCURSOR arrow = LoadCursor(nullptr, IDC_ARROW);
    SetCursor(Game_ShouldHideMouseCursor() ? nullptr : arrow);
}

// COM for as long as the program runs
struct ComScope
{
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComScope() = default;
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;
    ~ComScope()
    {
        if (SUCCEEDED(result)) CoUninitialize();
    }
};

HWND CreateGameWindow(HINSTANCE instance);
bool InitializeSystems(HWND window);
void FinalizeSystems();
bool PumpMessages();
void RunFrame();
}

// A laptop with two graphics chips (integrated + dedicated) runs a game on the slow one unless the program asks for the fast one.
// (DirectXSystem::Initialize also picks the high performance adapter by itself.)
extern "C"
{
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

LRESULT CALLBACK WndProc(HWND windowHandle, UINT message, WPARAM wParam, LPARAM lParam);

int APIENTRY WinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE /*previousInstance*/, _In_ LPSTR /*commandLine*/, _In_ int showCommand)
{
    SetProcessDPIAware();
    const ComScope com;
    ImmDisableIME(GetCurrentThreadId());

    const HWND windowHandle = CreateGameWindow(instance);
    if (windowHandle == nullptr) return 0;

    if (InitializeSystems(windowHandle))
    {
        ShowWindow(windowHandle, showCommand);
        UpdateWindow(windowHandle);
        while (PumpMessages())
            RunFrame();
    }
    FinalizeSystems();
    return 0;
}

namespace
{
HWND CreateGameWindow(HINSTANCE instance)
{
    WNDCLASSEXA windowClass{};
    windowClass.cbSize = sizeof(WNDCLASSEXA);
    windowClass.lpfnWndProc = WndProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = WINDOW_CLASS;
    windowClass.hIcon = static_cast<HICON>(LoadImageA(instance, MAKEINTRESOURCEA(IDI_APP), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    windowClass.hIconSm = static_cast<HICON>(LoadImageA(instance, MAKEINTRESOURCEA(IDI_APP), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    if (RegisterClassExA(&windowClass) == 0)
    {
        MessageBoxA(nullptr, "RegisterClassEx failed.", "Error", MB_OK | MB_ICONERROR);
        return nullptr;
    }

    constexpr DWORD STYLE = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    RECT rect{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
    AdjustWindowRect(&rect, STYLE, FALSE);
    const HWND window = CreateWindowA(WINDOW_CLASS, WINDOW_TITLE, STYLE, CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance,
                                      nullptr);
    if (window == nullptr) MessageBoxA(nullptr, "CreateWindow failed.", "Error", MB_OK | MB_ICONERROR);
    return window;
}

// false: the game cannot run (the part that failed has told the player why)
bool InitializeSystems(HWND window)
{
    if (!DirectXSystem::Initialize(window, SCREEN_WIDTH, SCREEN_HEIGHT)) return false;
    DisplaySystem::Initialize(window);
    if (!Renderer2D_Initialize() || !TextRenderer::Initialize()) return false;
    PostFx::Initialize(); // (not fatal: without it the picture goes straight to the screen)
    if (!AssetManager::Initialize()) return false;

    GameInput::Initialize(window);
    GameAudio::Initialize();
    Game_Initialize();

    const GameRecordData& record = GameSave::GetRecordData();
    DisplaySystem::Apply(record.displayMode == 1 ? DisplayMode::Fullscreen : DisplayMode::Windowed, record.resolutionIndex);
    GameTimer::Initialize();
    return true;
}

// the systems in reverse; each of them allows it when it was never started
void FinalizeSystems()
{
    GameAudio::Finalize();
    TextRenderer::Finalize();
    PostFx::Finalize();
    Renderer2D_Finalize();
    DirectXSystem::Finalize();
}

// false when the program is asked to end
bool PumpMessages()
{
    MSG message{};
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
    {
        if (message.message == WM_QUIT) return false;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return true;
}

// one picture: the update steps that are due (60 per second, whatever the frame rate is), then the drawing
void RunFrame()
{
    GameTimer::StatsFrameBegin();
    GameTimer::BeginFrame();
    for (int updates = 0; updates < MAX_UPDATES_PER_FRAME && GameTimer::ShouldUpdate(); ++updates)
    {
        GameInput::Update();
        Game_Update();
        ApplyGameCursor();
        GameTimer::ConsumeUpdate();
    }

    DirectXSystem::BeginFrame(0.02f, 0.03f, 0.08f, 1.0f);
    PostFx::BeginScene(0.02f, 0.03f, 0.08f); // the world goes into the HDR target (when the post effects are on)
    TextRenderer::BeginFrame();
    Game_Draw();
    Renderer2D_Flush(); // polygons that are still queued must be on the screen before the text is drawn over them
    PostFx::EndScene(); // bloom, grade, lens: onto the back buffer (the text is drawn after it and stays sharp)
    TextRenderer::Render();

    GameTimer::StatsBeforePresent();
    DirectXSystem::EndFrame();
    GameTimer::StatsFrameEnd();
    GameTimer::LimitFrameRate(); // the cap of the settings (none by default)
    std::this_thread::yield();
}
}

LRESULT CALLBACK WndProc(HWND windowHandle, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT)
        {
            ApplyGameCursor();

            return TRUE;
        }

        break;

    case WM_ACTIVATE:
        DisplaySystem::OnActivate(LOWORD(wParam) != WA_INACTIVE);
        GameAudio::OnWindowActivate(LOWORD(wParam) != WA_INACTIVE); // the audio stops at once when the window is left
        break;
    case WM_DISPLAYCHANGE:
        DisplaySystem::OnDisplayChange(); // (the screen changed its size or was swapped: the back buffer follows it, the sizes on offer are worked out again)
        break;
    case WM_ERASEBKGND:
        return 1;

    case WM_IME_SETCONTEXT:
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_NOTIFY:
    case WM_IME_REQUEST:
        return 0;

    case WM_SYSCHAR:
        return 0;

    case WM_SYSKEYDOWN:
        if (wParam == VK_RETURN && (lParam & (1 << 29)) != 0)
        {
            return 0;
        }

        break;

    case WM_DESTROY:
        Game_OnExit();
        PostQuitMessage(0);

        return 0;
    }

    return DefWindowProcA(windowHandle, message, wParam, lParam);
}
