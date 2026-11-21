#include "ViewerApplication.h"

#include "raylib.h"
#include "raygui.h"

#include <string>

namespace
{
void DrawDuringWindowResize(void* context)
{
    static_cast<ViewerApplication*>(context)->Draw();
}
}

bool ViewerApplication::Initialize()
{
    if (!window_.Initialize())
    {
        return false;
    }

    GuiSetStyle(DEFAULT, TEXT_SIZE, 16);
    titleBarTheme_.Initialize();
    settings_ = settingsStore_.Load();
    toolbar_.SetShowFloor(settings_.showFloor);

    const std::string modelPath = std::string(GetApplicationDirectory()) + "3d_benchy.stl";
    if (!model_.Load(modelPath.c_str()))
    {
        return false;
    }

    if (!lighting_.Initialize())
    {
        return false;
    }
    lighting_.ApplyTo(model_.GetModel());
    camera_.Initialize(model_.GetHeight());
    window_.SetResizeRenderCallback(DrawDuringWindowResize, this);
    return true;
}

bool ViewerApplication::ShouldClose() const
{
    return window_.ShouldClose();
}

void ViewerApplication::Update()
{
    titleBarTheme_.Update();
    const ToolbarUpdate toolbarUpdate = toolbar_.Update();
    if (toolbarUpdate.floorChanged)
    {
        settings_.showFloor = toolbar_.ShouldDrawFloor();
        settingsStore_.Save(settings_);
    }
    if (toolbarUpdate.resetViewRequested)
    {
        camera_.ResetView();
    }
    camera_.Update(toolbarUpdate.pointerOverToolbar);
    lighting_.SetCameraPosition(camera_.GetCamera().position);
}

void ViewerApplication::Draw() const
{
    BeginDrawing();
    ClearBackground({28, 30, 36, 255});

    BeginMode3D(camera_.GetCamera());
    if (toolbar_.ShouldDrawFloor())
    {
        DrawGrid(10, 0.25f);
        DrawCircle3D({0.0f, 0.006f, 0.0f}, 0.82f, {1.0f, 0.0f, 0.0f}, 90.0f,
                     {8, 10, 14, 52});
        DrawCircle3D({0.0f, 0.008f, 0.0f}, 0.58f, {1.0f, 0.0f, 0.0f}, 90.0f,
                     {8, 10, 14, 36});
    }
    DrawModel(model_.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, {255, 238, 210, 255});
    EndMode3D();

    toolbar_.Draw();
    EndDrawing();
}
