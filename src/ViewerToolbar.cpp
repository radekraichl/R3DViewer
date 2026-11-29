#include "ViewerToolbar.h"
#include "ToolbarLayout.h"
#include "ToolbarDialogs.h"

int ViewerToolbar::GetMinimumWidth()
{
	return ToolbarLayout::GetMinimumWidth();
}

bool ViewerToolbar::IsErrorDialogDismissed()
{
	return ToolbarDialogs::IsErrorDialogDismissed();
}

void ViewerToolbar::DrawErrorDialog(const char* message)
{
	ToolbarDialogs::DrawErrorDialog(message);
}

void ViewerToolbar::DrawAboutDialog() const
{
	ToolbarDialogs::DrawAboutDialog();
}

ToolbarUpdate ViewerToolbar::Update(Color& modelColor, Color& floorColor, float& floorOpacity,
	float& lightingBrightness, float& lightingAmbient, float& lightingAngleOffset, float& lightingElevationOffset)
{
	return state_.Update({ modelColor, floorColor, floorOpacity, lightingBrightness, lightingAmbient, lightingAngleOffset,
		lightingElevationOffset });
}

void ViewerToolbar::Draw(const Color& modelColor, const Color& floorColor, float floorOpacity,
	float lightingBrightness, float lightingAmbient, float lightingAngleOffset, float lightingElevationOffset) const
{
	state_.Draw({ modelColor, floorColor, floorOpacity, lightingBrightness, lightingAmbient, lightingAngleOffset,
		lightingElevationOffset });
}

bool ViewerToolbar::IsAboutOpen() const
{
	return state_.IsAboutOpen();
}

void ViewerToolbar::UpdateAboutDialog()
{
	state_.UpdateAboutDialog();
}

void ViewerToolbar::CloseRecentMenu()
{
	state_.CloseRecentMenu();
}

void ViewerToolbar::SetModelNavigationState(
	bool hasPreviousModel,
	bool hasNextModel)
{
	state_.SetModelNavigationState(hasPreviousModel, hasNextModel);
}

void ViewerToolbar::DrawFilenameBar(const char* filename) const
{
	state_.DrawFilenameBar(filename);
}

void ViewerToolbar::SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed)
{
	state_.SetCacheInfo(bytes, clearFailed);
}

void ViewerToolbar::SetRecentFiles(
	const std::vector<std::filesystem::path>& recentFiles)
{
	state_.SetRecentFiles(recentFiles);
}

void ViewerToolbar::SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount)
{
	state_.SetModelMeshCounts(triangleCount, vertexCount);
}

void ViewerToolbar::SetFloorControlEnabled(bool enabled)
{
	state_.SetFloorControlEnabled(enabled);
}

void ViewerToolbar::SetShowFloor(bool showFloor)
{
	state_.SetShowFloor(showFloor);
}

bool ViewerToolbar::ShouldDrawFloor() const
{
	return state_.ShouldDrawFloor();
}
