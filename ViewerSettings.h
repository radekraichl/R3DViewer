#pragma once

#include "ViewerConfig.h"

#include "raylib.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct ViewerSettings
{
	int windowWidth = DEFAULT_WINDOW_WIDTH;
	int windowHeight = DEFAULT_WINDOW_HEIGHT;
	std::optional<int> windowX;
	std::optional<int> windowY;
	bool showFloor = true;
	Color modelColor = { 220, 220, 220, 255 };
	Color floorColor = { 48, 52, 60, 255 };
	float lightingBrightness = DEFAULT_LIGHTING_BRIGHTNESS;
	float lightingAmbient = DEFAULT_LIGHTING_AMBIENT;
	std::string lastModelPath;
	std::size_t recentFilesCount = DEFAULT_RECENT_FILES_COUNT;
	std::vector<std::string> recentModelPaths;
};
