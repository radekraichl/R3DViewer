#pragma once

#include "raylib.h"

#include <filesystem>

class StlModel
{
public:
    StlModel() = default;
    ~StlModel();

    StlModel(const StlModel&) = delete;
    StlModel& operator=(const StlModel&) = delete;

    bool Load(const std::filesystem::path& path);
    Model& GetModel();
    const Model& GetModel() const;
    float GetHeight() const;
    Vector3 GetCenter() const;
    float GetSize() const;

private:
    Model model_{};
    Vector3 center_{};
    float height_ = 0.0f;
    float size_ = 0.0f;
};
