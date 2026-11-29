#include "FloorPopup.h"
#include "ToolbarPalette.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>

namespace
{
	constexpr float FloorPaletteHeight = 246.0f;
	constexpr float FloorControlHeight = 24.0f;
	constexpr float FloorSwitchWidth = 32.0f;
	constexpr float FloorSwitchHeight = 16.0f;
	constexpr float FloorControlGap = 8.0f;
}

Rectangle FloorPopup::GetBounds() const
{
	return ToolbarPalette::GetBounds(ToolbarLayout::GetFloorColorButtonBounds(),
		FloorPaletteHeight);
}

PopupClick FloorPopup::HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update)
{
	const Rectangle paletteBounds = GetBounds();
	const Rectangle gridBounds = ToolbarPalette::GetGridBounds(paletteBounds);
	if (CheckCollisionPointRec(mousePosition, gridBounds))
	{
		update.floorColorChanged = ToolbarPalette::SelectColor(mousePosition, gridBounds, settings.floorColor);
		return PopupClick::KeepOpen;
	}
	if (CheckCollisionPointRec(mousePosition, GetFloorOpacitySliderBounds()))
	{
		draggingFloorOpacity_ = true;
		return PopupClick::KeepOpen;
	}
	return CheckCollisionPointRec(mousePosition, paletteBounds) ? PopupClick::KeepOpen : PopupClick::Close;
}

void FloorPopup::Draw(Vector2, ToolbarDrawSettings settings) const
{
	ToolbarPalette::Draw(GetBounds(), settings.floorColor);
	const Rectangle slider = GetFloorOpacitySliderBounds();
	const float labelY = slider.y - 22.0f;
	DrawGuiText("Opacity", { slider.x, labelY }, RAYWHITE);
	const float centerY = slider.y + slider.height * 0.5f;
	DrawRectangleRec({ slider.x, centerY - 2.0f, slider.width, 4.0f }, { 90, 90, 90, 255 });
	DrawCircleV({ slider.x + slider.width * settings.floorOpacity, centerY }, 7.0f, RAYWHITE);

	const Rectangle floorControlBounds = GetFloorControlBounds();
	DrawGuiText("Show floor",
		{ floorControlBounds.x, floorControlBounds.y + (floorControlBounds.height - GUI_FONT_SIZE) * 0.5f },
		RAYWHITE);
	const Rectangle floorSwitchBounds = GetFloorSwitchBounds();
	DrawRectangleRounded(floorSwitchBounds, 1.0f, 8,
		floorControlEnabled_
		? (showFloor_ ? Color{ 105, 105, 105, 255 }
			: Color{ 65, 65, 65, 255 })
		: Color{ 55, 55, 55, 255 });
	const float knobCenterX = showFloor_
		? floorSwitchBounds.x + floorSwitchBounds.width -
		floorSwitchBounds.height * 0.5f
		: floorSwitchBounds.x + floorSwitchBounds.height * 0.5f;
	DrawCircleV(
		{ knobCenterX, floorSwitchBounds.y + floorSwitchBounds.height * 0.5f },
		floorSwitchBounds.height * 0.42f,
		floorControlEnabled_ ? RAYWHITE : Color{ 190, 192, 196, 255 });
}

void FloorPopup::SetShowFloor(bool showFloor)
{
	showFloor_ = showFloor;
}

void FloorPopup::SetFloorControlEnabled(bool enabled)
{
	floorControlEnabled_ = enabled;
}

bool FloorPopup::ShouldDrawFloor() const
{
	return showFloor_;
}

Rectangle FloorPopup::GetFloorControlBounds() const
{
	const Rectangle slider = GetFloorOpacitySliderBounds();
	return { slider.x, slider.y + slider.height + FloorControlGap,
			slider.width, FloorControlHeight };
}

Rectangle FloorPopup::GetFloorSwitchBounds() const
{
	const Rectangle floorControlBounds = GetFloorControlBounds();
	return { floorControlBounds.x + floorControlBounds.width - FloorSwitchWidth,
			floorControlBounds.y + (floorControlBounds.height - FloorSwitchHeight) * 0.5f,
			FloorSwitchWidth, FloorSwitchHeight };
}

bool FloorPopup::ToggleVisibilityAt(Vector2 mousePosition)
{
	if (!floorControlEnabled_ || !CheckCollisionPointRec(mousePosition, GetFloorControlBounds()))
	{
		return false;
	}
	showFloor_ = !showFloor_;
	return true;
}

Rectangle FloorPopup::GetFloorOpacitySliderBounds() const
{
	const Rectangle gridBounds = ToolbarPalette::GetGridBounds(GetBounds());
	return { gridBounds.x, gridBounds.y + gridBounds.height + FloorControlGap + 22.0f,
		gridBounds.width, 24.0f };
}

void FloorPopup::UpdateOpacity(Vector2 mousePosition, float& floorOpacity, ToolbarUpdate& update)
{
	if (draggingFloorOpacity_)
	{
		const Rectangle slider = GetFloorOpacitySliderBounds();
		floorOpacity = std::clamp((mousePosition.x - slider.x) / slider.width, 0.0f, 1.0f);
		update.pointerOverToolbar = true;
		if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
		{
			draggingFloorOpacity_ = false;
			update.floorOpacityChanged = true;
		}
	}
}
