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

#include <algorithm>

namespace
{
constexpr float ToolbarHeight = 52.0f;
constexpr float ToolbarVerticalMargin = 8.0f;
constexpr float ToolbarRightMargin = 16.0f;
constexpr float ToolbarControlGap = 12.0f;
constexpr float FloorControlWidth = 144.0f;
constexpr float ResetButtonWidth = 116.0f;
constexpr float ResetButtonHeight = ToolbarHeight - ToolbarVerticalMargin * 2.0f;
constexpr float FloorSwitchWidth = 44.0f;
constexpr float FloorSwitchHeight = 22.0f;
constexpr float ToolbarControlsWidth =
    FloorControlWidth + ToolbarControlGap + ResetButtonWidth;

float GetToolbarControlsStartX()
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    return std::max(0.0f, screenWidth - ToolbarRightMargin - ToolbarControlsWidth);
}
}

ToolbarUpdate ViewerToolbar::Update()
{
    const Vector2 mousePosition = GetMousePosition();
    bool floorChanged = false;
    bool resetViewRequested = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mousePosition, GetFloorControlBounds()))
    {
        showFloor_ = !showFloor_;
        floorChanged = true;
    }
    else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
             CheckCollisionPointRec(mousePosition, GetResetButtonBounds()))
    {
        resetViewRequested = true;
    }
    return {CheckCollisionPointRec(mousePosition, GetBounds()), floorChanged,
            resetViewRequested};
}

void ViewerToolbar::SetShowFloor(bool showFloor)
{
    showFloor_ = showFloor;
}

void ViewerToolbar::Draw() const
{
    const Rectangle floorSwitchBounds = GetFloorSwitchBounds();
    const Rectangle resetButtonBounds = GetResetButtonBounds();
    const Vector2 mousePosition = GetMousePosition();
    const bool resetHovered = CheckCollisionPointRec(mousePosition, resetButtonBounds);
    const bool resetPressed = resetHovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
                  {34, 37, 44, 255});
    DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
             static_cast<int>(ToolbarHeight) - 1, {65, 69, 76, 255});
    const Rectangle floorControlBounds = GetFloorControlBounds();
    GuiLabel({floorControlBounds.x + 4.0f, 12.0f, 88.0f, 28.0f}, "Show floor");
    DrawRectangleRounded(floorSwitchBounds, 1.0f, 8,
                         showFloor_ ? Color{52, 126, 210, 255} : Color{90, 95, 105, 255});
    const float knobCenterX = showFloor_
        ? floorSwitchBounds.x + floorSwitchBounds.width - floorSwitchBounds.height * 0.5f
        : floorSwitchBounds.x + floorSwitchBounds.height * 0.5f;
    DrawCircleV({knobCenterX, floorSwitchBounds.y + floorSwitchBounds.height * 0.5f},
                floorSwitchBounds.height * 0.42f, RAYWHITE);

    const Color buttonColor = resetPressed ? Color{35, 83, 153, 255}
        : resetHovered ? Color{47, 111, 190, 255} : Color{39, 93, 166, 255};
    DrawRectangleRounded(resetButtonBounds, 0.18f, 8, buttonColor);
    const char* buttonText = "Reset view";
    const int textSize = 14;
    DrawText(buttonText,
             static_cast<int>(resetButtonBounds.x +
                 (resetButtonBounds.width - MeasureText(buttonText, textSize)) * 0.5f),
             static_cast<int>(resetButtonBounds.y +
                 (resetButtonBounds.height - textSize) * 0.5f),
             textSize, RAYWHITE);
}

bool ViewerToolbar::ShouldDrawFloor() const
{
    return showFloor_;
}

Rectangle ViewerToolbar::GetBounds() const
{
    return {0.0f, 0.0f, static_cast<float>(GetScreenWidth()), ToolbarHeight};
}

Rectangle ViewerToolbar::GetFloorControlBounds() const
{
    return {GetToolbarControlsStartX(), ToolbarVerticalMargin,
            FloorControlWidth, ResetButtonHeight};
}

Rectangle ViewerToolbar::GetFloorSwitchBounds() const
{
    const Rectangle floorControlBounds = GetFloorControlBounds();
    return {floorControlBounds.x + floorControlBounds.width - FloorSwitchWidth,
            (ToolbarHeight - FloorSwitchHeight) * 0.5f,
            FloorSwitchWidth, FloorSwitchHeight};
}

Rectangle ViewerToolbar::GetResetButtonBounds() const
{
    const float buttonX = GetToolbarControlsStartX() + FloorControlWidth + ToolbarControlGap;
    return {buttonX, ToolbarVerticalMargin, ResetButtonWidth, ResetButtonHeight};
}
