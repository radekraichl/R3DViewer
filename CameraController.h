#pragma once

#include "raylib.h"

class CameraController
{
public:
    void Initialize(float modelHeight);
    void ResetView();
    void Update(bool pointerOverToolbar);
    Camera3D GetCamera() const;

private:
    void UpdateCameraPose();

    Camera3D camera_{};
    Vector3 orbitCenter_{};
    float cameraDistance_ = 0.0f;
    float cameraYaw_ = 0.0f;
    float cameraPitch_ = 0.0f;
    float defaultCameraDistance_ = 0.0f;
    float defaultCameraYaw_ = 0.0f;
    float defaultCameraPitch_ = 0.0f;
    Vector2 panOffset_{};
    bool cameraDragging_ = false;
    bool cameraPanning_ = false;
    bool resetAnimationActive_ = false;
    double resetAnimationStartTime_ = 0.0;
    float resetStartDistance_ = 0.0f;
    float resetStartYaw_ = 0.0f;
    float resetStartPitch_ = 0.0f;
    Vector2 resetStartPan_{};
};
