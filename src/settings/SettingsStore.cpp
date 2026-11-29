#include "SettingsStore.h"

#include "../app/ApplicationPaths.h"
#include "raylib.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <fstream>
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

	bool ParseColor(const std::string& value, Color& color)
	{
		unsigned int red = 0;
		unsigned int green = 0;
		unsigned int blue = 0;
		unsigned int alpha = 0;
		if (sscanf_s(value.c_str(), "%u,%u,%u,%u",
			&red, &green, &blue, &alpha) != 4 ||
			red > 255 || green > 255 || blue > 255 || alpha > 255)
		{
			return false;
		}

		color = {
			static_cast<unsigned char>(red),
			static_cast<unsigned char>(green),
			static_cast<unsigned char>(blue),
			static_cast<unsigned char>(alpha) };
		return true;
	}

	bool GetSettingsPath(std::filesystem::path& path)
	{
		std::filesystem::path directory;
		if (!ApplicationPaths::GetSettingsDirectory(directory))
		{
			TraceLog(LOG_WARNING, "Unable to locate the Windows AppData directory");
			return false;
		}

		path = directory / L"settings.ini";
		return true;
	}

	float ParseFloatInRange(const std::string& value, float minimum, float maximum, float fallback)
	{
		float level = 0.0f;
		const char* const end = value.data() + value.size();
		const auto [parsedEnd, error] = std::from_chars(value.data(), end, level);
		if (error == std::errc{} && parsedEnd == end && level >= minimum && level <= maximum)
		{
			return level;
		}
		return fallback;
	}

	std::optional<int> ParseInteger(const std::string& value)
	{
		int number = 0;
		const char* const end = value.data() + value.size();
		const auto [parsedEnd, error] = std::from_chars(value.data(), end, number);
		if (error == std::errc{} && parsedEnd == end)
		{
			return number;
		}
		return std::nullopt;
	}

	int ParseWindowDimension(const std::string& value, int fallback)
	{
		const int dimension = ParseInteger(value).value_or(fallback);
		return dimension > 0 ? dimension : fallback;
	}

	bool EnsureSettingsDirectory(const std::filesystem::path& path)
	{
		std::error_code error;
		std::filesystem::create_directories(path.parent_path(), error);
		if (error)
		{
			TraceLog(LOG_WARNING, "Unable to create the R3DViewer settings directory");
			return false;
		}
		return true;
	}
}

