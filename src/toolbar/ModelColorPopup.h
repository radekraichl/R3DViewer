#pragma once

#include "ToolbarPopup.h"

#include <cstddef>
#include <string>

class ModelColorPopup final : public ToolbarPopup
{
public:
	Rectangle GetBounds() const override;
	PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;
	void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const override;
	void SetModelMeshCounts(std::size_t triangleCount, std::size_t vertexCount);

private:
	std::string modelTriangleValue_;
	std::string modelVertexValue_;
};
