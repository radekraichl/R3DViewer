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
constexpr float OpenButtonWidth = 112.0f;
constexpr float ColorButtonWidth = 116.0f;
constexpr float ColorGridCellSize = 16.0f;
constexpr float ColorGridCellGap = 2.0f;
constexpr float ColorGridCellPitch =
    ColorGridCellSize + ColorGridCellGap;

Color GetPaletteColor(int row, int column)
{
    if (row == 0 && column == 0)
    {
        return {220, 220, 220, 255};
    }

    const float hue = static_cast<float>(row) * 45.0f;
    const float saturation =
        column == 0 ? 0.08f : 0.08f + static_cast<float>(column) * 0.13142857f;
    Color color = ColorFromHSV(hue, std::clamp(saturation, 0.08f, 1.0f), 1.0f);
    color.a = 255;
    return color;
}
constexpr float ToolbarControlsWidth =
    FloorControlWidth + ToolbarControlGap + ResetButtonWidth;

float GetToolbarControlsStartX()
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    return std::max(0.0f, screenWidth - ToolbarRightMargin - ToolbarControlsWidth);
}
}

ToolbarUpdate ViewerToolbar::Update(Color& modelColor)
{
    const Vector2 mousePosition = GetMousePosition();
    bool floorChanged = false;
    bool resetViewRequested = false;
    bool openStlRequested = false;
    bool modelColorChanged = false;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()))
        {
            openStlRequested = true;
            colorPaletteOpen_ = false;
        }
        else if (CheckCollisionPointRec(mousePosition, GetColorButtonBounds()))
        {
            colorPaletteOpen_ = !colorPaletteOpen_;
        }
        else if (colorPaletteOpen_)
        {
            const Rectangle grid = GetColorGridBounds();
            if (CheckCollisionPointRec(mousePosition, grid))
            {
                const Color previousColor = modelColor;
                const int column = std::clamp(
                    static_cast<int>((mousePosition.x - grid.x) / ColorGridCellPitch),
                    0, 7);
                const int row = std::clamp(
                    static_cast<int>((mousePosition.y - grid.y) / ColorGridCellPitch),
                    0, 7);
                modelColor = GetPaletteColor(row, column);
                modelColorChanged = previousColor.r != modelColor.r ||
                    previousColor.g != modelColor.g ||
                    previousColor.b != modelColor.b ||
                    previousColor.a != modelColor.a;
            }
            else
            {
                colorPaletteOpen_ = false;
            }
        }
    }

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
    const bool overToolbar = CheckCollisionPointRec(mousePosition, GetBounds()) ||
        (colorPaletteOpen_ &&
         CheckCollisionPointRec(mousePosition, GetColorPaletteBounds()));
    return {overToolbar, floorChanged, resetViewRequested, openStlRequested,
            modelColorChanged};
}

void ViewerToolbar::SetShowFloor(bool showFloor)
{
    showFloor_ = showFloor;
}

void ViewerToolbar::Draw() const
{
    const Rectangle openButtonBounds = GetOpenButtonBounds();
    const Rectangle colorButtonBounds = GetColorButtonBounds();
    const Rectangle floorSwitchBounds = GetFloorSwitchBounds();
    const Rectangle resetButtonBounds = GetResetButtonBounds();
    const Vector2 mousePosition = GetMousePosition();
    const bool openHovered = CheckCollisionPointRec(mousePosition, openButtonBounds);
    const bool colorHovered = CheckCollisionPointRec(mousePosition, colorButtonBounds);
    const bool resetHovered = CheckCollisionPointRec(mousePosition, resetButtonBounds);
    const bool resetPressed = resetHovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
                  {34, 37, 44, 255});
    DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
             static_cast<int>(ToolbarHeight) - 1, {65, 69, 76, 255});

    DrawRectangleRounded(openButtonBounds, 0.18f, 8,
                         openHovered ? Color{47, 111, 190, 255}
                                     : Color{39, 93, 166, 255});
    DrawText("Open STL",
             static_cast<int>(openButtonBounds.x +
                 (openButtonBounds.width - MeasureText("Open STL", 14)) * 0.5f),
             static_cast<int>(openButtonBounds.y +
                 (openButtonBounds.height - 14) * 0.5f),
             14, RAYWHITE);

    DrawRectangleRounded(colorButtonBounds, 0.18f, 8,
                         colorHovered ? Color{47, 111, 190, 255}
                                      : Color{39, 93, 166, 255});
    DrawText("Color",
             static_cast<int>(colorButtonBounds.x +
                 (colorButtonBounds.width - MeasureText("Color", 14)) * 0.5f),
             static_cast<int>(colorButtonBounds.y +
                 (colorButtonBounds.height - 14) * 0.5f),
             14, RAYWHITE);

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

    if (colorPaletteOpen_)
    {
        const Rectangle palette = GetColorPaletteBounds();
        const Rectangle grid = GetColorGridBounds();
        DrawRectangleRounded(palette, 0.05f, 8, {34, 37, 44, 255});
        for (int row = 0; row < 8; ++row)
        {
            for (int column = 0; column < 8; ++column)
            {
                const Color cellColor = GetPaletteColor(row, column);
                DrawRectangle(
                    static_cast<int>(grid.x + column * ColorGridCellPitch),
                    static_cast<int>(grid.y + row * ColorGridCellPitch),
                    static_cast<int>(ColorGridCellSize),
                    static_cast<int>(ColorGridCellSize),
                    cellColor);
            }
        }
        DrawRectangleLinesEx(grid, 1.0f, {65, 69, 76, 255});
    }
}

bool ViewerToolbar::ShouldDrawFloor() const
{
    return showFloor_;
}

Rectangle ViewerToolbar::GetBounds() const
{
    return {0.0f, 0.0f, static_cast<float>(GetScreenWidth()), ToolbarHeight};
}

Rectangle ViewerToolbar::GetOpenButtonBounds() const
{
    return {ToolbarRightMargin, ToolbarVerticalMargin,
            OpenButtonWidth, ResetButtonHeight};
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

Rectangle ViewerToolbar::GetColorButtonBounds() const
{
    return {GetOpenButtonBounds().x + OpenButtonWidth + ToolbarControlGap,
            ToolbarVerticalMargin, ColorButtonWidth, ResetButtonHeight};
}

Rectangle ViewerToolbar::GetColorPaletteBounds() const
{
    const Rectangle button = GetColorButtonBounds();
    return {button.x, ToolbarHeight + 8.0f, 162.0f, 166.0f};
}

Rectangle ViewerToolbar::GetColorGridBounds() const
{
    const Rectangle palette = GetColorPaletteBounds();
    return {palette.x + 10.0f, palette.y + 12.0f,
            ColorGridCellPitch * 7.0f + ColorGridCellSize,
            ColorGridCellPitch * 7.0f + ColorGridCellSize};
}
