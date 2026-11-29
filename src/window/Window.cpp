#include "Window.h"

#include "Resource.h"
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

#include <limits>
#include <utility>

namespace
{
	constexpr wchar_t ResizeHookPropertyName[] = L"R3DViewerResizeHook";

	LRESULT CALLBACK ResizeWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
}

struct WindowResizeHook
{
	HWND window = nullptr;
	WNDPROC previousWindowProcedure = nullptr;
	Window::ResizeRenderCallback renderCallback = nullptr;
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

Window::~Window()
{
	if (initialized_)
	{
		CloseWindow();
	}
}

Window::Window() = default;

bool Window::Initialize(int width, int height, std::optional<int> x, std::optional<int> y)
{
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
	InitWindow(width, height, "R3DViewer");
	initialized_ = IsWindowReady();
	if (initialized_)
	{
		const auto icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
			MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
			GetSystemMetrics(SM_CYSMICON), LR_SHARED));
		if (icon != nullptr)
		{
			SendMessageW(static_cast<HWND>(GetWindowHandle()), WM_SETICON, ICON_SMALL,
				reinterpret_cast<LPARAM>(icon));
		}
		if (x && y && *x <= std::numeric_limits<LONG>::max() - width &&
			*y <= std::numeric_limits<LONG>::max() - height)
		{
			const RECT bounds = { *x, *y, *x + width, *y + height };
			if (MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL) != nullptr)
			{
				SetWindowPosition(*x, *y);
			}
		}
		ClearWindowState(FLAG_WINDOW_HIDDEN);
		SetExitKey(KEY_NULL);
		SetTargetFPS(60);
	}
	return initialized_;
}

bool Window::ShouldClose() const
{
	return !initialized_ || WindowShouldClose();
}

void* Window::GetNativeHandle() const
{
	return initialized_ ? GetWindowHandle() : nullptr;
}

void Window::SetResizeRenderCallback(ResizeRenderCallback callback, void* context)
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
