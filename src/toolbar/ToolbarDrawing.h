#pragma once

#include "raylib.h"

float MeasureGuiText(const char* text);
float GetButtonWidth(const char* label);
void DrawGuiText(const char* text, Vector2 position, Color color);
void DrawPopupRectangle(Rectangle bounds, Color color);
void DrawButton(Rectangle bounds, const char* text, bool hovered, bool enabled, bool active = false);
