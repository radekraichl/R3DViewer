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

#include "Config.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <initializer_list>
#include <string>

namespace
{
	constexpr float ToolbarVerticalMargin = 8.0f;
	constexpr int FilenameBarHeight = GUI_FONT_SIZE + 8;
	constexpr int FilenameBarPadding = 12;
	constexpr float ToolbarHeight = TOOLBAR_BUTTON_HEIGHT + ToolbarVerticalMargin * 2.0f;
	constexpr float SideMargin = 8.0f;
	constexpr float ButtonGap = 6.0f;
	constexpr float MenuButtonWidth = 32.0f;
	constexpr float CachePopupPadding = 12.0f;
	constexpr char ClearCacheButtonLabel[] = "Clear cache";
	constexpr char AboutButtonLabel[] = "About";
	constexpr char ClearCacheErrorLabel[] = "Could not clear cache";
	constexpr char OpenButtonLabel[] = "Open";
	constexpr char RecentButtonLabel[] = "Recent";
	constexpr char PreviousModelButtonLabel[] = "Prev";
	constexpr char NextModelButtonLabel[] = "Next";
	constexpr char LightingButtonLabel[] = "Lighting";
	constexpr char ModelColorButtonLabel[] = "Model";
	constexpr char FloorColorButtonLabel[] = "Floor";
	constexpr char ResetButtonLabel[] = "Reset view";
	constexpr char ErrorDialogTitle[] = "Unable to open file";
	constexpr char DialogButtonLabel[] = "OK";
	constexpr float DialogPadding = 20.0f;
	constexpr float DialogLineHeight = GUI_FONT_SIZE + 8.0f;
	constexpr float DialogButtonMinWidth = 100.0f;
	constexpr std::initializer_list<const char*> AboutLines{
		"R3DViewer",
		"2026 - Radek Raichl",
		"Codex CLI, Copilot CLI, ChatGPT, Claude",
		"\n",
		"radekraichl@gmail.com",
		"github.com/radekraichl",
		"\n",
		"PolyForm Noncommercial License 1.0.0",
		"Noncommercial use, modification and sharing",
		"\n"
	};
	constexpr float FloorControlHeight = 24.0f;
	constexpr float FloorSwitchWidth = 32.0f;
	constexpr float FloorSwitchHeight = 16.0f;
	constexpr float PaletteWidth = 162.0f;
	constexpr float PaletteHeight = 166.0f;
	constexpr float ModelInfoGap = 8.0f;
	constexpr float ModelInfoLineHeight = GUI_FONT_SIZE + ModelInfoGap;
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
	constexpr float RecentRemoveWidth = RecentItemHeight;

	Rectangle GetRecentRemoveBounds(Rectangle itemBounds)
	{
		itemBounds.width = std::min(itemBounds.width, RecentRemoveWidth);
		return itemBounds;
	}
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

