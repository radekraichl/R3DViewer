#include "CameraController.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float Pi = 3.14159265358979323846f;
constexpr float ResetAnimationDuration = 0.5f;
}

void CameraController::Initialize(float modelHeight)
{
    orbitCenter_ = {0.0f, modelHeight * 0.5f, 0.0f};
    camera_.target = orbitCenter_;
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = 45.0f;
    camera_.projection = CAMERA_PERSPECTIVE;

    const Vector3 initialOffset = {3.0f, 2.2f, 3.2f};
    cameraDistance_ = Vector3Length(initialOffset);
    cameraYaw_ = std::atan2(initialOffset.x, initialOffset.z);
    cameraPitch_ = std::asin(initialOffset.y / cameraDistance_);
    defaultCameraDistance_ = cameraDistance_;
    defaultCameraYaw_ = cameraYaw_;
    defaultCameraPitch_ = cameraPitch_;
    UpdateCameraPose();
}

void CameraController::ResetView()
{
    resetStartDistance_ = cameraDistance_;
    resetStartYaw_ = cameraYaw_;
    resetStartPitch_ = cameraPitch_;
    resetStartPan_ = panOffset_;
    resetAnimationStartTime_ = GetTime();
    resetAnimationActive_ = true;
    cameraDragging_ = false;
    cameraPanning_ = false;
}

void CameraController::Update(bool pointerOverToolbar)
{
    const float mouseWheelMove = GetMouseWheelMove();
    const bool cameraInputStarted = !pointerOverToolbar &&
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
         IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
         IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || mouseWheelMove != 0.0f);
    if (resetAnimationActive_ && !cameraInputStarted)
    {
        const float progress = std::clamp(
            static_cast<float>((GetTime() - resetAnimationStartTime_) / ResetAnimationDuration),
            0.0f, 1.0f);
        const float easedProgress = progress * progress * (3.0f - 2.0f * progress);
        const float yawDelta = std::remainder(defaultCameraYaw_ - resetStartYaw_, Pi * 2.0f);
        const float pitchDelta = std::remainder(defaultCameraPitch_ - resetStartPitch_, Pi * 2.0f);
        cameraDistance_ = resetStartDistance_ +
                          (defaultCameraDistance_ - resetStartDistance_) * easedProgress;
        cameraYaw_ = resetStartYaw_ + yawDelta * easedProgress;
        cameraPitch_ = resetStartPitch_ + pitchDelta * easedProgress;
        panOffset_.x = resetStartPan_.x * (1.0f - easedProgress);
        panOffset_.y = resetStartPan_.y * (1.0f - easedProgress);
        if (progress >= 1.0f)
        {
            cameraDistance_ = defaultCameraDistance_;
            cameraYaw_ = defaultCameraYaw_;
            cameraPitch_ = defaultCameraPitch_;
            panOffset_ = {0.0f, 0.0f};
            resetAnimationActive_ = false;
        }
        UpdateCameraPose();
        return;
    }
    resetAnimationActive_ = false;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        cameraDragging_ = !pointerOverToolbar;
        cameraPanning_ = false;
    }
    if ((IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
         IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) && !pointerOverToolbar)
    {
        cameraPanning_ = true;
        cameraDragging_ = false;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        cameraDragging_ = false;
    }
    if (cameraPanning_ && !IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) &&
        !IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        cameraPanning_ = false;
    }

    if (cameraDragging_)
    {
        const Vector2 mouseDelta = GetMouseDelta();
        cameraYaw_ -= mouseDelta.x * 0.005f;
        cameraPitch_ += mouseDelta.y * 0.005f;
        cameraYaw_ = std::remainder(cameraYaw_, Pi * 2.0f);
        cameraPitch_ = std::remainder(cameraPitch_, Pi * 2.0f);
    }

    if (cameraPanning_)
    {
        const Vector2 mouseDelta = GetMouseDelta();
        const float screenHeight = static_cast<float>(std::max(GetScreenHeight(), 1));
        const float panScale = 2.0f * cameraDistance_ *
                               std::tan(camera_.fovy * DEG2RAD * 0.5f) / screenHeight;
        panOffset_.x -= mouseDelta.x * panScale;
        panOffset_.y += mouseDelta.y * panScale;
    }

    if (!pointerOverToolbar)
    {
        cameraDistance_ = std::clamp(cameraDistance_ * std::pow(0.9f, mouseWheelMove),
                                     1.5f, 10.0f);
    }

    UpdateCameraPose();
}

void CameraController::UpdateCameraPose()
{
    const float sinYaw = std::sin(cameraYaw_);
    const float cosYaw = std::cos(cameraYaw_);
    const float sinPitch = std::sin(cameraPitch_);
    const float cosPitch = std::cos(cameraPitch_);
    const Vector3 cameraRight = {cosYaw, 0.0f, -sinYaw};
    const Vector3 cameraUp = {-sinYaw * sinPitch, cosPitch, -cosYaw * sinPitch};
    const Vector3 cameraBack = {cosPitch * sinYaw, sinPitch, cosPitch * cosYaw};
    camera_.up = cameraUp;
    camera_.target = Vector3Add(orbitCenter_,
        Vector3Add(Vector3Scale(cameraRight, panOffset_.x),
                   Vector3Scale(cameraUp, panOffset_.y)));
    camera_.position = Vector3Add(camera_.target, Vector3Scale(cameraBack, cameraDistance_));
}

Camera3D CameraController::GetCamera() const
{
    return camera_;
}
