#pragma push_macro("_CRT_SECURE_NO_WARNINGS")
#define _CRT_SECURE_NO_WARNINGS
#include "ViewerToolbar.h"
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4267)
#endif
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#undef RAYGUI_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#pragma pop_macro("_CRT_SECURE_NO_WARNINGS")

#include "config.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace
{
	constexpr float ToolbarVerticalMargin = 8.0f;
	constexpr int FilenameBarHeight = GUI_FONT_SIZE + 8;
	constexpr int FilenameBarPadding = 12;
	constexpr float ToolbarHeight = TOOLBAR_BUTTON_HEIGHT + ToolbarVerticalMargin * 2.0f;
	constexpr float ToolbarLeftMargin = 16.0f;
	constexpr float ToolbarRightMargin = 16.0f;
	constexpr float ButtonGap = 6.0f;
	constexpr float ViewportArrowInset = 16.0f;
	constexpr char OpenButtonLabel[] = "Open";
	constexpr char RecentButtonLabel[] = "Recent";
	constexpr char PreviousModelButtonLabel[] = "Prev";
	constexpr char NextModelButtonLabel[] = "Next";
	constexpr char LightingButtonLabel[] = "Lighting";
	constexpr char ModelColorButtonLabel[] = "Model";
	constexpr char FloorColorButtonLabel[] = "Floor";
	constexpr char ResetButtonLabel[] = "Reset view";
	constexpr float FloorControlHeight = 24.0f;
	constexpr float FloorSwitchWidth = 32.0f;
	constexpr float FloorSwitchHeight = 16.0f;
	constexpr float PaletteWidth = 162.0f;
	constexpr float PaletteHeight = 166.0f;
	constexpr float FloorPaletteHeight = 246.0f;
	constexpr float PaletteGridPadding = 10.0f;
	constexpr float PaletteGridTop = 12.0f;
	constexpr float FloorControlGap = 8.0f;
	constexpr float LightingPopupWidth = 220.0f;
	constexpr float LightingSliderRowHeight = 54.0f;
	constexpr float LightingPopupPadding = 12.0f;
	constexpr int LightingSliderCount = 4;
	constexpr float LightingResetTop = 64.0f + (LightingSliderCount - 1) * LightingSliderRowHeight;
	constexpr float LightingPopupHeight = LightingResetTop + TOOLBAR_BUTTON_HEIGHT + 6.0f;
	constexpr float RecentMenuMinWidth = 300.0f;
	constexpr float RecentMenuPadding = 10.0f;
	constexpr float RecentItemHeight = 28.0f;
	constexpr float ColorGridCellSize = 16.0f;
	constexpr float ColorGridCellGap = 2.0f;
	constexpr float ColorGridCellPitch = ColorGridCellSize + ColorGridCellGap;
	constexpr float PaletteHues[8] = { 0.0f, 30.0f, 60.0f, 120.0f,
									  180.0f, 210.0f, 240.0f, 280.0f };

	Color GetPaletteColor(int row, int column)
	{
		if (row == 0 && column == 0)
		{
			return { 220, 220, 220, 255 };
		}

		const float saturation = column == 0
			? 0.08f
			: 0.08f + static_cast<float>(column) * (0.92f / 7.0f);
		Color color = ColorFromHSV(PaletteHues[row], saturation, 1.0f);
		color.a = 255;
		return color;
	}

	float MeasureGuiText(const char* text)
	{
		const float spacing = static_cast<float>(GuiGetStyle(DEFAULT, TEXT_SPACING));
		return MeasureTextEx(GuiGetFont(), text, GUI_FONT_SIZE, spacing).x;
	}

	float GetButtonWidth(const char* label)
	{
		return std::ceil(MeasureGuiText(label) + 2.0f * TOOLBAR_BUTTON_HORIZONTAL_PADDING);
	}

	void DrawGuiText(const char* text, Vector2 position, Color color)
	{
		const float spacing = static_cast<float>(GuiGetStyle(DEFAULT, TEXT_SPACING));
		position.x = std::round(position.x);
		position.y = std::round(position.y);
		DrawTextEx(GuiGetFont(), text, position, GUI_FONT_SIZE, spacing, color);
	}

	Vector2 GetViewportArrowCenter(bool next)
	{
		const float inset = ViewportArrowInset + VIEWPORT_NAVIGATION_ARROW_RADIUS;
		return { next ? GetScreenWidth() - inset : inset,
			(ToolbarHeight + GetScreenHeight() - FilenameBarHeight) * 0.5f };
	}

	bool IsViewportArrowHovered(Vector2 mousePosition, bool next)
	{
		return CheckCollisionPointCircle(mousePosition, GetViewportArrowCenter(next), VIEWPORT_NAVIGATION_ARROW_RADIUS);
	}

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

	void DrawPopupRectangle(Rectangle bounds, Color color)
	{
		const float shortestSide = std::min(bounds.width, bounds.height);
		const float roundness = shortestSide > 0.0f
			? std::clamp(2.0f * TOOLBAR_POPUP_CORNER_RADIUS / shortestSide, 0.0f, 1.0f)
			: 0.0f;
		DrawRectangleRounded(bounds, roundness, 8, color);
	}

	void DrawButton(
		const Rectangle bounds,
		const char* text,
		bool hovered,
		bool enabled,
		bool active = false)
	{
		const Color buttonColor = !enabled ? Color{ 52, 52, 52, 255 }
			: active ? Color{ 105, 105, 105, 255 }
			: hovered ? Color{ 88, 88, 88, 255 }
		: Color{ 68, 68, 68, 255 };
		DrawRectangleRounded(bounds, 0.18f, 8, buttonColor);
		const Color textColor = enabled ? RAYWHITE : Color{ 156, 156, 156, 255 };
		DrawGuiText(text,
			{ bounds.x + (bounds.width - MeasureGuiText(text)) * 0.5f,
			  bounds.y + (bounds.height - GUI_FONT_SIZE) * 0.5f }, textColor);
	}
}