	std::string FormatMeshCount(std::size_t count)
	{
		if (count >= 1'000'000)
		{
			return std::format("{:.2f}M", count / 1'000'000.0);
		}
		if (count >= 1'000)
		{
			return std::format("{:.2f}K", count / 1'000.0);
		}
		return std::format("{}", count);
	}

	float GetButtonWidth(const char* label)
	{
		return std::ceil(MeasureGuiText(label) + 2.0f * TOOLBAR_BUTTON_HORIZONTAL_PADDING);
	}

	float GetDialogHeight(std::size_t lineCount)
	{
		return 2.0f * DialogPadding + lineCount * DialogLineHeight + TOOLBAR_BUTTON_HEIGHT;
	}

	Rectangle GetDialogButtonBounds(float height)
	{
		const float width = std::max(DialogButtonMinWidth, GetButtonWidth(DialogButtonLabel));
		return { std::round((GetScreenWidth() - width) * 0.5f),
			std::round((GetScreenHeight() + height) * 0.5f) -
				DialogPadding - TOOLBAR_BUTTON_HEIGHT,
			width, TOOLBAR_BUTTON_HEIGHT };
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
		const float inset = SideMargin + VIEWPORT_NAVIGATION_ARROW_RADIUS;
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
	bool IsDialogDismissed(std::size_t lineCount)
	{
		return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) ||
			IsKeyPressed(KEY_KP_ENTER) ||
			(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
				CheckCollisionPointRec(GetMousePosition(), GetDialogButtonBounds(GetDialogHeight(lineCount))));
	}

	void DrawDialog(std::initializer_list<const char*> lines, Color titleColor)
	{
		float contentWidth = DialogButtonMinWidth;
		for (const char* line : lines)
		{
			contentWidth = std::max(contentWidth, MeasureGuiText(line));
		}
		const float width = std::ceil(contentWidth) + 2.0f * DialogPadding;
		const float height = GetDialogHeight(lines.size());
		const Rectangle bounds{ std::round((GetScreenWidth() - width) * 0.5f),
			std::round((GetScreenHeight() - height) * 0.5f), width, height };
		DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), { 0, 0, 0, 140 });
		DrawPopupRectangle(bounds, { 34, 37, 44, 255 });
		float y = bounds.y + DialogPadding;
		Color lineColor = titleColor;
		for (const char* line : lines)
		{
			DrawGuiText(line, { bounds.x + (bounds.width - MeasureGuiText(line)) * 0.5f, y }, lineColor);
			y += DialogLineHeight;
			lineColor = RAYWHITE;
		}
		const Rectangle buttonBounds = GetDialogButtonBounds(height);
		DrawButton(buttonBounds, DialogButtonLabel,
			CheckCollisionPointRec(GetMousePosition(), buttonBounds), true);
	}
}

bool ViewerToolbar::IsErrorDialogDismissed()
{
	return IsDialogDismissed(2);
}

void ViewerToolbar::DrawErrorDialog(const char* message)
{
	DrawDialog({ ErrorDialogTitle, message }, { 255, 130, 130, 255 });
}

bool ViewerToolbar::IsAboutOpen() const
{
	return aboutOpen_;
}

void ViewerToolbar::UpdateAboutDialog()
{
	aboutOpen_ = !IsDialogDismissed(AboutLines.size());
}

void ViewerToolbar::DrawAboutDialog() const
{
	DrawDialog(AboutLines, RAYWHITE);
}

