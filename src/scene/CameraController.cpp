#include "CameraController.h"
#include "../app/Config.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float Pi = 3.14159265358979323846f;
	constexpr float TwoPi = Pi * 2.0f;
	constexpr float ResetAnimationDuration = 0.5f;
	constexpr float DefaultDistanceMultiplier = 2.25f;
	constexpr float DefaultPanOffsetMultiplier = 0.025f;
	constexpr float MinDefaultCameraDistance = 1.5f;
	constexpr float MaxCameraDistance = 10.0f;
	constexpr float SlowCameraMultiplier = 1.0f / 3.0f;
	constexpr float RotationSpeedPerPixel = TwoPi;
	constexpr float KeyboardPanSpeed = 0.75f;
	constexpr Vector3 WorldUp = { 0.0f, 1.0f, 0.0f };
}

void CameraController::Initialize(const Vector3& modelCenter, float modelSize)
{
	orbitCenter_ = modelCenter;
	modelSize_ = std::max(modelSize, 0.1f);
	camera_.fovy = 45.0f;
	camera_.projection = CAMERA_PERSPECTIVE;

	const Vector3 initialOffset = { 3.0f, 2.2f, 3.2f };
	const float initialDistance = Vector3Length(initialOffset);
	defaultCameraDistance_ = std::clamp(
		modelSize_ * DefaultDistanceMultiplier,
		MinDefaultCameraDistance,
		MaxCameraDistance);
	defaultPanOffset_ = { 0.0f, -defaultCameraDistance_ * DefaultPanOffsetMultiplier };
	defaultCameraYaw_ = std::atan2(initialOffset.x, initialOffset.z);
	defaultCameraPitch_ = std::asin(initialOffset.y / initialDistance);
	cameraYaw_ = defaultCameraYaw_;
	cameraPitch_ = defaultCameraPitch_;
	cameraDistance_ = defaultCameraDistance_;
	panOffset_ = defaultPanOffset_;
	resetAnimationActive_ = false;
	cameraDragging_ = false;
	cameraPanning_ = false;
	initialized_ = true;
	UpdateCameraPose();
}

