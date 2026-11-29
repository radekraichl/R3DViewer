#include "ToolbarLayout.h"
#include "ToolbarDrawing.h"

namespace
{
	constexpr float MenuButtonWidth = 32.0f;
}

int ToolbarLayout::GetMinimumWidth()
{
	return static_cast<int>(SideMargin + MenuButtonWidth + GetButtonWidth(OpenButtonLabel) + GetButtonWidth(RecentButtonLabel) +
		GetButtonWidth(PreviousModelButtonLabel) + GetButtonWidth(NextModelButtonLabel) +
		GetButtonWidth(LightingButtonLabel) + GetButtonWidth(ModelColorButtonLabel) +
		GetButtonWidth(FloorColorButtonLabel) + GetButtonWidth(ResetButtonLabel) +
		ButtonGap * 8.0f + SideMargin);
}

Rectangle ToolbarLayout::GetBounds()
{
	return { 0.0f, 0.0f, static_cast<float>(GetScreenWidth()), ToolbarHeight };
}

Rectangle ToolbarLayout::GetPreviousModelButtonBounds()
{
	const Rectangle recentBounds = GetRecentButtonBounds();
	return { recentBounds.x + recentBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(PreviousModelButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetNextModelButtonBounds()
{
	const Rectangle previousBounds = GetPreviousModelButtonBounds();
	return { previousBounds.x + previousBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(NextModelButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetOpenButtonBounds()
{
	const Rectangle menuButton = GetMenuButtonBounds();
	return { menuButton.x + menuButton.width + ButtonGap, ToolbarVerticalMargin,
		GetButtonWidth(OpenButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetMenuButtonBounds()
{
	return { SideMargin, ToolbarVerticalMargin, MenuButtonWidth, TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetModelColorButtonBounds()
{
	const Rectangle floorBounds = GetFloorColorButtonBounds();
	return { floorBounds.x - ButtonGap - GetButtonWidth(ModelColorButtonLabel),
			ToolbarVerticalMargin, GetButtonWidth(ModelColorButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetLightingButtonBounds()
{
	const Rectangle modelBounds = GetModelColorButtonBounds();
	return { modelBounds.x - ButtonGap - GetButtonWidth(LightingButtonLabel), ToolbarVerticalMargin,
		GetButtonWidth(LightingButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetRecentButtonBounds()
{
	const Rectangle openBounds = GetOpenButtonBounds();
	return { openBounds.x + openBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(RecentButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetFloorColorButtonBounds()
{
	const Rectangle resetBounds = GetResetButtonBounds();
	return { resetBounds.x - ButtonGap - GetButtonWidth(FloorColorButtonLabel),
			ToolbarVerticalMargin, GetButtonWidth(FloorColorButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ToolbarLayout::GetResetButtonBounds()
{
	const float buttonX = static_cast<float>(GetScreenWidth()) -
		SideMargin - GetButtonWidth(ResetButtonLabel);
	return { buttonX, ToolbarVerticalMargin, GetButtonWidth(ResetButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Vector2 ToolbarLayout::GetViewportArrowCenter(bool next)
{
	const float inset = SideMargin + VIEWPORT_NAVIGATION_ARROW_RADIUS;
	return { next ? GetScreenWidth() - inset : inset,
		(ToolbarHeight + GetScreenHeight() - FilenameBarHeight) * 0.5f };
}

bool ToolbarLayout::IsViewportArrowHovered(Vector2 mousePosition, bool next)
{
	return CheckCollisionPointCircle(mousePosition, GetViewportArrowCenter(next), VIEWPORT_NAVIGATION_ARROW_RADIUS);
}
