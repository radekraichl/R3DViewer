#include "ViewerApplication.h"

#include "raylib.h"
#include "raygui.h"
#include "raymath.h"

#include <string>

namespace
{
void DrawDuringWindowResize(void* context)
{
    static_cast<ViewerApplication*>(context)->Draw();
}

std::filesystem::path PathFromUtf8(const char* utf8Path)
{
    std::u8string path;
    for (const char character : std::string(utf8Path))
    {
        path.push_back(static_cast<char8_t>(static_cast<unsigned char>(character)));
    }
    return path;
}
}

ViewerApplication::~ViewerApplication()
{
    if (modelColorDirty_)
    {
        settingsStore_.Save(settings_);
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

    modelPath_ = std::string(GetApplicationDirectory()) + "3d_benchy.stl";
    if (!model_.Load(modelPath_))
    {
        return false;
    }
    window_.SetModelTitle(modelPath_);

    if (!lighting_.Initialize())
    {
        return false;
    }
    lighting_.ApplyTo(model_.GetModel());
    camera_.Initialize(model_.GetCenter(), model_.GetSize());
    window_.SetResizeRenderCallback(DrawDuringWindowResize, this);
    return true;
}

bool ViewerApplication::ShouldClose() const
{
    return window_.ShouldClose();
}

void ViewerApplication::OpenModel(const std::filesystem::path& path)
{
    if (model_.Load(path))
    {
        modelPath_ = path;
        lighting_.ApplyTo(model_.GetModel());
        camera_.SetTarget(model_.GetCenter(), model_.GetSize());
        window_.SetModelTitle(modelPath_);
    }
    else
    {
        window_.ShowErrorMessage(
            L"Unable to load this file as a valid STL or 3MF model.");
    }
}

void ViewerApplication::Update()
{
    titleBarTheme_.Update();
    if (IsFileDropped())
    {
        const FilePathList droppedFiles = LoadDroppedFiles();
        if (droppedFiles.count > 0 && droppedFiles.paths != nullptr)
        {
            OpenModel(PathFromUtf8(droppedFiles.paths[0]));
        }
        UnloadDroppedFiles(droppedFiles);
    }

    const ToolbarUpdate toolbarUpdate = toolbar_.Update(settings_.modelColor);
    if (toolbarUpdate.openStlRequested)
    {
        std::filesystem::path selectedPath;
        const StlFileDialogResult dialogResult = stlFileDialog_.Open(
            window_.GetNativeHandle(), modelPath_.parent_path(), selectedPath);
        if (dialogResult == StlFileDialogResult::Failed)
        {
            window_.ShowErrorMessage(L"Unable to open the STL file dialog.");
        }
        else if (dialogResult == StlFileDialogResult::Selected)
        {
            OpenModel(selectedPath);
        }
    }

    if (toolbarUpdate.floorChanged)
    {
        settings_.showFloor = toolbar_.ShouldDrawFloor();
    }
    modelColorDirty_ = modelColorDirty_ || toolbarUpdate.modelColorChanged;
    if (toolbarUpdate.resetViewRequested)
    {
        camera_.ResetView();
    }
    if (toolbarUpdate.floorChanged ||
        toolbarUpdate.modelColorChanged)
    {
        if (settingsStore_.Save(settings_))
        {
            modelColorDirty_ = false;
        }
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
    const Vector3 rotationTarget = model_.GetCenter();
    const Vector3 horizontalAxis = camera_.GetHorizontalRotationAxis();
    const Vector3 verticalAxis = camera_.GetVerticalRotationAxis();
    constexpr float rotationAxisHalfLength = 1.6f;
    DrawLine3D(
        Vector3Subtract(rotationTarget, Vector3Scale(horizontalAxis, rotationAxisHalfLength)),
        Vector3Add(rotationTarget, Vector3Scale(horizontalAxis, rotationAxisHalfLength)),
        {75, 190, 255, 255});
    DrawLine3D(
        Vector3Subtract(rotationTarget, Vector3Scale(verticalAxis, rotationAxisHalfLength)),
        Vector3Add(rotationTarget, Vector3Scale(verticalAxis, rotationAxisHalfLength)),
        {255, 150, 75, 255});
    DrawModel(model_.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, settings_.modelColor);
    EndMode3D();

    toolbar_.Draw();
    EndDrawing();
}