Settings SettingsStore::Load() const
{
	Settings settings;
	std::filesystem::path path;
	if (!GetSettingsPath(path) || !EnsureSettingsDirectory(path))
	{
		return settings;
	}

	std::error_code error;
	bool fileExists = std::filesystem::exists(path, error);
	if (error)
	{
		TraceLog(LOG_WARNING, "Unable to check whether the R3DViewer settings file exists");
		return settings;
	}
	if (!fileExists)
	{
		std::filesystem::path legacyPath;
		if (ApplicationPaths::GetLegacySettingsFilePath(legacyPath))
		{
			const bool legacyFileExists =
				std::filesystem::exists(legacyPath, error);
			if (error)
			{
				TraceLog(LOG_WARNING, "Unable to check for legacy viewer settings");
				return settings;
			}
			if (legacyFileExists)
			{
				std::filesystem::copy_file(
					legacyPath, path,
					std::filesystem::copy_options::none, error);
				if (error)
				{
					TraceLog(LOG_WARNING, "Unable to migrate legacy viewer settings");
					path = legacyPath;
					fileExists = true;
				}
				else
				{
					TraceLog(LOG_INFO, "Migrated viewer settings to R3DViewer");
					fileExists = true;
				}
			}
		}
		if (!fileExists)
		{
			Save(settings);
			return settings;
		}
	}

	std::ifstream file(path);
	if (!file)
	{
		TraceLog(LOG_WARNING, "Unable to read the R3DViewer settings file");
		return settings;
	}

	bool invalidShowFloor = false;
	bool invalidModelColor = false;
	bool invalidFloorColor = false;
	bool invalidRecentFilesCount = false;
	std::string line;
	while (std::getline(file, line))
	{
		line = Trim(line);
		if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[')
		{
			continue;
		}

		const std::size_t separator = line.find('=');
		if (separator == std::string::npos)
		{
			continue;
		}

		const std::string key = Trim(line.substr(0, separator));
		const std::string value = Trim(line.substr(separator + 1));
		if (key == "windowWidth")
		{
			settings.windowWidth = ParseWindowDimension(value, DEFAULT_WINDOW_WIDTH);
		}
		else if (key == "windowHeight")
		{
			settings.windowHeight = ParseWindowDimension(value, DEFAULT_WINDOW_HEIGHT);
		}
		else if (key == "windowX")
		{
			settings.windowX = ParseInteger(value);
		}
		else if (key == "windowY")
		{
			settings.windowY = ParseInteger(value);
		}
		else if (key == "showFloor")
		{
			if (value == "true" || value == "1")
				settings.showFloor = true;
			else if (value == "false" || value == "0")
				settings.showFloor = false;
			else
				invalidShowFloor = true;
		}
		else if (key == "modelColor")
		{
			invalidModelColor = !ParseColor(value, settings.modelColor);
		}
		else if (key == "floorColor")
		{
			invalidFloorColor = !ParseColor(value, settings.floorColor);
		}
		else if (key == "floorOpacity")
		{
			settings.floorOpacity = ParseFloatInRange(value, 0.0f, 1.0f, DEFAULT_FLOOR_OPACITY);
		}
		else if (key == "lightingBrightness")
		{
			settings.lightingBrightness = ParseFloatInRange(value,
				MIN_LIGHTING_BRIGHTNESS, MAX_LIGHTING_BRIGHTNESS, DEFAULT_LIGHTING_BRIGHTNESS);
		}
		else if (key == "lightingAmbient")
		{
			settings.lightingAmbient = ParseFloatInRange(value,
				MIN_LIGHTING_AMBIENT, MAX_LIGHTING_AMBIENT, DEFAULT_LIGHTING_AMBIENT);
		}
		else if (key == "lightingAngleOffset")
		{
			settings.lightingAngleOffset = ParseFloatInRange(value,
				MIN_LIGHTING_ANGLE_OFFSET, MAX_LIGHTING_ANGLE_OFFSET, DEFAULT_LIGHTING_ANGLE_OFFSET);
		}
		else if (key == "lightingElevationOffset")
		{
			settings.lightingElevationOffset = ParseFloatInRange(value,
				MIN_LIGHTING_ELEVATION_OFFSET, MAX_LIGHTING_ELEVATION_OFFSET, DEFAULT_LIGHTING_ELEVATION_OFFSET);
		}
		else if (key == "lastModelPath")
		{
			settings.lastModelPath = value;
		}
		else if (key == "recentFilesCount")
		{
			std::size_t count = 0;
			const char* const begin = value.data();
			const char* const end = begin + value.size();
			const auto [parsedEnd, errorCode] =
				std::from_chars(begin, end, count);
			if (errorCode != std::errc{} || parsedEnd != end ||
				count > MAX_RECENT_FILES_COUNT)
			{
				invalidRecentFilesCount = true;
			}
			else
			{
				settings.recentFilesCount = count;
			}
		}
		else if (key == "recentModelPath")
		{
			settings.recentModelPaths.push_back(value);
		}
	}

	if (file.bad())
	{
		TraceLog(LOG_WARNING, "Error while reading the R3DViewer settings file");
		return Settings{};
	}
	if (invalidShowFloor || invalidModelColor || invalidFloorColor ||
		invalidRecentFilesCount)
	{
		TraceLog(LOG_WARNING, "Invalid viewer setting; using default settings");
		return Settings{};
	}

	if (settings.recentModelPaths.size() > settings.recentFilesCount)
	{
		settings.recentModelPaths.resize(settings.recentFilesCount);
	}

	// Preserve the effective opacity of settings that store alpha in the floor color.
	settings.floorOpacity *= settings.floorColor.a / 255.0f;
	settings.floorColor.a = 255;

	return settings;
}

bool SettingsStore::Save(const Settings& settings) const
{
	std::filesystem::path path;
	if (!GetSettingsPath(path) || !EnsureSettingsDirectory(path))
	{
		return false;
	}

	std::ofstream file(path, std::ios::out | std::ios::trunc);
	if (!file)
	{
		TraceLog(LOG_WARNING, "Unable to write the R3DViewer settings file");
		return false;
	}

	file << "[Viewer]\nwindowWidth=" << settings.windowWidth
		<< "\nwindowHeight=" << settings.windowHeight << '\n';
	if (settings.windowX && settings.windowY)
	{
		file << "windowX=" << *settings.windowX << "\nwindowY=" << *settings.windowY << '\n';
	}
	file << "showFloor=" << (settings.showFloor ? "true" : "false")
		<< "\nmodelColor=" << static_cast<unsigned int>(settings.modelColor.r)
		<< ',' << static_cast<unsigned int>(settings.modelColor.g)
		<< ',' << static_cast<unsigned int>(settings.modelColor.b)
		<< ',' << static_cast<unsigned int>(settings.modelColor.a)
		<< "\nfloorColor=" << static_cast<unsigned int>(settings.floorColor.r)
		<< ',' << static_cast<unsigned int>(settings.floorColor.g)
		<< ',' << static_cast<unsigned int>(settings.floorColor.b)
		<< ',' << static_cast<unsigned int>(settings.floorColor.a)
		<< "\nfloorOpacity=" << settings.floorOpacity
		<< "\nlightingBrightness=" << settings.lightingBrightness
		<< "\nlightingAmbient=" << settings.lightingAmbient
		<< "\nlightingAngleOffset=" << settings.lightingAngleOffset
		<< "\nlightingElevationOffset=" << settings.lightingElevationOffset
		<< "\nlastModelPath=" << settings.lastModelPath
		<< "\nrecentFilesCount=" << settings.recentFilesCount << '\n';
	const std::size_t recentCount = std::min(
		settings.recentModelPaths.size(), settings.recentFilesCount);
	for (std::size_t index = 0; index < recentCount; ++index)
	{
		file << "recentModelPath=" << settings.recentModelPaths[index] << '\n';
	}
	file.close();
	if (!file)
	{
		TraceLog(LOG_WARNING, "Error while writing the R3DViewer settings file");
		return false;
	}
	return true;
}
