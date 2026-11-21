#pragma once

#include "CameraController.h"
#include "Lighting.h"
#include "SettingsStore.h"
#include "StlFileDialog.h"
#include "StlModel.h"
#include "ViewerToolbar.h"
#include "ViewerWindow.h"
#include "WindowsTitleBarTheme.h"

#include <filesystem>

class ViewerApplication
{
public:
    ~ViewerApplication();

    bool Initialize();
    bool ShouldClose() const;
    void OpenModel(const std::filesystem::path& path);
    void Update();
    void Draw() const;

private:
    ViewerWindow window_;
    SettingsStore settingsStore_;
    ViewerSettings settings_;
    StlFileDialog stlFileDialog_;
    std::filesystem::path modelPath_;
    StlModel model_;
    Lighting lighting_;
    CameraController camera_;
    ViewerToolbar toolbar_;
    WindowsTitleBarTheme titleBarTheme_;
    bool modelColorDirty_ = false;

};
