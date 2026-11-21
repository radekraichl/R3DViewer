#include "ViewerWindow.h"

#include "raylib.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#define Rectangle Win32GdiRectangle
#include <windows.h>
#undef CloseWindow
#undef ShowCursor
#undef Rectangle
#undef DrawText

#include <utility>

namespace
{
constexpr wchar_t ResizeHookPropertyName[] = L"STLViewerResizeHook";

LRESULT CALLBACK ResizeWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
}

struct WindowResizeHook
{
    HWND window = nullptr;
    WNDPROC previousWindowProcedure = nullptr;
    ViewerWindow::ResizeRenderCallback renderCallback = nullptr;
    void* context = nullptr;
    bool interactiveResize = false;
    bool rendering = false;
};

namespace
{
LRESULT CALLBACK ResizeWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* hook = static_cast<WindowResizeHook*>(GetPropW(window, ResizeHookPropertyName));
    if (hook == nullptr)
    {
        return DefWindowProcW(window, message, wParam, lParam);
    }

    if (message == WM_ENTERSIZEMOVE)
    {
        hook->interactiveResize = true;
    }

    const LRESULT result = CallWindowProcW(
        hook->previousWindowProcedure, window, message, wParam, lParam);

    if (message == WM_SIZE && hook->interactiveResize && !hook->rendering &&
        hook->renderCallback != nullptr)
    {
        hook->rendering = true;
        hook->renderCallback(hook->context);
        hook->rendering = false;
    }
    else if (message == WM_EXITSIZEMOVE)
    {
        hook->interactiveResize = false;
    }

    return result;
}
}

ViewerWindow::~ViewerWindow()
{
    if (initialized_)
    {
        CloseWindow();
    }
}

ViewerWindow::ViewerWindow() = default;

bool ViewerWindow::Initialize()
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1000, 700, "STL Viewer - 3D Benchy");
    initialized_ = IsWindowReady();
    if (initialized_)
    {
        SetTargetFPS(60);
    }
    return initialized_;
}

bool ViewerWindow::ShouldClose() const
{
    return !initialized_ || WindowShouldClose();
}

void ViewerWindow::SetModelTitle(const std::filesystem::path& modelPath)
{
    if (!initialized_)
    {
        return;
    }

    const std::u8string fileName = modelPath.filename().u8string();
    std::string title = "STL Viewer";
    if (!fileName.empty())
    {
        title += " - ";
        title.append(reinterpret_cast<const char*>(fileName.data()), fileName.size());
    }
    SetWindowTitle(title.c_str());
}

void ViewerWindow::ShowErrorMessage(const std::wstring& message)
{
    if (!initialized_)
    {
        return;
    }
    MessageBoxW(static_cast<HWND>(GetNativeHandle()),
                message.c_str(), L"STL Viewer", MB_OK | MB_ICONERROR);
}

void* ViewerWindow::GetNativeHandle() const
{
    return initialized_ ? GetWindowHandle() : nullptr;
}

void ViewerWindow::SetResizeRenderCallback(ResizeRenderCallback callback, void* context)
{
    if (!initialized_ || callback == nullptr || resizeHook_ != nullptr)
    {
        return;
    }

    auto hook = std::make_unique<WindowResizeHook>();
    hook->window = static_cast<HWND>(GetWindowHandle());
    hook->renderCallback = callback;
    hook->context = context;
    if (!SetPropW(hook->window, ResizeHookPropertyName, hook.get()))
    {
        TraceLog(LOG_WARNING, "Unable to install the resize redraw hook");
        return;
    }

    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previousProcedure = SetWindowLongPtrW(
        hook->window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ResizeWindowProcedure));
    if (previousProcedure == 0 && GetLastError() != ERROR_SUCCESS)
    {
        RemovePropW(hook->window, ResizeHookPropertyName);
        TraceLog(LOG_WARNING, "Unable to install the resize redraw window procedure");
        return;
    }
    hook->previousWindowProcedure = reinterpret_cast<WNDPROC>(previousProcedure);
    resizeHook_ = std::move(hook);
}
