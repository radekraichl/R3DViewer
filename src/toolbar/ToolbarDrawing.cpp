#pragma push_macro("_CRT_SECURE_NO_WARNINGS")
#define _CRT_SECURE_NO_WARNINGS
#include "ToolbarDrawing.h"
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

#include "../app/Config.h"

#include <algorithm>
#include <cmath>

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
	bool active)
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
