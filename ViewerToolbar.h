#pragma once

#include "raylib.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct ToolbarUpdate
{
	bool pointerOverToolbar = false;
	bool floorChanged = false;
	bool resetViewRequested = false;
	bool openModelRequested = false;
	bool cacheMenuOpened = false;
	bool clearCacheRequested = false;
	bool previousModelRequested = false;
	bool nextModelRequested = false;
	int recentFileIndex = -1;
	int removeRecentFileIndex = -1;
	bool modelColorChanged = false;
	bool floorColorChanged = false;
	bool floorOpacityChanged = false;
	bool lightingChanged = false;
};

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
	enum class ActivePopup
	{
		None,
		Cache,
		Lighting,
		Model,
		Floor
	};

	Rectangle GetBounds() const;
	Rectangle GetPreviousModelButtonBounds() const;
	Rectangle GetNextModelButtonBounds() const;
	Rectangle GetOpenButtonBounds() const;
	Rectangle GetMenuButtonBounds() const;
	Rectangle GetCachePopupBounds() const;
	Rectangle GetClearCacheButtonBounds() const;
	Rectangle GetAboutButtonBounds() const;
	Rectangle GetRecentButtonBounds() const;
	Rectangle GetRecentMenuBounds() const;
	Rectangle GetRecentFileBounds(std::size_t index) const;
	Rectangle GetModelColorButtonBounds() const;
	Rectangle GetLightingButtonBounds() const;
	Rectangle GetLightingPopupBounds() const;
	Rectangle GetLightingSliderBounds(int row) const;
	Rectangle GetLightingResetButtonBounds() const;
	Rectangle GetFloorColorButtonBounds() const;
	Rectangle GetFloorControlBounds() const;
	Rectangle GetFloorOpacitySliderBounds() const;
	Rectangle GetFloorSwitchBounds() const;
	Rectangle GetResetButtonBounds() const;
	Rectangle GetPaletteBounds(
		const Rectangle& buttonBounds,
		bool includeFloorControl = false) const;
	Rectangle GetPaletteGridBounds(const Rectangle& paletteBounds) const;

	bool showFloor_ = true;
	bool floorControlEnabled_ = true;
	bool hasPreviousModel_ = false;
	bool hasNextModel_ = false;
	bool recentMenuOpen_ = false;
	int draggedLightingSlider_ = -1;
	bool draggingFloorOpacity_ = false;
	std::string modelTriangleValue_;
	std::string modelVertexValue_;
	std::string cacheSizeLabel_ = "Cache size unavailable";
	bool cacheClearFailed_ = false;
	bool cacheCanClear_ = false;
	bool aboutOpen_ = false;
	std::vector<std::string> recentFilenames_;
	float recentFilenameWidth_ = 0.0f;
	ActivePopup activePopup_ = ActivePopup::None;
};
