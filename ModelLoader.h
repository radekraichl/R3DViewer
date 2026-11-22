#pragma once

#include "raylib.h"

#include <filesystem>

class ModelLoader
{
public:
    ModelLoader() = default;
    ~ModelLoader();

    ModelLoader(const ModelLoader&) = delete;
    ModelLoader& operator=(const ModelLoader&) = delete;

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