int ViewerToolbar::GetMinimumWidth()
{
	return static_cast<int>(ToolbarLeftMargin + GetButtonWidth(OpenButtonLabel) + GetButtonWidth(RecentButtonLabel) +
		GetButtonWidth(PreviousModelButtonLabel) + GetButtonWidth(NextModelButtonLabel) +
		GetButtonWidth(LightingButtonLabel) + GetButtonWidth(ModelColorButtonLabel) +
		GetButtonWidth(FloorColorButtonLabel) + GetButtonWidth(ResetButtonLabel) +
		ButtonGap * 7.0f + ToolbarRightMargin);
}

ToolbarUpdate ViewerToolbar::Update(Color& modelColor, Color& floorColor, float& floorOpacity,
	float& lightingBrightness, float& lightingAmbient, float& lightingAngleOffset, float& lightingElevationOffset)
{
	ToolbarUpdate update;
	const Vector2 mousePosition = GetMousePosition();
	const bool viewportNavigationActive = !recentMenuOpen_ && activePopup_ == ActivePopup::None;
	const bool previousArrowHovered = viewportNavigationActive && hasPreviousModel_ &&
		IsViewportArrowHovered(mousePosition, false);
	const bool nextArrowHovered = viewportNavigationActive && hasNextModel_ &&
		IsViewportArrowHovered(mousePosition, true);
	update.pointerOverToolbar = previousArrowHovered || nextArrowHovered;

	if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
	{
		bool clickHandled = false;
		if (recentMenuOpen_)
		{
			if (CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()))
			{
				recentMenuOpen_ = false;
				clickHandled = true;
			}
			else if (CheckCollisionPointRec(mousePosition, GetRecentMenuBounds()))
			{
				update.pointerOverToolbar = true;
				for (std::size_t index = 0; index < recentFilenames_.size(); ++index)
				{
					if (CheckCollisionPointRec(
						mousePosition, GetRecentFileBounds(index)))
					{
						update.recentFileIndex = static_cast<int>(index);
						break;
					}
				}
				clickHandled = true;
			}
			else
			{
				recentMenuOpen_ = false;
			}
		}

		if (!clickHandled && hasPreviousModel_ &&
			(previousArrowHovered || CheckCollisionPointRec(mousePosition, GetPreviousModelButtonBounds())))
		{
			update.previousModelRequested = true;
			activePopup_ = ActivePopup::None;
		}
		else if (!clickHandled && hasNextModel_ &&
			(nextArrowHovered || CheckCollisionPointRec(mousePosition, GetNextModelButtonBounds())))
		{
			update.nextModelRequested = true;
			activePopup_ = ActivePopup::None;
		}
		else if (!clickHandled &&
			CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()))
		{
			update.openModelRequested = true;
			activePopup_ = ActivePopup::None;
		}
		else if (!clickHandled && !recentMenuOpen_ &&
			CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()))
		{
			recentMenuOpen_ = !recentFilenames_.empty();
			activePopup_ = ActivePopup::None;
		}
		else if (!clickHandled &&
			CheckCollisionPointRec(mousePosition, GetLightingButtonBounds()))
		{
			activePopup_ = activePopup_ == ActivePopup::Lighting
				? ActivePopup::None
				: ActivePopup::Lighting;
		}
		else if (!clickHandled &&
			CheckCollisionPointRec(mousePosition, GetModelColorButtonBounds()))
		{
			activePopup_ = activePopup_ == ActivePopup::Model
				? ActivePopup::None
				: ActivePopup::Model;
		}
		else if (!clickHandled &&
			CheckCollisionPointRec(mousePosition, GetFloorColorButtonBounds()))
		{
			activePopup_ = activePopup_ == ActivePopup::Floor
				? ActivePopup::None
				: ActivePopup::Floor;
		}
		else if (!clickHandled && activePopup_ == ActivePopup::Lighting)
		{
			if (CheckCollisionPointRec(mousePosition, GetLightingResetButtonBounds()))
			{
				update.lightingChanged = lightingBrightness != DEFAULT_LIGHTING_BRIGHTNESS ||
					lightingAmbient != DEFAULT_LIGHTING_AMBIENT ||
					lightingAngleOffset != DEFAULT_LIGHTING_ANGLE_OFFSET ||
					lightingElevationOffset != DEFAULT_LIGHTING_ELEVATION_OFFSET;
				lightingBrightness = DEFAULT_LIGHTING_BRIGHTNESS;
				lightingAmbient = DEFAULT_LIGHTING_AMBIENT;
				lightingAngleOffset = DEFAULT_LIGHTING_ANGLE_OFFSET;
				lightingElevationOffset = DEFAULT_LIGHTING_ELEVATION_OFFSET;
			}
			else if (CheckCollisionPointRec(mousePosition, GetLightingPopupBounds()))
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
				activePopup_ = ActivePopup::None;
			}
		}
		else if (!clickHandled && activePopup_ != ActivePopup::None)
		{
			const Rectangle buttonBounds = activePopup_ == ActivePopup::Model
				? GetModelColorButtonBounds()
				: GetFloorColorButtonBounds();
			const Rectangle paletteBounds = GetPaletteBounds(
				buttonBounds, activePopup_ == ActivePopup::Floor);
			const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
			if (CheckCollisionPointRec(mousePosition, gridBounds))
			{
				const int column = std::clamp(
					static_cast<int>((mousePosition.x - gridBounds.x) / ColorGridCellPitch),
					0, 7);
				const int row = std::clamp(
					static_cast<int>((mousePosition.y - gridBounds.y) / ColorGridCellPitch),
					0, 7);
				Color& selectedColor = activePopup_ == ActivePopup::Model
					? modelColor
					: floorColor;
				const Color previousColor = selectedColor;
				selectedColor = GetPaletteColor(row, column);
				const bool changed = previousColor.r != selectedColor.r ||
					previousColor.g != selectedColor.g ||
					previousColor.b != selectedColor.b ||
					previousColor.a != selectedColor.a;
				update.modelColorChanged =
					activePopup_ == ActivePopup::Model && changed;
				update.floorColorChanged =
					activePopup_ == ActivePopup::Floor && changed;
			}
			else if (activePopup_ == ActivePopup::Floor &&
				CheckCollisionPointRec(mousePosition, GetFloorOpacitySliderBounds()))
			{
				draggingFloorOpacity_ = true;
			}
			else if (!CheckCollisionPointRec(mousePosition, paletteBounds))
			{
				activePopup_ = ActivePopup::None;
			}
		}

		if (activePopup_ == ActivePopup::Floor &&
			floorControlEnabled_ &&
			IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
			CheckCollisionPointRec(mousePosition, GetFloorControlBounds()))
		{
			showFloor_ = !showFloor_;
			update.floorChanged = true;
		}
		else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
			CheckCollisionPointRec(mousePosition, GetResetButtonBounds()))
		{
			update.resetViewRequested = true;
		}
	}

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

	update.pointerOverToolbar = update.pointerOverToolbar ||
		CheckCollisionPointRec(mousePosition, GetBounds());
	if (recentMenuOpen_)
	{
		update.pointerOverToolbar = update.pointerOverToolbar ||
			CheckCollisionPointRec(mousePosition, GetRecentMenuBounds());
	}
	if (activePopup_ == ActivePopup::Lighting)
	{
		if (draggedLightingSlider_ >= 0)
		{
			const Rectangle slider = GetLightingSliderBounds(draggedLightingSlider_);
			const float amount = std::clamp((mousePosition.x - slider.x) / slider.width, 0.0f, 1.0f);
			if (draggedLightingSlider_ == 0)
			{
				lightingBrightness = std::lerp(MIN_LIGHTING_BRIGHTNESS, MAX_LIGHTING_BRIGHTNESS, amount);
			}
			else if (draggedLightingSlider_ == 1)
			{
				lightingAmbient = std::lerp(MIN_LIGHTING_AMBIENT, MAX_LIGHTING_AMBIENT, amount);
			}
			else if (draggedLightingSlider_ == 2)
			{
				lightingAngleOffset = std::lerp(MIN_LIGHTING_ANGLE_OFFSET, MAX_LIGHTING_ANGLE_OFFSET, amount);
			}
			else
			{
				lightingElevationOffset = std::lerp(MIN_LIGHTING_ELEVATION_OFFSET, MAX_LIGHTING_ELEVATION_OFFSET, amount);
			}
			update.pointerOverToolbar = true;
			if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
			{
				draggedLightingSlider_ = -1;
				update.lightingChanged = true;
			}
		}
		update.pointerOverToolbar = update.pointerOverToolbar ||
			CheckCollisionPointRec(mousePosition, GetLightingPopupBounds());
	}
	else if (activePopup_ != ActivePopup::None)
	{
		const Rectangle buttonBounds = activePopup_ == ActivePopup::Model
			? GetModelColorButtonBounds()
			: GetFloorColorButtonBounds();
		const bool floorPalette = activePopup_ == ActivePopup::Floor;
		update.pointerOverToolbar = update.pointerOverToolbar ||
			CheckCollisionPointRec(
				mousePosition, GetPaletteBounds(buttonBounds, floorPalette));
	}
	return update;
}

