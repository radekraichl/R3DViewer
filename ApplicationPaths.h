#pragma once

#include <filesystem>

namespace ApplicationPaths
{
	bool GetSettingsDirectory(std::filesystem::path& directory);
	bool GetLegacySettingsFilePath(std::filesystem::path& path);
}
