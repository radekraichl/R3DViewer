#include "ViewerApplication.h"

#include "raylib.h"
#include "raygui.h"

#include <algorithm>
#include <cwctype>
#include <string>
#include <string_view>
#include <system_error>

namespace
{
void DrawDuringWindowResize(void* context)
{
    static_cast<ViewerApplication*>(context)->Draw();
}

std::filesystem::path PathFromUtf8(std::string_view utf8Path)
{
    std::u8string path;
    for (const char character : utf8Path)
    {
        path.push_back(static_cast<char8_t>(static_cast<unsigned char>(character)));
    }
    return path;
}

std::string PathToUtf8(const std::filesystem::path& path)
{
    const std::u8string utf8Path = path.u8string();
    return {reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size()};
}

std::wstring Lowercase(std::wstring value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](wchar_t character)
        {
            return static_cast<wchar_t>(std::towlower(character));
        });
    return value;
}

bool IsSupportedModelFile(const std::filesystem::path& path)
{
    const std::wstring extension = Lowercase(path.extension().wstring());
    return extension == L".stl" || extension == L".3mf" ||
           extension == L".step" || extension == L".stp";
}

void DrawFloorGrid(const Color& color)
{
    constexpr int GridSlices = 10;
    constexpr float GridSpacing = 0.25f;
    constexpr int HalfSlices = GridSlices / 2;
    constexpr float GridExtent = HalfSlices * GridSpacing;

    for (int slice = -HalfSlices; slice <= HalfSlices; ++slice)
    {
        const float offset = slice * GridSpacing;
        DrawLine3D({offset, 0.0f, -GridExtent},
                   {offset, 0.0f, GridExtent}, color);
        DrawLine3D({-GridExtent, 0.0f, offset},
                   {GridExtent, 0.0f, offset}, color);
    }
}
}

ViewerApplication::~ViewerApplication()
{
    if (settingsDirty_)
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
    modelPath_ = std::string(GetApplicationDirectory()) + "3d_benchy.stl";

    if (!settings_.lastModelPath.empty())
    {
        const std::filesystem::path lastModelPath =
            PathFromUtf8(settings_.lastModelPath);
        if (lastModelPath.lexically_normal() != modelPath_.lexically_normal())
        {
            std::error_code error;
            if (std::filesystem::is_regular_file(lastModelPath, error))
            {
                if (model_.Load(lastModelPath))
                {
                    modelPath_ = lastModelPath;
                    modelLoaded_ = true;
                }
                else
                {
                    TraceLog(LOG_WARNING, "Unable to load the last opened model");
                }
            }
            else if (error)
            {
                TraceLog(LOG_WARNING, "Unable to check the last opened model path");
            }
        }
    }
    if (!modelLoaded_ && model_.Load(modelPath_))
    {
        modelLoaded_ = true;
    }
    if (modelLoaded_)
    {
        RefreshModelFiles();
        window_.SetModelTitle(modelPath_);
        RememberCurrentModel();
    }
    else
    {
        TraceLog(LOG_WARNING, "No model found; starting with the floor only");
        window_.SetModelTitle({});
        toolbar_.SetModelNavigationState(false, false);
    }
    toolbar_.SetShowFloor(modelLoaded_ ? settings_.showFloor : true);
    toolbar_.SetFloorControlEnabled(modelLoaded_);

    if (!lighting_.Initialize())
    {
        return false;
    }
    if (modelLoaded_)
    {
        lighting_.ApplyTo(model_.GetModel());
        camera_.Initialize(model_.GetCenter(), model_.GetSize());
    }
    else
    {
        camera_.Initialize({0.0f, 0.0f, 0.0f}, 1.0f);
    }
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
        modelLoaded_ = true;
        lighting_.ApplyTo(model_.GetModel());
        camera_.SetTarget(model_.GetCenter(), model_.GetSize());
        window_.SetModelTitle(modelPath_);
        toolbar_.SetFloorControlEnabled(true);
        toolbar_.SetShowFloor(settings_.showFloor);
        RefreshModelFiles();
        RememberCurrentModel();
    }
    else
    {
        window_.ShowErrorMessage(
            L"Unable to load this file as a valid STL, 3MF or STEP model.");
    }
}

