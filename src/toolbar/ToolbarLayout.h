#pragma once

#include "../app/Config.h"
#include "raylib.h"

namespace ToolbarLayout
{
	inline constexpr float SideMargin = 8.0f;
	inline constexpr float ToolbarVerticalMargin = 8.0f;
	inline constexpr float ToolbarHeight = TOOLBAR_BUTTON_HEIGHT + ToolbarVerticalMargin * 2.0f;
	inline constexpr float ButtonGap = 6.0f;
	inline constexpr int FilenameBarHeight = GUI_FONT_SIZE + 8;
	inline constexpr char OpenButtonLabel[] = "Open";
	inline constexpr char RecentButtonLabel[] = "Recent";
	inline constexpr char PreviousModelButtonLabel[] = "Prev";
	inline constexpr char NextModelButtonLabel[] = "Next";
	inline constexpr char LightingButtonLabel[] = "Lighting";
	inline constexpr char ModelColorButtonLabel[] = "Model";
	inline constexpr char FloorColorButtonLabel[] = "Floor";
	inline constexpr char ResetButtonLabel[] = "Reset view";
	int GetMinimumWidth();
	Rectangle GetBounds();
	Rectangle GetPreviousModelButtonBounds();
	Rectangle GetNextModelButtonBounds();
	Rectangle GetOpenButtonBounds();
	Rectangle GetMenuButtonBounds();
	Rectangle GetModelColorButtonBounds();
	Rectangle GetLightingButtonBounds();
	Rectangle GetRecentButtonBounds();
	Rectangle GetFloorColorButtonBounds();
	Rectangle GetResetButtonBounds();
	Vector2 GetViewportArrowCenter(bool next);
	bool IsViewportArrowHovered(Vector2 mousePosition, bool next);
}
