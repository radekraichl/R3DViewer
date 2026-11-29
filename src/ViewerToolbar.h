#pragma once

#include "ToolbarStateMachine.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

class ViewerToolbar
{
public:
	static int GetMinimumWidth();
	static bool IsErrorDialogDismissed();
	static void DrawErrorDialog(const char* message);
	bool IsAboutOpen() const;
	void UpdateAboutDialog();
	void DrawAboutDialog() const;
	ToolbarUpdate Update(Color& modelColor, Color& floorColor, float& floorOpacity,
		float& lightingBrightness, float& lightingAmbient, float& lightingAngleOffset, float& lightingElevationOffset);
	void SetShowFloor(bool showFloor);
	void SetFloorControlEnabled(bool enabled);
	void SetModelNavigationState(bool hasPreviousModel, bool hasNextModel);
	void SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount);
	void SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed);
	void SetRecentFiles(const std::vector<std::filesystem::path>& recentFiles);
	void CloseRecentMenu();
	void Draw(const Color& modelColor, const Color& floorColor, float floorOpacity,
		float lightingBrightness, float lightingAmbient, float lightingAngleOffset, float lightingElevationOffset) const;
	void DrawFilenameBar(const char* filename) const;
	bool ShouldDrawFloor() const;

private:
	ToolbarStateMachine state_;
};