void CameraController::SetTarget(const Vector3& target, float modelSize)
{
	if (!initialized_)
	{
		Initialize(target, modelSize);
		return;
	}

	const Vector3 currentCameraPosition = camera_.position;
	const Vector3 currentTargetOffset =
		Vector3Subtract(camera_.target, orbitCenter_);
	orbitCenter_ = target;
	modelSize_ = std::max(modelSize, 0.1f);
	defaultCameraDistance_ = std::clamp(
		modelSize_ * DefaultDistanceMultiplier,
		MinDefaultCameraDistance,
		MaxCameraDistance);
	defaultPanOffset_ = { 0.0f, -defaultCameraDistance_ * DefaultPanOffsetMultiplier };
	resetAnimationActive_ = false;
	cameraDragging_ = false;
	cameraPanning_ = false;

	const Vector3 currentOrbitPosition =
		Vector3Subtract(currentCameraPosition, currentTargetOffset);
	const Vector3 offset = Vector3Subtract(currentOrbitPosition, orbitCenter_);
	const float distance = Vector3Length(offset);
	if (distance > 0.0001f)
	{
		cameraDistance_ = distance;
		const float horizontalDistance = std::sqrt(
			offset.x * offset.x + offset.z * offset.z);
		const float principalPitch = std::atan2(offset.y, horizontalDistance);
		cameraPitch_ = cameraUp_.y < 0.0f
			? (principalPitch >= 0.0f ? Pi - principalPitch : -Pi - principalPitch)
			: principalPitch;
		const float cosPitch = std::cos(cameraPitch_);
		if (std::abs(cosPitch) > 0.0001f)
		{
			const float positionYaw = std::atan2(offset.x, offset.z);
			cameraYaw_ = std::remainder(
				positionYaw - (cosPitch < 0.0f ? Pi : 0.0f), TwoPi);
		}
	}
	else
	{
		cameraDistance_ = defaultCameraDistance_;
		cameraYaw_ = defaultCameraYaw_;
		cameraPitch_ = defaultCameraPitch_;
	}

	panOffset_ = {};
	UpdateCameraPose();
	panOffset_.x = Vector3DotProduct(currentTargetOffset, cameraRight_);
	panOffset_.y = Vector3DotProduct(currentTargetOffset, cameraUp_);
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
	const float speedMultiplier = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)
		? SlowCameraMultiplier : 1.0f;
	const bool cameraInputStarted = !pointerOverToolbar &&
		(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
			IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
			IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || mouseWheelMove != 0.0f);
	const bool keyboardPanStarted = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_A) ||
		IsKeyPressed(KEY_S) || IsKeyPressed(KEY_D);
	if (resetAnimationActive_ && !cameraInputStarted && !keyboardPanStarted)
	{
		const float progress = std::clamp(
			static_cast<float>(
				(GetTime() - resetAnimationStartTime_) / ResetAnimationDuration),
			0.0f,
			1.0f);
		const float easedProgress = progress * progress * (3.0f - 2.0f * progress);
		const float yawDelta =
			std::remainder(defaultCameraYaw_ - resetStartYaw_, TwoPi);
		cameraDistance_ = resetStartDistance_ +
			(defaultCameraDistance_ - resetStartDistance_) * easedProgress;
		cameraYaw_ = resetStartYaw_ + yawDelta * easedProgress;
		cameraPitch_ = resetStartPitch_ +
			(defaultCameraPitch_ - resetStartPitch_) * easedProgress;
		panOffset_.x = resetStartPan_.x * (1.0f - easedProgress) +
			defaultPanOffset_.x * easedProgress;
		panOffset_.y = resetStartPan_.y * (1.0f - easedProgress) +
			defaultPanOffset_.y * easedProgress;
		if (progress >= 1.0f)
		{
			cameraDistance_ = defaultCameraDistance_;
			cameraYaw_ = defaultCameraYaw_;
			cameraPitch_ = defaultCameraPitch_;
			panOffset_ = defaultPanOffset_;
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
		const float canvasHeight = static_cast<float>(std::max(GetScreenHeight(), 1));
		const float rotationSpeed = RotationSpeedPerPixel * speedMultiplier / canvasHeight;
		cameraYaw_ = std::remainder(
			cameraYaw_ - mouseDelta.x * rotationSpeed, TwoPi);
		cameraPitch_ = std::remainder(
			cameraPitch_ + mouseDelta.y * rotationSpeed, TwoPi);
	}

	if (cameraPanning_)
	{
		const Vector2 mouseDelta = GetMouseDelta();
		const float screenHeight = static_cast<float>(std::max(GetScreenHeight(), 1));
		const float panScale = 2.0f * cameraDistance_ *
			std::tan(camera_.fovy * DEG2RAD * 0.5f) * speedMultiplier / screenHeight;
		panOffset_.x -= mouseDelta.x * panScale;
		panOffset_.y += mouseDelta.y * panScale;
	}

	const Vector2 keyboardPan = {
		static_cast<float>(IsKeyDown(KEY_D) - IsKeyDown(KEY_A)),
		static_cast<float>(IsKeyDown(KEY_W) - IsKeyDown(KEY_S)) };
	if (keyboardPan.x != 0.0f || keyboardPan.y != 0.0f)
	{
		const float panStep = KeyboardPanSpeed * speedMultiplier * cameraDistance_ * GetFrameTime();
		panOffset_ = Vector2Add(panOffset_, Vector2Scale(Vector2Normalize(keyboardPan), panStep));
	}

	if (!pointerOverToolbar)
	{
		const float zoomStep = mouseWheelMove * speedMultiplier;
		cameraDistance_ = std::clamp(
			cameraDistance_ * std::pow(0.9f, zoomStep),
			MIN_CAMERA_ZOOM_DISTANCE,
			MaxCameraDistance);
	}

	UpdateCameraPose();
}

void CameraController::UpdateCameraPose()
{
	const float sinYaw = std::sin(cameraYaw_);
	const float cosYaw = std::cos(cameraYaw_);
	const float sinPitch = std::sin(cameraPitch_);
	const float cosPitch = std::cos(cameraPitch_);
	const Vector3 cameraBack = {
		cosPitch * sinYaw,
		sinPitch,
		cosPitch * cosYaw };
	const Vector3 cameraForward = Vector3Negate(cameraBack);
	cameraRight_ = { cosYaw, 0.0f, -sinYaw };
	cameraUp_ = {
		-sinYaw * sinPitch,
		cosPitch,
		-cosYaw * sinPitch };

	camera_.up = cameraUp_;
	const Vector3 panTranslation = Vector3Add(
		Vector3Scale(cameraRight_, panOffset_.x),
		Vector3Scale(cameraUp_, panOffset_.y));
	camera_.target = Vector3Add(orbitCenter_, panTranslation);
	camera_.position = Vector3Add(
		camera_.target, Vector3Scale(cameraBack, cameraDistance_));
}

Camera3D CameraController::GetCamera() const
{
	return camera_;
}

Vector3 CameraController::GetHorizontalRotationAxis() const
{
	return cameraRight_;
}

Vector3 CameraController::GetVerticalRotationAxis() const
{
	return WorldUp;
}
