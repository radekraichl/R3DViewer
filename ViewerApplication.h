#pragma once

#include "CameraController.h"
#include "Lighting.h"
#include "SettingsStore.h"
#include "ModelFileDialog.h"
#include "ModelLoader.h"
#include "ViewerToolbar.h"
#include "ViewerWindow.h"
#include "WindowsTitleBarTheme.h"

#include <filesystem>
#include <vector>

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
    void RefreshModelFiles();
    void RefreshRecentFiles();
    void RemoveRecentModel(const std::filesystem::path& path);
    void RememberCurrentModel();

    ViewerWindow window_;
    SettingsStore settingsStore_;
    ViewerSettings settings_;
    ModelFileDialog modelFileDialog_;
    std::filesystem::path modelPath_;
    ModelLoader model_;
    Lighting lighting_;
    CameraController camera_;
    ViewerToolbar toolbar_;
    WindowsTitleBarTheme titleBarTheme_;
    Font guiFont_{};
    std::vector<std::filesystem::path> modelFiles_;
    std::size_t currentModelIndex_ = 0;
    bool modelLoaded_ = false;
    bool hasPreviousModel_ = false;
    bool hasNextModel_ = false;
    bool settingsDirty_ = false;
    bool guiFontLoaded_ = false;
};