void ViewerToolbar::SetShowFloor(bool showFloor)
{
	showFloor_ = showFloor;
}

void ViewerToolbar::SetFloorControlEnabled(bool enabled)
{
	floorControlEnabled_ = enabled;
}

void ViewerToolbar::SetModelNavigationState(
	bool hasPreviousModel,
	bool hasNextModel)
{
	hasPreviousModel_ = hasPreviousModel;
	hasNextModel_ = hasNextModel;
}

void ViewerToolbar::SetRecentFiles(
	const std::vector<std::filesystem::path>& recentFiles)
{
	recentFilenames_.clear();
	recentFilenames_.reserve(recentFiles.size());
	recentFilenameWidth_ = 0.0f;
	for (const auto& path : recentFiles)
	{
		const std::u8string name = path.filename().u8string();
		const std::string& filename = recentFilenames_.emplace_back(
			reinterpret_cast<const char*>(name.data()), name.size());
		recentFilenameWidth_ = std::max(recentFilenameWidth_, MeasureGuiText(filename.c_str()));
	}
}

void ViewerToolbar::CloseRecentMenu()
{
	recentMenuOpen_ = false;
}

void ViewerToolbar::Draw(const Color& modelColor, const Color& floorColor, float floorOpacity,
	float lightingBrightness, float lightingAmbient, float lightingAngleOffset, float lightingElevationOffset) const
{
	const Vector2 mousePosition = GetMousePosition();
	DrawViewportArrow(mousePosition, false, hasPreviousModel_);
	DrawViewportArrow(mousePosition, true, hasNextModel_);

	DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
		{ 34, 37, 44, 255 });
	DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
		static_cast<int>(ToolbarHeight) - 1, { 65, 69, 76, 255 });

	DrawButton(GetOpenButtonBounds(), OpenButtonLabel,
		CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()), true);
	DrawButton(GetRecentButtonBounds(), RecentButtonLabel,
		CheckCollisionPointRec(mousePosition, GetRecentButtonBounds()),
		!recentFilenames_.empty() || recentMenuOpen_, recentMenuOpen_);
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

	if (activePopup_ == ActivePopup::Lighting)
	{
		const Rectangle popup = GetLightingPopupBounds();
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
		const std::string brightness = std::to_string(std::lround(lightingBrightness * 100.0f)) + "%";
		const long shadowOffset = std::lround((lightingAmbient - DEFAULT_LIGHTING_AMBIENT) * 100.0f);
		const std::string shadows = (shadowOffset > 0 ? "+" : "") + std::to_string(shadowOffset);
		drawSlider(0, "Brightness", brightness, lightingBrightness, MIN_LIGHTING_BRIGHTNESS,
			MAX_LIGHTING_BRIGHTNESS);
		drawSlider(1, "Shadows", shadows, lightingAmbient, MIN_LIGHTING_AMBIENT, MAX_LIGHTING_AMBIENT);
		const long angleOffset = std::lround(lightingAngleOffset);
		const std::string angle = (angleOffset > 0 ? "+" : "") + std::to_string(angleOffset) + "\xC2\xB0";
		drawSlider(2, "Light angle", angle, lightingAngleOffset, MIN_LIGHTING_ANGLE_OFFSET,
			MAX_LIGHTING_ANGLE_OFFSET);
		const long elevationOffset = std::lround(lightingElevationOffset);
		const std::string elevation = (elevationOffset > 0 ? "+" : "") + std::to_string(elevationOffset) + "\xC2\xB0";
		drawSlider(3, "Light elevation", elevation, lightingElevationOffset, MIN_LIGHTING_ELEVATION_OFFSET,
			MAX_LIGHTING_ELEVATION_OFFSET);
		const Rectangle reset = GetLightingResetButtonBounds();
		DrawButton(reset, "Reset", CheckCollisionPointRec(mousePosition, reset), true);
	}
	else if (activePopup_ != ActivePopup::None)
	{
		const Rectangle buttonBounds = activePopup_ == ActivePopup::Model
			? GetModelColorButtonBounds()
			: GetFloorColorButtonBounds();
		const bool floorPalette = activePopup_ == ActivePopup::Floor;
		const Rectangle paletteBounds = GetPaletteBounds(buttonBounds, floorPalette);
		const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
		const Color selectedColor = activePopup_ == ActivePopup::Model
			? modelColor
			: floorColor;
		DrawPopupRectangle(paletteBounds, { 34, 37, 44, 255 });
		for (int row = 0; row < 8; ++row)
		{
			for (int column = 0; column < 8; ++column)
			{
				const Color cellColor = GetPaletteColor(row, column);
				const Rectangle cellBounds = {
					gridBounds.x + column * ColorGridCellPitch,
					gridBounds.y + row * ColorGridCellPitch,
					ColorGridCellSize,
					ColorGridCellSize };
				DrawRectangle(
					static_cast<int>(cellBounds.x),
					static_cast<int>(cellBounds.y),
					static_cast<int>(ColorGridCellSize),
					static_cast<int>(ColorGridCellSize),
					cellColor);
				if (cellColor.r == selectedColor.r &&
					cellColor.g == selectedColor.g &&
					cellColor.b == selectedColor.b &&
					cellColor.a == selectedColor.a)
				{
					DrawRectangleLinesEx(cellBounds, 2.0f, RAYWHITE);
				}
			}
		}
		DrawRectangleLinesEx(gridBounds, 1.0f, { 65, 69, 76, 255 });

		if (floorPalette)
		{
			const Rectangle slider = GetFloorOpacitySliderBounds();
			const float labelY = slider.y - 22.0f;
			DrawGuiText("Opacity", { slider.x, labelY }, RAYWHITE);
			const float centerY = slider.y + slider.height * 0.5f;
			DrawRectangleRec({ slider.x, centerY - 2.0f, slider.width, 4.0f }, { 90, 90, 90, 255 });
			DrawCircleV({ slider.x + slider.width * floorOpacity, centerY }, 7.0f, RAYWHITE);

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
	}

	if (recentMenuOpen_)
	{
		const Rectangle menuBounds = GetRecentMenuBounds();
		DrawPopupRectangle(menuBounds, { 34, 37, 44, 255 });
		if (recentFilenames_.empty())
		{
			DrawGuiText("No recent files.",
				{ menuBounds.x + RecentMenuPadding,
				 menuBounds.y + (menuBounds.height - GUI_FONT_SIZE) * 0.5f },
				RAYWHITE);
		}
		for (std::size_t index = 0; index < recentFilenames_.size(); ++index)
		{
			const Rectangle itemBounds = GetRecentFileBounds(index);
			const bool hovered = CheckCollisionPointRec(mousePosition, itemBounds);
			if (hovered)
			{
				const Color hoverColor{ 47, 111, 190, 255 };
				if (index == 0 || index + 1 == recentFilenames_.size())
				{
					DrawPopupRectangle(itemBounds, hoverColor);
				}
				else
				{
					DrawRectangleRec(itemBounds, hoverColor);
				}
			}

			const float textWidth = itemBounds.width - 2.0f * RecentMenuPadding;
			if (textWidth <= 0.0f)
			{
				continue;
			}
			const bool clipText = recentFilenameWidth_ > textWidth;
			if (clipText)
			{
				BeginScissorMode(static_cast<int>(itemBounds.x + RecentMenuPadding),
					static_cast<int>(itemBounds.y), static_cast<int>(textWidth),
					static_cast<int>(itemBounds.height));
			}
			DrawGuiText(recentFilenames_[index].c_str(),
				{ itemBounds.x + RecentMenuPadding,
				 itemBounds.y + (itemBounds.height - GUI_FONT_SIZE) * 0.5f },
				RAYWHITE);
			if (clipText)
			{
				EndScissorMode();
			}
		}
	}
}

