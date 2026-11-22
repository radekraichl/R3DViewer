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
constexpr float ToolbarLeftMargin = 16.0f;
constexpr float ToolbarRightMargin = 16.0f;
constexpr float ButtonGap = 6.0f;
constexpr float ResetButtonWidth = 116.0f;
constexpr float ToolbarButtonHeight = 36.0f;
constexpr float FloorControlHeight = 24.0f;
constexpr float FloorSwitchWidth = 44.0f;
constexpr float FloorSwitchHeight = 22.0f;
constexpr float PaletteWidth = 162.0f;
constexpr float PaletteHeight = 166.0f;
constexpr float FloorPaletteHeight = 194.0f;
constexpr float PaletteGridPadding = 10.0f;
constexpr float PaletteGridTop = 12.0f;
constexpr float FloorControlGap = 8.0f;
constexpr float NavigationButtonWidth = 44.0f;
constexpr float OpenButtonWidth = 72.0f;
constexpr float ColorButtonWidth = 72.0f;
constexpr float ColorGridCellSize = 16.0f;
constexpr float ColorGridCellGap = 2.0f;
constexpr float ColorGridCellPitch = ColorGridCellSize + ColorGridCellGap;
constexpr float PaletteHues[8] = {0.0f, 30.0f, 60.0f, 120.0f,
                                  180.0f, 210.0f, 240.0f, 280.0f};

Color GetPaletteColor(int row, int column)
{
    if (row == 0 && column == 0)
    {
        return {220, 220, 220, 255};
    }

    const float saturation = column == 0
        ? 0.08f
        : 0.08f + static_cast<float>(column) * (0.92f / 7.0f);
    Color color = ColorFromHSV(PaletteHues[row], saturation, 1.0f);
    color.a = 255;
    return color;
}

void DrawButton(
    const Rectangle bounds,
    const char* text,
    bool hovered,
    bool enabled,
    bool active = false)
{
    const Color buttonColor = !enabled ? Color{55, 58, 64, 255}
        : active ? Color{35, 83, 153, 255}
        : hovered ? Color{47, 111, 190, 255}
                  : Color{39, 93, 166, 255};
    DrawRectangleRounded(bounds, 0.18f, 8, buttonColor);
    const int fontSize = 13;
    const Color textColor = enabled ? RAYWHITE : Color{150, 152, 156, 255};
    DrawText(text,
             static_cast<int>(bounds.x +
                 (bounds.width - MeasureText(text, fontSize)) * 0.5f),
             static_cast<int>(bounds.y + (bounds.height - fontSize) * 0.5f),
             fontSize, textColor);
}
}

ToolbarUpdate ViewerToolbar::Update(Color& modelColor, Color& floorColor)
{
    ToolbarUpdate update;
    const Vector2 mousePosition = GetMousePosition();

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (hasPreviousModel_ &&
            CheckCollisionPointRec(mousePosition, GetPreviousModelButtonBounds()))
        {
            update.previousModelRequested = true;
            activePalette_ = ActivePalette::None;
        }
        else if (hasNextModel_ &&
                 CheckCollisionPointRec(mousePosition, GetNextModelButtonBounds()))
        {
            update.nextModelRequested = true;
            activePalette_ = ActivePalette::None;
        }
        else if (CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()))
        {
            update.openModelRequested = true;
            activePalette_ = ActivePalette::None;
        }
        else if (CheckCollisionPointRec(mousePosition, GetModelColorButtonBounds()))
        {
            activePalette_ = activePalette_ == ActivePalette::Model
                ? ActivePalette::None
                : ActivePalette::Model;
        }
        else if (CheckCollisionPointRec(mousePosition, GetFloorColorButtonBounds()))
        {
            activePalette_ = activePalette_ == ActivePalette::Floor
                ? ActivePalette::None
                : ActivePalette::Floor;
        }
        else if (activePalette_ != ActivePalette::None)
        {
            const Rectangle buttonBounds = activePalette_ == ActivePalette::Model
                ? GetModelColorButtonBounds()
                : GetFloorColorButtonBounds();
            const Rectangle paletteBounds = GetPaletteBounds(
                buttonBounds, activePalette_ == ActivePalette::Floor);
            const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
            if (CheckCollisionPointRec(mousePosition, gridBounds))
            {
                const int column = std::clamp(
                    static_cast<int>((mousePosition.x - gridBounds.x) / ColorGridCellPitch),
                    0, 7);
                const int row = std::clamp(
                    static_cast<int>((mousePosition.y - gridBounds.y) / ColorGridCellPitch),
                    0, 7);
                Color& selectedColor = activePalette_ == ActivePalette::Model
                    ? modelColor
                    : floorColor;
                const Color previousColor = selectedColor;
                selectedColor = GetPaletteColor(row, column);
                const bool changed = previousColor.r != selectedColor.r ||
                    previousColor.g != selectedColor.g ||
                    previousColor.b != selectedColor.b ||
                    previousColor.a != selectedColor.a;
                update.modelColorChanged =
                    activePalette_ == ActivePalette::Model && changed;
                update.floorColorChanged =
                    activePalette_ == ActivePalette::Floor && changed;
            }
            else if (!CheckCollisionPointRec(mousePosition, paletteBounds))
            {
                activePalette_ = ActivePalette::None;
            }
        }

        if (activePalette_ == ActivePalette::Floor &&
            floorControlEnabled_ &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            CheckCollisionPointRec(mousePosition, GetFloorControlBounds()))
        {
            showFloor_ = !showFloor_;
            update.floorChanged = true;
        }
        else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                 CheckCollisionPointRec(mousePosition, GetResetButtonBounds()))
        {
            update.resetViewRequested = true;
        }
    }

    update.pointerOverToolbar = CheckCollisionPointRec(mousePosition, GetBounds());
    if (activePalette_ != ActivePalette::None)
    {
        const Rectangle buttonBounds = activePalette_ == ActivePalette::Model
            ? GetModelColorButtonBounds()
            : GetFloorColorButtonBounds();
        const bool floorPalette = activePalette_ == ActivePalette::Floor;
        update.pointerOverToolbar = update.pointerOverToolbar ||
            CheckCollisionPointRec(
                mousePosition, GetPaletteBounds(buttonBounds, floorPalette));
    }
    return update;
}

