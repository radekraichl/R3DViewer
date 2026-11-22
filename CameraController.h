#pragma once

#include "raylib.h"

class CameraController
{
public:
    void Initialize(const Vector3& modelCenter, float modelSize);
    void SetTarget(const Vector3& target, float modelSize);
    void ResetView();
    void Update(bool pointerOverToolbar);
    Camera3D GetCamera() const;
    Vector3 GetHorizontalRotationAxis() const;
    Vector3 GetVerticalRotationAxis() const;

private:
    void UpdateCameraPose();

    Camera3D camera_{};
    Vector3 orbitCenter_{};
    Vector3 cameraRight_{};
    Vector3 cameraUp_{};
    float modelSize_ = 0.0f;
    float cameraDistance_ = 0.0f;
    float cameraYaw_ = 0.0f;
    float cameraPitch_ = 0.0f;
    float defaultCameraDistance_ = 0.0f;
    float defaultCameraYaw_ = 0.0f;
    float defaultCameraPitch_ = 0.0f;
    Vector2 panOffset_{};
    Vector2 defaultPanOffset_{};
    bool initialized_ = false;
    bool cameraDragging_ = false;
    bool cameraPanning_ = false;
    bool resetAnimationActive_ = false;
    double resetAnimationStartTime_ = 0.0;
    float resetStartDistance_ = 0.0f;
    float resetStartYaw_ = 0.0f;
    float resetStartPitch_ = 0.0f;
    Vector2 resetStartPan_{};
};
