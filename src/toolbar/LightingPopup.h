#pragma once

#include "ToolbarPopup.h"

class LightingPopup final : public ToolbarPopup
{
public:
	Rectangle GetBounds() const override;
	PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;
	void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const override;
	void UpdateActive(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;

private:
	Rectangle GetLightingSliderBounds(int row) const;
	Rectangle GetLightingResetButtonBounds() const;

	int draggedLightingSlider_ = -1;
};
