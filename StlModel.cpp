#include "StlModel.h"

#include "raymath.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>

namespace
{
constexpr float ModelSize = 2.4f;

float ReadFloat(const char* data)
{
    float value;
    std::memcpy(&value, data, sizeof(value));
    return value;
}

void FreeMeshData(Mesh& mesh)
{
    MemFree(mesh.vertices);
    MemFree(mesh.normals);
}

Model LoadBinaryStl(const char* path, float& modelHeight)
{
    static_assert(std::endian::native == std::endian::little);

    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        TraceLog(LOG_ERROR, "Unable to open STL file: %s", path);
        return {};
    }

    std::array<char, 80> header{};
    std::uint32_t triangleCount = 0;
    file.read(header.data(), header.size());
    file.read(reinterpret_cast<char*>(&triangleCount), sizeof(triangleCount));
    if (!file || triangleCount == 0 ||
        triangleCount > static_cast<std::uint32_t>(std::numeric_limits<int>::max() / 3) ||
        triangleCount > std::numeric_limits<unsigned int>::max() / (9u * sizeof(float)))
    {
        TraceLog(LOG_ERROR, "Invalid binary STL header: %s", path);
        return {};
    }

    const std::uint64_t expectedSize = 84ull + 50ull * triangleCount;
    file.seekg(0, std::ios::end);
    if (file.tellg() < 0 || static_cast<std::uint64_t>(file.tellg()) != expectedSize)
    {
        TraceLog(LOG_ERROR, "Invalid binary STL size: %s", path);
        return {};
    }
    file.seekg(84, std::ios::beg);

    Mesh mesh{};
    mesh.triangleCount = static_cast<int>(triangleCount);
    mesh.vertexCount = mesh.triangleCount * 3;
    const std::size_t vertexCount = static_cast<std::size_t>(mesh.vertexCount);
    const unsigned int vertexDataSize = static_cast<unsigned int>(vertexCount * 3 * sizeof(float));
    mesh.vertices = static_cast<float*>(MemAlloc(vertexDataSize));
    mesh.normals = static_cast<float*>(MemAlloc(vertexDataSize));
    if (mesh.vertices == nullptr || mesh.normals == nullptr)
    {
        TraceLog(LOG_ERROR, "Unable to allocate memory for STL mesh");
        FreeMeshData(mesh);
        return {};
    }

    Vector3 minimum = {std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max()};
    Vector3 maximum = {-std::numeric_limits<float>::max(),
                       -std::numeric_limits<float>::max(),
                       -std::numeric_limits<float>::max()};

    std::array<char, 50> triangle{};
    for (std::uint32_t i = 0; i < triangleCount; ++i)
    {
        file.read(triangle.data(), triangle.size());
        if (!file)
        {
            TraceLog(LOG_ERROR, "Unexpected end of STL file: %s", path);
            FreeMeshData(mesh);
            return {};
        }

        const float inputNormal[3] = {
            ReadFloat(triangle.data()),
            ReadFloat(triangle.data() + 4),
            ReadFloat(triangle.data() + 8)
        };
        Vector3 normal = {inputNormal[0], inputNormal[2], -inputNormal[1]};
        const float normalLength = std::sqrt(normal.x * normal.x +
                                             normal.y * normal.y +
                                             normal.z * normal.z);
        const bool hasNormal = std::isfinite(normalLength) && normalLength > 0.000001f;
        if (hasNormal)
        {
            normal.x /= normalLength;
            normal.y /= normalLength;
            normal.z /= normalLength;
        }

        for (int vertex = 0; vertex < 3; ++vertex)
        {
            const char* data = triangle.data() + 12 + vertex * 12;
            const float x = ReadFloat(data);
            const float y = ReadFloat(data + 4);
            const float z = ReadFloat(data + 8);
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            {
                TraceLog(LOG_ERROR, "STL contains a non-finite vertex: %s", path);
                FreeMeshData(mesh);
                return {};
            }

            const Vector3 position = {x, z, -y};
            const std::size_t index = (static_cast<std::size_t>(i) * 3 + vertex) * 3;
            mesh.vertices[index] = position.x;
            mesh.vertices[index + 1] = position.y;
            mesh.vertices[index + 2] = position.z;
            mesh.normals[index] = hasNormal ? normal.x : 0.0f;
            mesh.normals[index + 1] = hasNormal ? normal.y : 0.0f;
            mesh.normals[index + 2] = hasNormal ? normal.z : 0.0f;

            minimum.x = std::min(minimum.x, position.x);
            minimum.y = std::min(minimum.y, position.y);
            minimum.z = std::min(minimum.z, position.z);
            maximum.x = std::max(maximum.x, position.x);
            maximum.y = std::max(maximum.y, position.y);
            maximum.z = std::max(maximum.z, position.z);
        }

        if (!hasNormal)
        {
            const std::size_t first = static_cast<std::size_t>(i) * 9;
            const Vector3 a = {mesh.vertices[first], mesh.vertices[first + 1], mesh.vertices[first + 2]};
            const Vector3 b = {mesh.vertices[first + 3], mesh.vertices[first + 4], mesh.vertices[first + 5]};
            const Vector3 c = {mesh.vertices[first + 6], mesh.vertices[first + 7], mesh.vertices[first + 8]};
            normal = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
            const float length = Vector3Length(normal);
            if (length > 0.000001f)
            {
                normal = Vector3Scale(normal, 1.0f / length);
            }

            for (int vertex = 0; vertex < 3; ++vertex)
            {
                const std::size_t index = first + vertex * 3;
                mesh.normals[index] = normal.x;
                mesh.normals[index + 1] = normal.y;
                mesh.normals[index + 2] = normal.z;
            }
        }
    }

    const Vector3 center = {(minimum.x + maximum.x) * 0.5f, minimum.y,
                            (minimum.z + maximum.z) * 0.5f};
    const float largestDimension = std::max({maximum.x - minimum.x,
                                             maximum.y - minimum.y,
                                             maximum.z - minimum.z});
    if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
    {
        TraceLog(LOG_ERROR, "STL has invalid dimensions: %s", path);
        FreeMeshData(mesh);
        return {};
    }

    const float scale = ModelSize / largestDimension;
    for (std::size_t i = 0; i < vertexCount; ++i)
    {
        const std::size_t index = i * 3;
        mesh.vertices[index] = (mesh.vertices[index] - center.x) * scale;
        mesh.vertices[index + 1] = (mesh.vertices[index + 1] - center.y) * scale;
        mesh.vertices[index + 2] = (mesh.vertices[index + 2] - center.z) * scale;
    }

    modelHeight = (maximum.y - minimum.y) * scale;
    UploadMesh(&mesh, false);
    return LoadModelFromMesh(mesh);
}
}

StlModel::~StlModel()
{
    if (IsModelValid(model_))
    {
        UnloadModel(model_);
    }
}

bool StlModel::Load(const char* path)
{
    model_ = LoadBinaryStl(path, height_);
    return IsModelValid(model_);
}

Model& StlModel::GetModel()
{
    return model_;
}

const Model& StlModel::GetModel() const
{
    return model_;
}

float StlModel::GetHeight() const
{
    return height_;
}
