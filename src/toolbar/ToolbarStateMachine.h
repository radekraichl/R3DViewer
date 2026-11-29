#pragma once

#include "CachePopup.h"
#include "FloorPopup.h"
#include "LightingPopup.h"
#include "ModelColorPopup.h"
#include "RecentFilesPopup.h"

class ToolbarStateMachine
{
public:
	ToolbarUpdate Update(ToolbarSettings settings);
	void Draw(ToolbarDrawSettings settings) const;
	void DrawFilenameBar(const char* filename) const;
	bool IsAboutOpen() const;
	void UpdateAboutDialog();
	void SetModelNavigationState(bool hasPreviousModel, bool hasNextModel);
	void CloseRecentMenu();
	void SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed);
	void SetRecentFiles(const std::vector<std::filesystem::path>& recentFiles);
	void SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount);
	void SetFloorControlEnabled(bool enabled);
	void SetShowFloor(bool showFloor);
	bool ShouldDrawFloor() const;

private:
	enum class ActivePopup
	{
		None,
		Cache,
		Lighting,
		Model,
		Floor,
		Recent
	};

	const ToolbarPopup* GetActivePopup() const;
	ToolbarPopup* GetActivePopup();
	bool HandleRecentClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update);
	bool HandleToolbarClick(Vector2 mousePosition, bool previousArrowHovered, bool nextArrowHovered,
		ToolbarUpdate& update);
	void TogglePopup(ActivePopup popup);

	ActivePopup activePopup_ = ActivePopup::None;
	bool aboutOpen_ = false;
	bool hasPreviousModel_ = false;
	bool hasNextModel_ = false;
	CachePopup cache_;
	LightingPopup lighting_;
	ModelColorPopup model_;
	FloorPopup floor_;
	RecentFilesPopup recent_;
};