void ViewerToolbar::DrawFilenameBar(const char* filename) const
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

bool ViewerToolbar::ShouldDrawFloor() const
{
	return showFloor_;
}

Rectangle ViewerToolbar::GetBounds() const
{
	return { 0.0f, 0.0f, static_cast<float>(GetScreenWidth()), ToolbarHeight };
}

Rectangle ViewerToolbar::GetPreviousModelButtonBounds() const
{
	const Rectangle recentBounds = GetRecentButtonBounds();
	return { recentBounds.x + recentBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(PreviousModelButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetNextModelButtonBounds() const
{
	const Rectangle previousBounds = GetPreviousModelButtonBounds();
	return { previousBounds.x + previousBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(NextModelButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetOpenButtonBounds() const
{
	return { ToolbarLeftMargin, ToolbarVerticalMargin, GetButtonWidth(OpenButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetModelColorButtonBounds() const
{
	const Rectangle floorBounds = GetFloorColorButtonBounds();
	return { floorBounds.x - ButtonGap - GetButtonWidth(ModelColorButtonLabel),
			ToolbarVerticalMargin, GetButtonWidth(ModelColorButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetLightingButtonBounds() const
{
	const Rectangle modelBounds = GetModelColorButtonBounds();
	return { modelBounds.x - ButtonGap - GetButtonWidth(LightingButtonLabel), ToolbarVerticalMargin,
		GetButtonWidth(LightingButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetLightingPopupBounds() const
{
	return { GetLightingButtonBounds().x, ToolbarHeight + 8.0f,
		LightingPopupWidth, LightingPopupHeight };
}

Rectangle ViewerToolbar::GetLightingSliderBounds(int row) const
{
	const Rectangle popup = GetLightingPopupBounds();
	return { popup.x + LightingPopupPadding, popup.y + 30.0f + row * LightingSliderRowHeight,
		popup.width - 2.0f * LightingPopupPadding, 24.0f };
}

Rectangle ViewerToolbar::GetLightingResetButtonBounds() const
{
	const Rectangle popup = GetLightingPopupBounds();
	return { popup.x + LightingPopupPadding, popup.y + LightingResetTop,
		popup.width - 2.0f * LightingPopupPadding, TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetRecentButtonBounds() const
{
	const Rectangle openBounds = GetOpenButtonBounds();
	return { openBounds.x + openBounds.width + ButtonGap,
			ToolbarVerticalMargin, GetButtonWidth(RecentButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetRecentMenuBounds() const
{
	const Rectangle buttonBounds = GetRecentButtonBounds();
	const float height = static_cast<float>(
		std::max<std::size_t>(recentFilenames_.size(), 1)) *
		RecentItemHeight;
	const float right = GetScreenWidth() - ToolbarRightMargin;
	const float availableWidth = std::max(0.0f, right - ToolbarLeftMargin);
	const float desiredWidth = std::max(RecentMenuMinWidth,
		std::ceil(recentFilenameWidth_) + 2.0f * RecentMenuPadding);
	const float width = std::min(desiredWidth, availableWidth);
	return { std::min(buttonBounds.x, right - width), ToolbarHeight + 8.0f, width, height };
}

Rectangle ViewerToolbar::GetRecentFileBounds(std::size_t index) const
{
	const Rectangle menuBounds = GetRecentMenuBounds();
	return { menuBounds.x, menuBounds.y + static_cast<float>(index) *
				RecentItemHeight,
			menuBounds.width, RecentItemHeight };
}

Rectangle ViewerToolbar::GetFloorColorButtonBounds() const
{
	const Rectangle resetBounds = GetResetButtonBounds();
	return { resetBounds.x - ButtonGap - GetButtonWidth(FloorColorButtonLabel),
			ToolbarVerticalMargin, GetButtonWidth(FloorColorButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetFloorControlBounds() const
{
	const Rectangle slider = GetFloorOpacitySliderBounds();
	return { slider.x, slider.y + slider.height + FloorControlGap,
			slider.width, FloorControlHeight };
}

Rectangle ViewerToolbar::GetFloorOpacitySliderBounds() const
{
	const Rectangle paletteBounds = GetPaletteBounds(
		GetFloorColorButtonBounds(), true);
	const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
	return { gridBounds.x, gridBounds.y + gridBounds.height + FloorControlGap + 22.0f,
		gridBounds.width, 24.0f };
}

Rectangle ViewerToolbar::GetFloorSwitchBounds() const
{
	const Rectangle floorControlBounds = GetFloorControlBounds();
	return { floorControlBounds.x + floorControlBounds.width - FloorSwitchWidth,
			floorControlBounds.y + (floorControlBounds.height - FloorSwitchHeight) * 0.5f,
			FloorSwitchWidth, FloorSwitchHeight };
}

Rectangle ViewerToolbar::GetResetButtonBounds() const
{
	const float buttonX = static_cast<float>(GetScreenWidth()) -
		ToolbarRightMargin - GetButtonWidth(ResetButtonLabel);
	return { buttonX, ToolbarVerticalMargin, GetButtonWidth(ResetButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetPaletteBounds(
	const Rectangle& buttonBounds,
	bool includeFloorControl) const
{
	return { buttonBounds.x, ToolbarHeight + 8.0f, PaletteWidth,
			includeFloorControl ? FloorPaletteHeight : PaletteHeight };
}

Rectangle ViewerToolbar::GetPaletteGridBounds(const Rectangle& paletteBounds) const
{
	return { paletteBounds.x + PaletteGridPadding,
			paletteBounds.y + PaletteGridTop,
			ColorGridCellPitch * 7.0f + ColorGridCellSize,
			ColorGridCellPitch * 7.0f + ColorGridCellSize };
}
