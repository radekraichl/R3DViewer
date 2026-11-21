#pragma once

#include "raylib.h"

class StlModel
{
public:
    StlModel() = default;
    ~StlModel();

    StlModel(const StlModel&) = delete;
    StlModel& operator=(const StlModel&) = delete;

    bool Load(const char* path);
    Model& GetModel();
    const Model& GetModel() const;
    float GetHeight() const;

private:
    Model model_{};
    float height_ = 0.0f;
};
