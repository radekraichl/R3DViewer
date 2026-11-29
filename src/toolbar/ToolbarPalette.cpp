#include "ToolbarPalette.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float PaletteWidth = 162.0f;
	constexpr float PaletteGridPadding = 10.0f;
	constexpr float PaletteGridTop = 12.0f;
	constexpr float ColorGridCellSize = 16.0f;
	constexpr float ColorGridCellGap = 2.0f;
	constexpr float ColorGridCellPitch = ColorGridCellSize + ColorGridCellGap;
	constexpr float MinSaturation = 0.08f;
	constexpr float MaxSaturation = MinSaturation + 4.0f * (0.92f / 7.0f);
	constexpr float PaletteHues[8] = { 0.0f, 30.0f, 60.0f, 120.0f,
									  180.0f, 210.0f, 240.0f, 280.0f };

	Color GetPaletteColor(int row, int column)
	{
		if (row == 0 && column == 0)
		{
			return { 220, 220, 220, 255 };
		}

		const float saturation = std::lerp(MinSaturation, MaxSaturation,
			static_cast<float>(column) / 7.0f);
		Color color = ColorFromHSV(PaletteHues[row], saturation, 1.0f);
		color.a = 255;
		return color;
	}
}

Rectangle ToolbarPalette::GetBounds(Rectangle buttonBounds, float height)
{
	const float right = GetScreenWidth() - ToolbarLayout::SideMargin;
	return { std::min(buttonBounds.x, right - PaletteWidth), ToolbarLayout::ToolbarHeight + 8.0f,
		PaletteWidth, height };
}

Rectangle ToolbarPalette::GetGridBounds(Rectangle paletteBounds)
{
	return { paletteBounds.x + PaletteGridPadding,
			paletteBounds.y + PaletteGridTop,
			ColorGridCellPitch * 7.0f + ColorGridCellSize,
			ColorGridCellPitch * 7.0f + ColorGridCellSize };
}

bool ToolbarPalette::SelectColor(Vector2 mousePosition, Rectangle gridBounds, Color& color)
{
	const int column = std::clamp(
		static_cast<int>((mousePosition.x - gridBounds.x) / ColorGridCellPitch),
		0, 7);
	const int row = std::clamp(
		static_cast<int>((mousePosition.y - gridBounds.y) / ColorGridCellPitch),
		0, 7);
	const Color previousColor = color;
	color = GetPaletteColor(row, column);
	return previousColor.r != color.r || previousColor.g != color.g ||
		previousColor.b != color.b || previousColor.a != color.a;
}

void ToolbarPalette::Draw(Rectangle paletteBounds, Color selectedColor)
{
	const Rectangle gridBounds = GetGridBounds(paletteBounds);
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
}
