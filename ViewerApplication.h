#pragma once

#include "CameraController.h"
#include "Lighting.h"
#include "SettingsStore.h"
#include "StlModel.h"
#include "ViewerToolbar.h"
#include "ViewerWindow.h"
#include "WindowsTitleBarTheme.h"

class ViewerApplication
{
public:
    bool Initialize();
    bool ShouldClose() const;
    void Update();
    void Draw() const;

private:
    ViewerWindow window_;
    SettingsStore settingsStore_;
    ViewerSettings settings_;
    StlModel model_;
    Lighting lighting_;
    CameraController camera_;
    ViewerToolbar toolbar_;
    WindowsTitleBarTheme titleBarTheme_;
};
