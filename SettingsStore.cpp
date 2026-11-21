#include "SettingsStore.h"

#include "raylib.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>

namespace
{
std::string Trim(const std::string& value)
{
    const std::size_t first = value.find_first_not_of(" \t\r");
    if (first == std::string::npos)
    {
        return {};
    }

    const std::size_t last = value.find_last_not_of(" \t\r");
    return value.substr(first, last - first + 1);
}

bool GetSettingsPath(std::filesystem::path& path)
{
    wchar_t* environmentValue = nullptr;
    size_t valueLength = 0;
    if (_wdupenv_s(&environmentValue, &valueLength, L"APPDATA") != 0 ||
        environmentValue == nullptr || valueLength <= 1)
    {
        std::free(environmentValue);
        TraceLog(LOG_WARNING, "Unable to locate the Windows AppData directory");
        return false;
    }

    const std::unique_ptr<wchar_t, decltype(&std::free)> appData(environmentValue, &std::free);
    path = std::filesystem::path(appData.get()) / L"STLViewer" / L"settings.ini";
    return true;
}

bool EnsureSettingsDirectory(const std::filesystem::path& path)
{
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to create the STLViewer settings directory");
        return false;
    }
    return true;
}
}

ViewerSettings SettingsStore::Load() const
{
    ViewerSettings settings;
    std::filesystem::path path;
    if (!GetSettingsPath(path) || !EnsureSettingsDirectory(path))
    {
        return settings;
    }

    std::error_code error;
    const bool fileExists = std::filesystem::exists(path, error);
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to check whether the STLViewer settings file exists");
        return settings;
    }
    if (!fileExists)
    {
        Save(settings);
        return settings;
    }

    std::ifstream file(path);
    if (!file)
    {
        TraceLog(LOG_WARNING, "Unable to read the STLViewer settings file");
        return settings;
    }

    bool invalidShowFloor = false;
    std::string line;
    while (std::getline(file, line))
    {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[')
        {
            continue;
        }

        const std::size_t separator = line.find('=');
        if (separator == std::string::npos || Trim(line.substr(0, separator)) != "showFloor")
        {
            continue;
        }

        const std::string value = Trim(line.substr(separator + 1));
        if (value == "true" || value == "1")
        {
            settings.showFloor = true;
        }
        else if (value == "false" || value == "0")
        {
            settings.showFloor = false;
        }
        else
        {
            invalidShowFloor = true;
        }
    }

    if (file.bad())
    {
        TraceLog(LOG_WARNING, "Error while reading the STLViewer settings file");
        return ViewerSettings{};
    }
    if (invalidShowFloor)
    {
        TraceLog(LOG_WARNING, "Invalid showFloor value; using the default setting");
        return ViewerSettings{};
    }

    return settings;
}

bool SettingsStore::Save(const ViewerSettings& settings) const
{
    std::filesystem::path path;
    if (!GetSettingsPath(path) || !EnsureSettingsDirectory(path))
    {
        return false;
    }

    std::ofstream file(path, std::ios::out | std::ios::trunc);
    if (!file)
    {
        TraceLog(LOG_WARNING, "Unable to write the STLViewer settings file");
        return false;
    }

    file << "[Viewer]\nshowFloor=" << (settings.showFloor ? "true" : "false") << '\n';
    file.close();
    if (!file)
    {
        TraceLog(LOG_WARNING, "Error while writing the STLViewer settings file");
        return false;
    }
    return true;
}
