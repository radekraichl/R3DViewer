#pragma once

#include "../app/Config.h"

#include "raylib.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct Settings
{
	int windowWidth = DEFAULT_WINDOW_WIDTH;
	int windowHeight = DEFAULT_WINDOW_HEIGHT;
	std::optional<int> windowX;
	std::optional<int> windowY;
	bool showFloor = true;
	Color modelColor = { 220, 220, 220, 255 };
	Color floorColor = { 220, 220, 220, 255 };
	float floorOpacity = DEFAULT_FLOOR_OPACITY;
	float lightingBrightness = DEFAULT_LIGHTING_BRIGHTNESS;
	float lightingAmbient = DEFAULT_LIGHTING_AMBIENT;
	float lightingAngleOffset = DEFAULT_LIGHTING_ANGLE_OFFSET;
	float lightingElevationOffset = DEFAULT_LIGHTING_ELEVATION_OFFSET;
	std::string lastModelPath;
	std::size_t recentFilesCount = DEFAULT_RECENT_FILES_COUNT;
	std::vector<std::string> recentModelPaths;
};
