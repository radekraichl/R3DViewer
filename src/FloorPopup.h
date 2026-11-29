#pragma once

#include "ToolbarPopup.h"

class FloorPopup final : public ToolbarPopup
{
public:
	Rectangle GetBounds() const override;
	PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;
	void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const override;
	void UpdateOpacity(Vector2 mousePosition, float& floorOpacity, ToolbarUpdate& update);
	bool ToggleVisibilityAt(Vector2 mousePosition);
	void SetShowFloor(bool showFloor);
	void SetFloorControlEnabled(bool enabled);
	bool ShouldDrawFloor() const;

private:
	Rectangle GetFloorOpacitySliderBounds() const;
	Rectangle GetFloorControlBounds() const;
	Rectangle GetFloorSwitchBounds() const;

	bool showFloor_ = true;
	bool floorControlEnabled_ = true;
	bool draggingFloorOpacity_ = false;
};
