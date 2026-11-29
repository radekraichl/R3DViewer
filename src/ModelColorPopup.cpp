#include "ModelColorPopup.h"
#include "ToolbarPalette.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <format>

namespace
{
	constexpr float PaletteHeight = 166.0f;
	constexpr float ModelInfoGap = 8.0f;
	constexpr float ModelInfoLineHeight = GUI_FONT_SIZE + ModelInfoGap;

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
}

Rectangle ModelColorPopup::GetBounds() const
{
	return ToolbarPalette::GetBounds(ToolbarLayout::GetModelColorButtonBounds(),
		PaletteHeight + (modelTriangleValue_.empty() ? 0.0f : 2.0f * ModelInfoLineHeight));
}

PopupClick ModelColorPopup::HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update)
{
	const Rectangle paletteBounds = GetBounds();
	const Rectangle gridBounds = ToolbarPalette::GetGridBounds(paletteBounds);
	if (CheckCollisionPointRec(mousePosition, gridBounds))
	{
		update.modelColorChanged = ToolbarPalette::SelectColor(mousePosition, gridBounds, settings.modelColor);
		return PopupClick::KeepOpen;
	}
	return CheckCollisionPointRec(mousePosition, paletteBounds) ? PopupClick::KeepOpen : PopupClick::Close;
}

void ModelColorPopup::Draw(Vector2, ToolbarDrawSettings settings) const
{
	ToolbarPalette::Draw(GetBounds(), settings.modelColor);
	const Rectangle gridBounds = ToolbarPalette::GetGridBounds(GetBounds());
	if (!modelTriangleValue_.empty())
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
}

void ModelColorPopup::SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount)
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