void ViewerApplication::RememberCurrentModel()
{
    std::error_code error;
    const std::filesystem::path absolutePath =
        std::filesystem::absolute(modelPath_, error);
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to resolve the current model path");
    }
    const std::string lastModelPath = PathToUtf8(
        error ? modelPath_ : absolutePath.lexically_normal());
    if (settings_.lastModelPath == lastModelPath)
    {
        return;
    }

    settings_.lastModelPath = lastModelPath;
    settingsDirty_ = true;
    if (settingsStore_.Save(settings_))
    {
        settingsDirty_ = false;
    }
}

void ViewerApplication::RefreshModelFiles()
{
    modelFiles_.clear();
    currentModelIndex_ = 0;
    hasPreviousModel_ = false;
    hasNextModel_ = false;

    std::error_code error;
    std::filesystem::directory_iterator iterator(modelPath_.parent_path(), error);
    const std::filesystem::directory_iterator end;
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to enumerate model files in the current folder");
        toolbar_.SetModelNavigationState(false, false);
        return;
    }

    while (iterator != end)
    {
        std::error_code entryError;
        if (iterator->is_regular_file(entryError) &&
            !entryError && IsSupportedModelFile(iterator->path()))
        {
            modelFiles_.push_back(iterator->path());
        }

        iterator.increment(error);
        if (error)
        {
            TraceLog(LOG_WARNING, "Unable to enumerate model files in the current folder");
            modelFiles_.clear();
            toolbar_.SetModelNavigationState(false, false);
            return;
        }
    }

    std::sort(modelFiles_.begin(), modelFiles_.end(),
        [](const std::filesystem::path& left, const std::filesystem::path& right)
        {
            const std::wstring leftName = Lowercase(left.filename().wstring());
            const std::wstring rightName = Lowercase(right.filename().wstring());
            return leftName == rightName
                ? left.filename().wstring() < right.filename().wstring()
                : leftName < rightName;
        });

    const std::wstring currentName = Lowercase(modelPath_.filename().wstring());
    const auto currentFile = std::find_if(
        modelFiles_.begin(), modelFiles_.end(),
        [&currentName](const std::filesystem::path& path)
        {
            return Lowercase(path.filename().wstring()) == currentName;
        });
    if (currentFile != modelFiles_.end())
    {
        currentModelIndex_ = static_cast<std::size_t>(
            std::distance(modelFiles_.begin(), currentFile));
        hasPreviousModel_ = currentModelIndex_ > 0;
        hasNextModel_ = currentModelIndex_ + 1 < modelFiles_.size();
    }
    toolbar_.SetModelNavigationState(hasPreviousModel_, hasNextModel_);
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

    const ToolbarUpdate toolbarUpdate =
        toolbar_.Update(settings_.modelColor, settings_.floorColor);
    if (toolbarUpdate.previousModelRequested && hasPreviousModel_)
    {
        OpenModel(modelFiles_[currentModelIndex_ - 1]);
    }
    else if (toolbarUpdate.nextModelRequested && hasNextModel_)
    {
        OpenModel(modelFiles_[currentModelIndex_ + 1]);
    }
    else if (toolbarUpdate.openModelRequested)
    {
        std::filesystem::path selectedPath;
        const ModelFileDialogResult dialogResult = modelFileDialog_.Open(
            window_.GetNativeHandle(), modelPath_.parent_path(), selectedPath);
        if (dialogResult == ModelFileDialogResult::Failed)
        {
            window_.ShowErrorMessage(L"Unable to open the model file dialog.");
        }
        else if (dialogResult == ModelFileDialogResult::Selected)
        {
            OpenModel(selectedPath);
        }
    }

    if (toolbarUpdate.floorChanged)
    {
        settings_.showFloor = toolbar_.ShouldDrawFloor();
    }
    const bool settingsChanged = toolbarUpdate.floorChanged ||
        toolbarUpdate.modelColorChanged || toolbarUpdate.floorColorChanged;
    settingsDirty_ = settingsDirty_ || settingsChanged;
    if (toolbarUpdate.resetViewRequested)
    {
        camera_.ResetView();
    }
    if (settingsChanged)
    {
        if (settingsStore_.Save(settings_))
        {
            settingsDirty_ = false;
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
    if (!modelLoaded_ || toolbar_.ShouldDrawFloor())
    {
        DrawFloorGrid(settings_.floorColor);
    }
    if (modelLoaded_)
    {
        DrawModel(model_.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, settings_.modelColor);
    }
    EndMode3D();

    toolbar_.Draw(settings_.modelColor, settings_.floorColor);
    EndDrawing();
}
