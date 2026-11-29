#include "LightingPopup.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace
{
	constexpr float LightingPopupWidth = 220.0f;
	constexpr float LightingSliderRowHeight = 54.0f;
	constexpr float LightingPopupPadding = 12.0f;
	constexpr int LightingSliderCount = 4;
	constexpr float LightingResetTop = 64.0f + (LightingSliderCount - 1) * LightingSliderRowHeight;
	constexpr float LightingPopupHeight = LightingResetTop + TOOLBAR_BUTTON_HEIGHT + 6.0f;
}

Rectangle LightingPopup::GetBounds() const
{
	return { ToolbarLayout::GetLightingButtonBounds().x, ToolbarLayout::ToolbarHeight + 8.0f,
		LightingPopupWidth, LightingPopupHeight };
}

Rectangle LightingPopup::GetLightingSliderBounds(int row) const
{
	const Rectangle popup = GetBounds();
	return { popup.x + LightingPopupPadding, popup.y + 30.0f + row * LightingSliderRowHeight,
		popup.width - 2.0f * LightingPopupPadding, 24.0f };
}

Rectangle LightingPopup::GetLightingResetButtonBounds() const
{
	const Rectangle popup = GetBounds();
	return { popup.x + LightingPopupPadding, popup.y + LightingResetTop,
		popup.width - 2.0f * LightingPopupPadding, TOOLBAR_BUTTON_HEIGHT };
}

PopupClick LightingPopup::HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update)
{
	if (CheckCollisionPointRec(mousePosition, GetLightingResetButtonBounds()))
	{
		update.lightingChanged = settings.lightingBrightness != DEFAULT_LIGHTING_BRIGHTNESS ||
			settings.lightingAmbient != DEFAULT_LIGHTING_AMBIENT ||
			settings.lightingAngleOffset != DEFAULT_LIGHTING_ANGLE_OFFSET ||
			settings.lightingElevationOffset != DEFAULT_LIGHTING_ELEVATION_OFFSET;
		settings.lightingBrightness = DEFAULT_LIGHTING_BRIGHTNESS;
		settings.lightingAmbient = DEFAULT_LIGHTING_AMBIENT;
		settings.lightingAngleOffset = DEFAULT_LIGHTING_ANGLE_OFFSET;
		settings.lightingElevationOffset = DEFAULT_LIGHTING_ELEVATION_OFFSET;
	}
	else if (CheckCollisionPointRec(mousePosition, GetBounds()))
	{
		for (int row = 0; row < LightingSliderCount; ++row)
		{
			if (CheckCollisionPointRec(mousePosition, GetLightingSliderBounds(row)))
			{
				draggedLightingSlider_ = row;
				break;
			}
		}
	}
	else
	{
		return PopupClick::Close;
	}
	return PopupClick::KeepOpen;
}

void LightingPopup::UpdateActive(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update)
{
	if (draggedLightingSlider_ >= 0)
	{
		const Rectangle slider = GetLightingSliderBounds(draggedLightingSlider_);
		const float amount = std::clamp((mousePosition.x - slider.x) / slider.width, 0.0f, 1.0f);
		switch (draggedLightingSlider_)
		{
			case 0:
				settings.lightingBrightness = std::lerp(MIN_LIGHTING_BRIGHTNESS, MAX_LIGHTING_BRIGHTNESS, amount);
				break;
			case 1:
				settings.lightingAmbient = std::lerp(MIN_LIGHTING_AMBIENT, MAX_LIGHTING_AMBIENT, amount);
				break;
			case 2:
				settings.lightingAngleOffset = std::lerp(MIN_LIGHTING_ANGLE_OFFSET, MAX_LIGHTING_ANGLE_OFFSET, amount);
				break;
			default:
				settings.lightingElevationOffset = std::lerp(MIN_LIGHTING_ELEVATION_OFFSET, MAX_LIGHTING_ELEVATION_OFFSET, amount);
				break;
		}
		update.pointerOverToolbar = true;
		if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
		{
			draggedLightingSlider_ = -1;
			update.lightingChanged = true;
		}
	}
}

void LightingPopup::Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const
{
	const Rectangle popup = GetBounds();
	DrawPopupRectangle(popup, { 34, 37, 44, 255 });
	const auto drawSlider = [&](int row, const char* label, const std::string& readout,
		float value, float minimum, float maximum)
		{
			const Rectangle slider = GetLightingSliderBounds(row);
			const float labelY = slider.y - 22.0f;
			DrawGuiText(label, { slider.x, labelY }, RAYWHITE);
			DrawGuiText(readout.c_str(),
				{ slider.x + slider.width - MeasureGuiText(readout.c_str()), labelY }, RAYWHITE);
			const float centerY = slider.y + slider.height * 0.5f;
			DrawRectangleRec({ slider.x, centerY - 2.0f, slider.width, 4.0f }, { 90, 90, 90, 255 });
			DrawRectangleRec({ slider.x + slider.width * 0.5f - 1.0f, centerY - 5.0f, 2.0f, 10.0f },
				{ 150, 150, 150, 255 });
			const float amount = (value - minimum) / (maximum - minimum);
			DrawCircleV({ slider.x + slider.width * amount, centerY }, 7.0f, RAYWHITE);
		};
	const std::string brightness = std::to_string(std::lround(settings.lightingBrightness * 100.0f)) + "%";
	const long shadowOffset = std::lround((settings.lightingAmbient - DEFAULT_LIGHTING_AMBIENT) * 100.0f);
	const std::string shadows = (shadowOffset > 0 ? "+" : "") + std::to_string(shadowOffset);
	drawSlider(0, "Brightness", brightness, settings.lightingBrightness, MIN_LIGHTING_BRIGHTNESS,
		MAX_LIGHTING_BRIGHTNESS);
	drawSlider(1, "Shadows", shadows, settings.lightingAmbient, MIN_LIGHTING_AMBIENT, MAX_LIGHTING_AMBIENT);
	const long angleOffset = std::lround(settings.lightingAngleOffset);
	const std::string angle = (angleOffset > 0 ? "+" : "") + std::to_string(angleOffset) + "\xC2\xB0";
	drawSlider(2, "Light angle", angle, settings.lightingAngleOffset, MIN_LIGHTING_ANGLE_OFFSET,
		MAX_LIGHTING_ANGLE_OFFSET);
	const long elevationOffset = std::lround(settings.lightingElevationOffset);
	const std::string elevation = (elevationOffset > 0 ? "+" : "") + std::to_string(elevationOffset) + "\xC2\xB0";
	drawSlider(3, "Light elevation", elevation, settings.lightingElevationOffset, MIN_LIGHTING_ELEVATION_OFFSET,
		MAX_LIGHTING_ELEVATION_OFFSET);
	const Rectangle reset = GetLightingResetButtonBounds();
	DrawButton(reset, "Reset", CheckCollisionPointRec(mousePosition, reset), true);
}
