#include "ToolbarStateMachine.h"
#include "ToolbarDialogs.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	using namespace ToolbarLayout;
	constexpr int FilenameBarPadding = 12;

	void DrawViewportArrow(Vector2 mousePosition, bool next, bool enabled)
	{
		const Vector2 center = GetViewportArrowCenter(next);
		const Color background = !enabled ? Color{ 42, 42, 42, 255 }
			: IsViewportArrowHovered(mousePosition, next) ? Color{ 76, 76, 76, 255 }
		: Color{ 52, 52, 52, 255 };
		const Color foreground = enabled ? Color{ 210, 210, 210, 255 } : Color{ 110, 110, 110, 255 };
		const float direction = (next ? 1.0f : -1.0f) * (VIEWPORT_NAVIGATION_ARROW_RADIUS / 18.0f);
		DrawCircleV(center, VIEWPORT_NAVIGATION_ARROW_RADIUS, background);
		DrawTriangle({ center.x + direction * 7.0f, center.y },
			{ center.x - direction * 5.0f, center.y - direction * 7.0f },
			{ center.x - direction * 5.0f, center.y + direction * 7.0f },
			foreground);
	}
}

const ToolbarPopup* ToolbarStateMachine::GetActivePopup() const
{
	switch (activePopup_)
	{
		case ActivePopup::Cache:
			return &cache_;
		case ActivePopup::Lighting:
			return &lighting_;
		case ActivePopup::Model:
			return &model_;
		case ActivePopup::Floor:
			return &floor_;
		case ActivePopup::Recent:
			return &recent_;
		case ActivePopup::None:
			return nullptr;
	}
	return nullptr;
}

ToolbarPopup* ToolbarStateMachine::GetActivePopup()
{
	return const_cast<ToolbarPopup*>(std::as_const(*this).GetActivePopup());
}

void ToolbarStateMachine::TogglePopup(ActivePopup popup)
{
	activePopup_ = activePopup_ == popup ? ActivePopup::None : popup;
}

bool ToolbarStateMachine::HandleRecentClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update)
{
	if (activePopup_ != ActivePopup::Recent)
	{
		return false;
	}
	if (CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()))
	{
		CloseRecentMenu();
		return true;
	}
	if (CheckCollisionPointRec(mousePosition, recent_.GetBounds()))
	{
		recent_.HandleClick(mousePosition, settings, update);
		return true;
	}
	CloseRecentMenu();
	return false;
}

bool ToolbarStateMachine::HandleToolbarClick(Vector2 mousePosition, bool previousArrowHovered, bool nextArrowHovered,
	ToolbarUpdate& update)
{
	if (hasPreviousModel_ &&
		(previousArrowHovered || CheckCollisionPointRec(mousePosition, GetPreviousModelButtonBounds())))
	{
		update.previousModelRequested = true;
		activePopup_ = ActivePopup::None;
	}
	else if (hasNextModel_ &&
		(nextArrowHovered || CheckCollisionPointRec(mousePosition, GetNextModelButtonBounds())))
	{
		update.nextModelRequested = true;
		activePopup_ = ActivePopup::None;
	}
	else if (CheckCollisionPointRec(mousePosition, GetMenuButtonBounds()))
	{
		update.cacheMenuOpened = activePopup_ != ActivePopup::Cache;
		activePopup_ = update.cacheMenuOpened ? ActivePopup::Cache : ActivePopup::None;
	}
	else if (CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()))
	{
		update.openModelRequested = true;
		activePopup_ = ActivePopup::None;
	}
	else if (CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()))
	{
		activePopup_ = recent_.Empty() ? ActivePopup::None : ActivePopup::Recent;
	}
	else if (CheckCollisionPointRec(mousePosition, GetLightingButtonBounds()))
	{
		TogglePopup(ActivePopup::Lighting);
	}
	else if (CheckCollisionPointRec(mousePosition, GetModelColorButtonBounds()))
	{
		TogglePopup(ActivePopup::Model);
	}
	else if (CheckCollisionPointRec(mousePosition, GetFloorColorButtonBounds()))
	{
		TogglePopup(ActivePopup::Floor);
	}
	else
	{
		return false;
	}
	return true;
}

ToolbarUpdate ToolbarStateMachine::Update(ToolbarSettings settings)
{
	ToolbarUpdate update;
	const Vector2 mousePosition = GetMousePosition();
	const bool viewportNavigationActive = activePopup_ == ActivePopup::None;
	const bool previousArrowHovered = viewportNavigationActive && hasPreviousModel_ &&
		IsViewportArrowHovered(mousePosition, false);
	const bool nextArrowHovered = viewportNavigationActive && hasNextModel_ &&
		IsViewportArrowHovered(mousePosition, true);
	update.pointerOverToolbar = previousArrowHovered || nextArrowHovered;

	if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
	{
		if (!HandleRecentClick(mousePosition, settings, update) &&
			!HandleToolbarClick(mousePosition, previousArrowHovered, nextArrowHovered, update))
		{
			if (ToolbarPopup* popup = GetActivePopup())
			{
				switch (popup->HandleClick(mousePosition, settings, update))
				{
					case PopupClick::KeepOpen:
						break;
					case PopupClick::OpenAbout:
						aboutOpen_ = true;
						[[fallthrough]];
					case PopupClick::Close:
						activePopup_ = ActivePopup::None;
						break;
				}
			}
		}
		if (activePopup_ == ActivePopup::Floor && floor_.ToggleVisibilityAt(mousePosition))
		{
			update.floorChanged = true;
		}
		else if (CheckCollisionPointRec(mousePosition, GetResetButtonBounds()))
		{
			update.resetViewRequested = true;
		}
	}

	floor_.UpdateOpacity(mousePosition, settings.floorOpacity, update);
	update.pointerOverToolbar = update.pointerOverToolbar ||
		CheckCollisionPointRec(mousePosition, ToolbarLayout::GetBounds());
	if (ToolbarPopup* popup = GetActivePopup())
	{
		popup->UpdateActive(mousePosition, settings, update);
		update.pointerOverToolbar = update.pointerOverToolbar ||
			CheckCollisionPointRec(mousePosition, popup->GetBounds());
	}
	return update;
}