int ViewerToolbar::GetMinimumWidth()
{
	return static_cast<int>(SideMargin + MenuButtonWidth + GetButtonWidth(OpenButtonLabel) + GetButtonWidth(RecentButtonLabel) +
		GetButtonWidth(PreviousModelButtonLabel) + GetButtonWidth(NextModelButtonLabel) +
		GetButtonWidth(LightingButtonLabel) + GetButtonWidth(ModelColorButtonLabel) +
		GetButtonWidth(FloorColorButtonLabel) + GetButtonWidth(ResetButtonLabel) +
		ButtonGap * 8.0f + SideMargin);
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
					const Rectangle itemBounds = GetRecentFileBounds(index);
					if (CheckCollisionPointRec(mousePosition, GetRecentRemoveBounds(itemBounds)))
					{
						update.removeRecentFileIndex = static_cast<int>(index);
						break;
					}
					if (CheckCollisionPointRec(mousePosition, itemBounds))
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
			CheckCollisionPointRec(mousePosition, GetMenuButtonBounds()))
		{
			update.cacheMenuOpened = activePopup_ != ActivePopup::Cache;
			activePopup_ = update.cacheMenuOpened ? ActivePopup::Cache : ActivePopup::None;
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
		else if (!clickHandled && activePopup_ == ActivePopup::Cache)
		{
			if (CheckCollisionPointRec(mousePosition, GetAboutButtonBounds()))
			{
				aboutOpen_ = true;
				update.pointerOverToolbar = true;
				activePopup_ = ActivePopup::None;
			}
			else if (CheckCollisionPointRec(mousePosition, GetCachePopupBounds()))
			{
				update.clearCacheRequested = cacheCanClear_ &&
					CheckCollisionPointRec(mousePosition, GetClearCacheButtonBounds());
			}
			else
			{
				activePopup_ = ActivePopup::None;
			}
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
	if (activePopup_ == ActivePopup::Cache)
	{
		update.pointerOverToolbar = update.pointerOverToolbar ||
			CheckCollisionPointRec(mousePosition, GetCachePopupBounds());
	}
	else if (activePopup_ == ActivePopup::Lighting)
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

void ViewerToolbar::SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount)
{
	if (vertexCount == 0)
	{
		modelTriangleValue_.clear();
		modelVertexValue_.clear();
		return;
	}
	modelTriangleValue_ = FormatMeshCount(triangleCount);
	modelVertexValue_ = FormatMeshCount(vertexCount);
}

void ViewerToolbar::SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed)
{
	cacheClearFailed_ = clearFailed;
	cacheCanClear_ = !bytes || *bytes > 0;
	if (!bytes)
	{
		cacheSizeLabel_ = "Cache size unavailable";
	}
	else if (*bytes >= 1024 * 1024)
	{
		cacheSizeLabel_ = std::format("Cache {:.2f} MiB", *bytes / (1024.0 * 1024.0));
	}
	else if (*bytes >= 1024)
	{
		cacheSizeLabel_ = std::format("Cache {:.2f} KiB", *bytes / 1024.0);
	}
	else
	{
		cacheSizeLabel_ = std::format("Cache {} B", *bytes);
	}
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

	if (activePopup_ == ActivePopup::Cache)
	{
		const Rectangle popup = GetCachePopupBounds();
		DrawPopupRectangle(popup, { 34, 37, 44, 255 });
		const float sizeLabelX = popup.x + (popup.width - MeasureGuiText(cacheSizeLabel_.c_str())) * 0.5f;
		DrawGuiText(cacheSizeLabel_.c_str(),
			{ sizeLabelX, popup.y + CachePopupPadding }, RAYWHITE);
		const Rectangle clearButton = GetClearCacheButtonBounds();
		DrawButton(clearButton, ClearCacheButtonLabel,
			CheckCollisionPointRec(mousePosition, clearButton), cacheCanClear_);
		const Rectangle aboutButton = GetAboutButtonBounds();
		DrawButton(aboutButton, AboutButtonLabel,
			CheckCollisionPointRec(mousePosition, aboutButton), true);
		if (cacheClearFailed_)
		{
			DrawGuiText(ClearCacheErrorLabel,
				{ aboutButton.x, aboutButton.y + aboutButton.height + 8.0f },
				{ 255, 130, 130, 255 });
		}
	}
	else if (activePopup_ == ActivePopup::Lighting)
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

		if (!floorPalette && !modelTriangleValue_.empty())
		{
			const float infoY = gridBounds.y + gridBounds.height + ModelInfoGap;
			const float vertexY = infoY + ModelInfoLineHeight;
			const float valueRight = gridBounds.x + gridBounds.width;
			DrawGuiText("Tris", { gridBounds.x, infoY }, RAYWHITE);
			DrawGuiText("Verts", { gridBounds.x, vertexY }, RAYWHITE);
			DrawGuiText(modelTriangleValue_.c_str(),
				{ valueRight - MeasureGuiText(modelTriangleValue_.c_str()), infoY }, RAYWHITE);
			DrawGuiText(modelVertexValue_.c_str(),
				{ valueRight - MeasureGuiText(modelVertexValue_.c_str()), vertexY }, RAYWHITE);
		}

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
			const Rectangle removeBounds = GetRecentRemoveBounds(itemBounds);
			const bool removeHovered = CheckCollisionPointRec(mousePosition, removeBounds);
			const bool hovered = !removeHovered && CheckCollisionPointRec(mousePosition, itemBounds);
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

			const float crossX = removeBounds.x + removeBounds.width * 0.5f;
			const float crossY = removeBounds.y + removeBounds.height * 0.5f;
			const float crossRadius = std::min(4.0f, removeBounds.width * 0.25f);
			const Color crossColor = removeHovered ? Color{ 255, 130, 130, 255 } : RAYWHITE;
			DrawLineEx({ crossX - crossRadius, crossY - crossRadius },
				{ crossX + crossRadius, crossY + crossRadius }, 2.0f, crossColor);
			DrawLineEx({ crossX - crossRadius, crossY + crossRadius },
				{ crossX + crossRadius, crossY - crossRadius }, 2.0f, crossColor);

			const float textX = itemBounds.x + RecentRemoveWidth + RecentMenuPadding;
			const float textWidth = itemBounds.width - RecentRemoveWidth - 2.0f * RecentMenuPadding;
			if (textWidth <= 0.0f)
			{
				continue;
			}
			const bool clipText = recentFilenameWidth_ > textWidth;
			if (clipText)
			{
				BeginScissorMode(static_cast<int>(textX),
					static_cast<int>(itemBounds.y), static_cast<int>(textWidth),
					static_cast<int>(itemBounds.height));
			}
			DrawGuiText(recentFilenames_[index].c_str(),
				{ textX,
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
	const Rectangle menuButton = GetMenuButtonBounds();
	return { menuButton.x + menuButton.width + ButtonGap, ToolbarVerticalMargin,
		GetButtonWidth(OpenButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetMenuButtonBounds() const
{
	return { SideMargin, ToolbarVerticalMargin, MenuButtonWidth, TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetCachePopupBounds() const
{
	const float height = 2.0f * CachePopupPadding + GUI_FONT_SIZE +
		8.0f + 2.0f * TOOLBAR_BUTTON_HEIGHT + ButtonGap;
	const float contentWidth = std::max({ GetButtonWidth(ClearCacheButtonLabel),
		std::ceil(MeasureGuiText(cacheSizeLabel_.c_str())),
		cacheClearFailed_ ? std::ceil(MeasureGuiText(ClearCacheErrorLabel)) : 0.0f });
	return { SideMargin, ToolbarHeight + 8.0f, contentWidth + 2.0f * CachePopupPadding,
		height + (cacheClearFailed_ ? GUI_FONT_SIZE + 8.0f : 0.0f) };
}

Rectangle ViewerToolbar::GetClearCacheButtonBounds() const
{
	const Rectangle popup = GetCachePopupBounds();
	return { popup.x + CachePopupPadding, popup.y + CachePopupPadding + GUI_FONT_SIZE + 8.0f,
		popup.width - 2.0f * CachePopupPadding, TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetAboutButtonBounds() const
{
	Rectangle bounds = GetClearCacheButtonBounds();
	bounds.y += bounds.height + ButtonGap;
	return bounds;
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
	const float right = GetScreenWidth() - SideMargin;
	const float availableWidth = std::max(0.0f, right - SideMargin);
	const float desiredWidth = std::max(RecentMenuMinWidth,
		std::ceil(recentFilenameWidth_) + RecentRemoveWidth + 2.0f * RecentMenuPadding);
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
		SideMargin - GetButtonWidth(ResetButtonLabel);
	return { buttonX, ToolbarVerticalMargin, GetButtonWidth(ResetButtonLabel), TOOLBAR_BUTTON_HEIGHT };
}

Rectangle ViewerToolbar::GetPaletteBounds(
	const Rectangle& buttonBounds,
	bool includeFloorControl) const
{
	const float modelPaletteHeight = PaletteHeight +
		(modelTriangleValue_.empty() ? 0.0f : 2.0f * ModelInfoLineHeight);
	const float right = GetScreenWidth() - SideMargin;
	return { std::min(buttonBounds.x, right - PaletteWidth), ToolbarHeight + 8.0f, PaletteWidth,
			includeFloorControl ? FloorPaletteHeight : modelPaletteHeight };
}

Rectangle ViewerToolbar::GetPaletteGridBounds(const Rectangle& paletteBounds) const
{
	return { paletteBounds.x + PaletteGridPadding,
			paletteBounds.y + PaletteGridTop,
			ColorGridCellPitch * 7.0f + ColorGridCellSize,
			ColorGridCellPitch * 7.0f + ColorGridCellSize };
}