void ViewerToolbar::SetShowFloor(bool showFloor)
{
    showFloor_ = showFloor;
}

void ViewerToolbar::SetFloorControlEnabled(bool enabled)
{
    floorControlEnabled_ = enabled;
}

void ViewerToolbar::SetModelNavigationState(
    bool hasPreviousModel,
    bool hasNextModel)
{
    hasPreviousModel_ = hasPreviousModel;
    hasNextModel_ = hasNextModel;
}

void ViewerToolbar::Draw(const Color& modelColor, const Color& floorColor) const
{
    const Vector2 mousePosition = GetMousePosition();
    DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
                  {34, 37, 44, 255});
    DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
             static_cast<int>(ToolbarHeight) - 1, {65, 69, 76, 255});

    DrawButton(GetPreviousModelButtonBounds(), "Prev",
        CheckCollisionPointRec(mousePosition, GetPreviousModelButtonBounds()),
        hasPreviousModel_);
    DrawButton(GetNextModelButtonBounds(), "Next",
        CheckCollisionPointRec(mousePosition, GetNextModelButtonBounds()),
        hasNextModel_);
    DrawButton(GetOpenButtonBounds(), "Open",
        CheckCollisionPointRec(mousePosition, GetOpenButtonBounds()), true);
    DrawButton(GetModelColorButtonBounds(), "Model",
        CheckCollisionPointRec(mousePosition, GetModelColorButtonBounds()), true,
        activePalette_ == ActivePalette::Model);
    DrawButton(GetFloorColorButtonBounds(), "Floor",
        CheckCollisionPointRec(mousePosition, GetFloorColorButtonBounds()), true,
        activePalette_ == ActivePalette::Floor);

    const Rectangle resetButtonBounds = GetResetButtonBounds();
    const bool resetHovered = CheckCollisionPointRec(mousePosition, resetButtonBounds);
    const bool resetPressed = resetHovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const Color resetColor = resetPressed ? Color{35, 83, 153, 255}
        : resetHovered ? Color{47, 111, 190, 255}
                       : Color{39, 93, 166, 255};
    DrawRectangleRounded(resetButtonBounds, 0.18f, 8, resetColor);
    const char* resetText = "Reset view";
    constexpr int resetTextSize = 14;
    DrawText(resetText,
             static_cast<int>(resetButtonBounds.x +
                 (resetButtonBounds.width - MeasureText(resetText, resetTextSize)) * 0.5f),
             static_cast<int>(resetButtonBounds.y +
                 (resetButtonBounds.height - resetTextSize) * 0.5f),
             resetTextSize, RAYWHITE);

    if (activePalette_ != ActivePalette::None)
    {
        const Rectangle buttonBounds = activePalette_ == ActivePalette::Model
            ? GetModelColorButtonBounds()
            : GetFloorColorButtonBounds();
        const bool floorPalette = activePalette_ == ActivePalette::Floor;
        const Rectangle paletteBounds = GetPaletteBounds(buttonBounds, floorPalette);
        const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
        const Color selectedColor = activePalette_ == ActivePalette::Model
            ? modelColor
            : floorColor;
        DrawRectangleRounded(paletteBounds, 0.05f, 8, {34, 37, 44, 255});
        for (int row = 0; row < 8; ++row)
        {
            for (int column = 0; column < 8; ++column)
            {
                const Color cellColor = GetPaletteColor(row, column);
                const Rectangle cellBounds = {
                    gridBounds.x + column * ColorGridCellPitch,
                    gridBounds.y + row * ColorGridCellPitch,
                    ColorGridCellSize,
                    ColorGridCellSize};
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
        DrawRectangleLinesEx(gridBounds, 1.0f, {65, 69, 76, 255});

        if (floorPalette)
        {
            const Rectangle floorControlBounds = GetFloorControlBounds();
            GuiLabel({floorControlBounds.x + 4.0f, floorControlBounds.y,
                      90.0f, floorControlBounds.height}, "Show floor");
            const Rectangle floorSwitchBounds = GetFloorSwitchBounds();
            DrawRectangleRounded(floorSwitchBounds, 1.0f, 8,
                floorControlEnabled_
                    ? (showFloor_ ? Color{52, 126, 210, 255}
                                  : Color{90, 95, 105, 255})
                    : Color{75, 80, 88, 255});
            const float knobCenterX = showFloor_
                ? floorSwitchBounds.x + floorSwitchBounds.width -
                    floorSwitchBounds.height * 0.5f
                : floorSwitchBounds.x + floorSwitchBounds.height * 0.5f;
            DrawCircleV(
                {knobCenterX, floorSwitchBounds.y + floorSwitchBounds.height * 0.5f},
                floorSwitchBounds.height * 0.42f,
                floorControlEnabled_ ? RAYWHITE : Color{190, 192, 196, 255});
        }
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

Rectangle ViewerToolbar::GetPreviousModelButtonBounds() const
{
    return {ToolbarLeftMargin, ToolbarVerticalMargin,
            NavigationButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetNextModelButtonBounds() const
{
    const Rectangle previousBounds = GetPreviousModelButtonBounds();
    return {previousBounds.x + previousBounds.width + ButtonGap,
            ToolbarVerticalMargin, NavigationButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetOpenButtonBounds() const
{
    const Rectangle nextBounds = GetNextModelButtonBounds();
    return {nextBounds.x + nextBounds.width + ButtonGap,
            ToolbarVerticalMargin, OpenButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetModelColorButtonBounds() const
{
    const Rectangle openBounds = GetOpenButtonBounds();
    return {openBounds.x + openBounds.width + ButtonGap,
            ToolbarVerticalMargin, ColorButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetFloorColorButtonBounds() const
{
    const Rectangle modelBounds = GetModelColorButtonBounds();
    return {modelBounds.x + modelBounds.width + ButtonGap,
            ToolbarVerticalMargin, ColorButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetFloorControlBounds() const
{
    const Rectangle paletteBounds = GetPaletteBounds(
        GetFloorColorButtonBounds(), true);
    const Rectangle gridBounds = GetPaletteGridBounds(paletteBounds);
    return {gridBounds.x, gridBounds.y + gridBounds.height + FloorControlGap,
            gridBounds.width, FloorControlHeight};
}

Rectangle ViewerToolbar::GetFloorSwitchBounds() const
{
    const Rectangle floorControlBounds = GetFloorControlBounds();
    return {floorControlBounds.x + floorControlBounds.width - FloorSwitchWidth,
            floorControlBounds.y + (floorControlBounds.height - FloorSwitchHeight) * 0.5f,
            FloorSwitchWidth, FloorSwitchHeight};
}

Rectangle ViewerToolbar::GetResetButtonBounds() const
{
    const float buttonX = static_cast<float>(GetScreenWidth()) -
        ToolbarRightMargin - ResetButtonWidth;
    return {buttonX, ToolbarVerticalMargin, ResetButtonWidth, ToolbarButtonHeight};
}

Rectangle ViewerToolbar::GetPaletteBounds(
    const Rectangle& buttonBounds,
    bool includeFloorControl) const
{
    return {buttonBounds.x, ToolbarHeight + 8.0f, PaletteWidth,
            includeFloorControl ? FloorPaletteHeight : PaletteHeight};
}

Rectangle ViewerToolbar::GetPaletteGridBounds(const Rectangle& paletteBounds) const
{
    return {paletteBounds.x + PaletteGridPadding,
            paletteBounds.y + PaletteGridTop,
            ColorGridCellPitch * 7.0f + ColorGridCellSize,
            ColorGridCellPitch * 7.0f + ColorGridCellSize};
}
