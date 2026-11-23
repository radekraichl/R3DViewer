#pragma once

#include "raylib.h"

#include <filesystem>

namespace ModelLoaderInternal
{
inline constexpr float ModelSize = 2.4f;

inline void FreeMeshData(Mesh& mesh)
{
    MemFree(mesh.vertices);
    MemFree(mesh.normals);
}

Model LoadStl(const std::filesystem::path& path, float& modelHeight);
Model LoadObj(const std::filesystem::path& path, float& modelHeight);
Model LoadThreeMf(const std::filesystem::path& path, float& modelHeight);
Model LoadStep(const std::filesystem::path& path, float& modelHeight);
}
