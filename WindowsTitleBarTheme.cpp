#include "WindowsTitleBarTheme.h"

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
#include <dwmapi.h>
#include <winreg.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace
{
constexpr DWORD DarkTitleBarAttribute = 20;
constexpr DWORD LegacyDarkTitleBarAttribute = 19;

bool ReadWindowsDarkTheme(bool& darkTheme)
{
    DWORD appsUseLightTheme = 1;
    DWORD valueSize = sizeof(appsUseLightTheme);
    const LSTATUS status = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &appsUseLightTheme, &valueSize);
    if (status != ERROR_SUCCESS)
    {
        return false;
    }

    darkTheme = appsUseLightTheme == 0;
    return true;
}

bool ApplyWindowsTitleBarTheme(HWND window, bool darkTheme)
{
    const BOOL useDarkMode = darkTheme ? TRUE : FALSE;
    HRESULT result = DwmSetWindowAttribute(
        window, DarkTitleBarAttribute, &useDarkMode, sizeof(useDarkMode));
    if (FAILED(result))
    {
        result = DwmSetWindowAttribute(
            window, LegacyDarkTitleBarAttribute, &useDarkMode, sizeof(useDarkMode));
    }

    return SUCCEEDED(result);
}
}

void WindowsTitleBarTheme::Initialize()
{
    window_ = GetWindowHandle();
    nextThemeCheck_ = 0.0;
    Update();
}

void WindowsTitleBarTheme::Update()
{
    const double currentTime = GetTime();
    if (currentTime < nextThemeCheck_)
    {
        return;
    }
    nextThemeCheck_ = currentTime + 1.0;

    bool darkTheme = false;
    if (!ReadWindowsDarkTheme(darkTheme))
    {
        if (!warningLogged_)
        {
            TraceLog(LOG_WARNING, "Unable to read the Windows app theme from the registry");
            warningLogged_ = true;
        }
        return;
    }

    const HWND window = static_cast<HWND>(window_);
    if (!hasAppliedTheme_ || darkTheme != appliedDarkTheme_)
    {
        if (ApplyWindowsTitleBarTheme(window, darkTheme))
        {
            hasAppliedTheme_ = true;
            appliedDarkTheme_ = darkTheme;
        }
        else if (!warningLogged_)
        {
            TraceLog(LOG_WARNING, "Unable to apply the Windows title bar theme");
            warningLogged_ = true;
        }
    }
}