void ToolbarStateMachine::Draw(ToolbarDrawSettings settings) const
{
	const Vector2 mousePosition = GetMousePosition();
	DrawViewportArrow(mousePosition, false, hasPreviousModel_);
	DrawViewportArrow(mousePosition, true, hasNextModel_);

	DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
		{ 34, 37, 44, 255 });
	DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
		static_cast<int>(ToolbarHeight) - 1, { 65, 69, 76, 255 });

	const Rectangle menuButton = GetMenuButtonBounds();
	DrawButton(menuButton, "", CheckCollisionPointRec(mousePosition, menuButton),
		true, activePopup_ == ActivePopup::Cache);
	const float iconX = menuButton.x + (menuButton.width - 12.0f) * 0.5f;
	const float iconY = menuButton.y + (menuButton.height - 10.0f) * 0.5f;
	for (int row = 0; row < 3; ++row)
	{
		DrawRectangleRec({ iconX, iconY + row * 4.0f, 12.0f, 2.0f }, { 170, 170, 170, 255 });
	}

	DrawButton(GetOpenButtonBounds(), OpenButtonLabel,
		CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()), true);
	DrawButton(GetRecentButtonBounds(), RecentButtonLabel,
		CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()),
		!recent_.Empty() || activePopup_ == ActivePopup::Recent, activePopup_ == ActivePopup::Recent);
	DrawButton(GetPreviousModelButtonBounds(), PreviousModelButtonLabel,
		CheckCollisionPointRec(mousePosition, GetPreviousModelButtonBounds()),
		hasPreviousModel_);
	DrawButton(GetNextModelButtonBounds(), NextModelButtonLabel,
		CheckCollisionPointRec(mousePosition, GetNextModelButtonBounds()),
		hasNextModel_);
	DrawButton(GetLightingButtonBounds(), LightingButtonLabel,
		CheckCollisionPointRec(mousePosition, GetLightingButtonBounds()), true,
		activePopup_ == ActivePopup::Lighting);
	DrawButton(GetModelColorButtonBounds(), ModelColorButtonLabel,
		CheckCollisionPointRec(mousePosition, GetModelColorButtonBounds()), true,
		activePopup_ == ActivePopup::Model);
	DrawButton(GetFloorColorButtonBounds(), FloorColorButtonLabel,
		CheckCollisionPointRec(mousePosition, GetFloorColorButtonBounds()), true,
		activePopup_ == ActivePopup::Floor);

	const Rectangle resetButtonBounds = GetResetButtonBounds();
	const bool resetHovered = CheckCollisionPointRec(mousePosition, resetButtonBounds);
	DrawButton(resetButtonBounds, ResetButtonLabel, resetHovered, true,
		resetHovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT));

	if (const ToolbarPopup* popup = GetActivePopup())
	{
		popup->Draw(mousePosition, settings);
	}
}

void ToolbarStateMachine::DrawFilenameBar(const char* filename) const
{
	const int width = GetScreenWidth();
	const int top = std::max(0, GetScreenHeight() - FilenameBarHeight);
	DrawRectangle(0, top, width, FilenameBarHeight, { 34, 37, 44, 255 });
	DrawLine(0, top, width, top, { 65, 69, 76, 255 });

	if (filename[0] == '\0' || width <= 2 * FilenameBarPadding)
	{
		return;
	}

	const float textX = std::max(static_cast<float>(FilenameBarPadding), (width - MeasureGuiText(filename)) * 0.5f);
	const float textY = top + (FilenameBarHeight - GUI_FONT_SIZE) * 0.5f;
	BeginScissorMode(FilenameBarPadding, top, width - 2 * FilenameBarPadding, FilenameBarHeight);
	DrawGuiText(filename, { textX, textY }, RAYWHITE);
	EndScissorMode();
}

bool ToolbarStateMachine::IsAboutOpen() const
{
	return aboutOpen_;
}

void ToolbarStateMachine::UpdateAboutDialog()
{
	aboutOpen_ = !ToolbarDialogs::IsAboutDialogDismissed();
}

void ToolbarStateMachine::SetModelNavigationState(
	bool hasPreviousModel,
	bool hasNextModel)
{
	hasPreviousModel_ = hasPreviousModel;
	hasNextModel_ = hasNextModel;
}

void ToolbarStateMachine::CloseRecentMenu()
{
	if (activePopup_ == ActivePopup::Recent)
	{
		activePopup_ = ActivePopup::None;
	}
}

void ToolbarStateMachine::SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed)
{
	cache_.SetCacheInfo(bytes, clearFailed);
}

void ToolbarStateMachine::SetRecentFiles(
	const std::vector<std::filesystem::path>& recentFiles)
{
	recent_.SetRecentFiles(recentFiles);
}

void ToolbarStateMachine::SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount)
{
	model_.SetModelMeshCounts(triangleCount, vertexCount);
}

void ToolbarStateMachine::SetFloorControlEnabled(bool enabled)
{
	floor_.SetFloorControlEnabled(enabled);
}

void ToolbarStateMachine::SetShowFloor(bool showFloor)
{
	floor_.SetShowFloor(showFloor);
}

bool ToolbarStateMachine::ShouldDrawFloor() const
{
	return floor_.ShouldDrawFloor();
}
