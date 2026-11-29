#pragma once

#include "raylib.h"

namespace ToolbarPalette
{
	Rectangle GetBounds(Rectangle buttonBounds, float height);
	Rectangle GetGridBounds(Rectangle paletteBounds);
	bool SelectColor(Vector2 mousePosition, Rectangle gridBounds, Color& color);
	void Draw(Rectangle paletteBounds, Color selectedColor);
}
