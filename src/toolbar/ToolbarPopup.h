#pragma once

#include "ToolbarUpdate.h"
#include "raylib.h"

template<class ColorValue, class FloatValue>
struct ToolbarAppearance
{
	ColorValue& modelColor;
	ColorValue& floorColor;
	FloatValue& floorOpacity;
	FloatValue& lightingBrightness;
	FloatValue& lightingAmbient;
	FloatValue& lightingAngleOffset;
	FloatValue& lightingElevationOffset;
};

using ToolbarSettings = ToolbarAppearance<Color, float>;
using ToolbarDrawSettings = ToolbarAppearance<const Color, const float>;

enum class PopupClick
{
	KeepOpen,
	Close,
	OpenAbout
};

class ToolbarPopup
{
public:
	virtual ~ToolbarPopup() = default;
	virtual Rectangle GetBounds() const = 0;
	virtual PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) = 0;
	virtual void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const = 0;
	virtual void UpdateActive(Vector2, ToolbarSettings, ToolbarUpdate&) {}
};
