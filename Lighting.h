#pragma once

#include "raylib.h"

class Lighting
{
public:
	Lighting() = default;
	~Lighting();

	Lighting(const Lighting&) = delete;
	Lighting& operator=(const Lighting&) = delete;

	bool Initialize();
	void ApplyTo(Model& model) const;
	void SetCamera(const Camera3D& camera, float angleOffset, float elevationOffset) const;
	void SetLevels(float brightness, float ambient) const;

private:
	Shader shader_{};
	int cameraPositionLocation_ = -1;
	int keyLightDirectionLocation_ = -1;
	int brightnessLocation_ = -1;
	int ambientLocation_ = -1;
};
