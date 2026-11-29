#include "Toolbar.h"
#include "ToolbarLayout.h"
#include "ToolbarDialogs.h"

int Toolbar::GetMinimumWidth()
{
	return ToolbarLayout::GetMinimumWidth();
}

bool Toolbar::IsErrorDialogDismissed()
{
	return ToolbarDialogs::IsErrorDialogDismissed();
}

void Toolbar::DrawErrorDialog(const char* message)
{
	ToolbarDialogs::DrawErrorDialog(message);
}

void Toolbar::DrawAboutDialog() const
{
	ToolbarDialogs::DrawAboutDialog();
}

ToolbarUpdate Toolbar::Update(Color& modelColor, Color& floorColor, float& floorOpacity,
	float& lightingBrightness, float& lightingAmbient, float& lightingAngleOffset, float& lightingElevationOffset)
{
	return state_.Update({ modelColor, floorColor, floorOpacity, lightingBrightness, lightingAmbient, lightingAngleOffset,
		lightingElevationOffset });
}

void Toolbar::Draw(const Color& modelColor, const Color& floorColor, float floorOpacity,
	float lightingBrightness, float lightingAmbient, float lightingAngleOffset, float lightingElevationOffset) const
{
	state_.Draw({ modelColor, floorColor, floorOpacity, lightingBrightness, lightingAmbient, lightingAngleOffset,
		lightingElevationOffset });
}

bool Toolbar::IsAboutOpen() const
{
	return state_.IsAboutOpen();
}

void Toolbar::UpdateAboutDialog()
{
	state_.UpdateAboutDialog();
}

void Toolbar::CloseRecentMenu()
{
	state_.CloseRecentMenu();
}

void Toolbar::SetModelNavigationState(
	bool hasPreviousModel,
	bool hasNextModel)
{
	state_.SetModelNavigationState(hasPreviousModel, hasNextModel);
}

void Toolbar::DrawFilenameBar(const char* filename) const
{
	state_.DrawFilenameBar(filename);
}

void Toolbar::SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed)
{
	state_.SetCacheInfo(bytes, clearFailed);
}

void Toolbar::SetRecentFiles(
	const std::vector<std::filesystem::path>& recentFiles)
{
	state_.SetRecentFiles(recentFiles);
}

void Toolbar::SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount)
{
	state_.SetModelMeshCounts(triangleCount, vertexCount);
}

void Toolbar::SetFloorControlEnabled(bool enabled)
{
	state_.SetFloorControlEnabled(enabled);
}

void Toolbar::SetShowFloor(bool showFloor)
{
	state_.SetShowFloor(showFloor);
}

bool Toolbar::ShouldDrawFloor() const
{
	return state_.ShouldDrawFloor();
}
