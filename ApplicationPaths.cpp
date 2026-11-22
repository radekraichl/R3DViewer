#include "ApplicationPaths.h"

#include <cstdlib>
#include <memory>

namespace
{
bool GetAppDataDirectory(std::filesystem::path& directory)
{
    wchar_t* environmentValue = nullptr;
    size_t valueLength = 0;
    if (_wdupenv_s(&environmentValue, &valueLength, L"APPDATA") != 0 ||
        environmentValue == nullptr || valueLength <= 1)
    {
        std::free(environmentValue);
        return false;
    }

    const std::unique_ptr<wchar_t, decltype(&std::free)> appData(
        environmentValue, &std::free);
    directory = appData.get();
    return true;
}
}

bool ApplicationPaths::GetSettingsDirectory(
    std::filesystem::path& directory)
{
    std::filesystem::path appData;
    if (!GetAppDataDirectory(appData))
    {
        return false;
    }

    directory = appData / L"R3DViewer";
    return true;
}

bool ApplicationPaths::GetLegacySettingsFilePath(
    std::filesystem::path& path)
{
    std::filesystem::path appData;
    if (!GetAppDataDirectory(appData))
    {
        return false;
    }

    path = appData / L"STLViewer" / L"settings.ini";
    return true;
}
