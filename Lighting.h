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
    void SetCameraPosition(Vector3 position) const;

private:
    Shader shader_{};
    int cameraPositionLocation_ = -1;
    int keyLightDirectionLocation_ = -1;
};
