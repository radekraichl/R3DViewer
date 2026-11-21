#include "StlModel.h"

#include "raymath.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#define Rectangle Win32GdiRectangle
#include <Bindings/Cpp/lib3mf_implicit.hpp>
#undef CloseWindow
#undef ShowCursor
#undef Rectangle

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#pragma comment(lib, "lib3mf.lib")

namespace
{
Lib3MF::sTransform MultiplyTransforms(
    const Lib3MF::sTransform& outer,
    const Lib3MF::sTransform& inner)
{
    Lib3MF::sTransform result{};
    for (int output = 0; output < 3; ++output)
    {
        for (int input = 0; input < 3; ++input)
        {
            result.m_Fields[input][output] = 0.0f;
            for (int middle = 0; middle < 3; ++middle)
            {
                result.m_Fields[input][output] +=
                    outer.m_Fields[middle][output] *
                    inner.m_Fields[input][middle];
            }
        }
        result.m_Fields[3][output] = outer.m_Fields[3][output];
        for (int middle = 0; middle < 3; ++middle)
        {
            result.m_Fields[3][output] +=
                outer.m_Fields[middle][output] *
                inner.m_Fields[3][middle];
        }
    }
    return result;
}

Vector3 Transform3MfPosition(
    const Lib3MF::sPosition& source,
    const Lib3MF::sTransform& transform)
{
    const float x = static_cast<float>(source.m_Coordinates[0]);
    const float y = static_cast<float>(source.m_Coordinates[1]);
    const float z = static_cast<float>(source.m_Coordinates[2]);
    return {
        transform.m_Fields[0][0] * x +
            transform.m_Fields[1][0] * y +
            transform.m_Fields[2][0] * z +
            transform.m_Fields[3][0],
        transform.m_Fields[0][1] * x +
            transform.m_Fields[1][1] * y +
            transform.m_Fields[2][1] * z +
            transform.m_Fields[3][1],
        transform.m_Fields[0][2] * x +
            transform.m_Fields[1][2] * y +
            transform.m_Fields[2][2] * z +
            transform.m_Fields[3][2]
    };
}

Lib3MF::sTransform Identity3MfTransform()
{
    Lib3MF::sTransform transform{};
    transform.m_Fields[0][0] = 1.0f;
    transform.m_Fields[1][1] = 1.0f;
    transform.m_Fields[2][2] = 1.0f;
    return transform;
}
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

void UnloadStlModel(Model& model)
{
    if (!IsModelValid(model))
    {
        return;
    }

    // Lighting owns the shader shared by this model's materials.
    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = {};
    }
    UnloadModel(model);
}

Model LoadBinaryStl(const std::filesystem::path& path, float& modelHeight)
{
    static_assert(std::endian::native == std::endian::little);

    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        TraceLog(LOG_ERROR, "Unable to open binary STL file");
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
        TraceLog(LOG_ERROR, "Invalid binary STL header");
        return {};
    }

    const std::uint64_t expectedSize = 84ull + 50ull * triangleCount;
    file.seekg(0, std::ios::end);
    if (file.tellg() < 0 || static_cast<std::uint64_t>(file.tellg()) != expectedSize)
    {
        TraceLog(LOG_ERROR, "Invalid binary STL size");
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
            TraceLog(LOG_ERROR, "Unexpected end of binary STL file");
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
                TraceLog(LOG_ERROR, "Binary STL contains a non-finite vertex");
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
        TraceLog(LOG_ERROR, "Binary STL has invalid dimensions");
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

bool IsKeyword(const std::string& value, const char* keyword)
{
    if (value.size() != std::char_traits<char>::length(keyword))
    {
        return false;
    }

    for (std::size_t i = 0; i < value.size(); ++i)
    {
        const char character = value[i] >= 'A' && value[i] <= 'Z'
            ? static_cast<char>(value[i] - 'A' + 'a')
            : value[i];
        if (character != keyword[i])
        {
            return false;
        }
    }
    return true;
}

bool IsAsciiStl(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    std::string firstToken;
    if (!file)
    {
        return false;
    }

    file >> firstToken;
    constexpr char Utf8Bom[] = "\xEF\xBB\xBF";
    if (firstToken.compare(0, sizeof(Utf8Bom) - 1, Utf8Bom) == 0)
    {
        firstToken.erase(0, sizeof(Utf8Bom) - 1);
    }
    return IsKeyword(firstToken, "solid");
}

struct AsciiTriangle
{
    Vector3 normal{};
    Vector3 vertices[3]{};
};

bool ReadAsciiTriangles(
    const std::filesystem::path& path,
    std::vector<AsciiTriangle>& triangles)
{
    std::ifstream file(path);
    if (!file)
    {
        TraceLog(LOG_ERROR, "Unable to open ASCII STL file");
        return false;
    }

    std::string token;
    if (!(file >> token))
    {
        TraceLog(LOG_ERROR, "ASCII STL file is empty");
        return false;
    }
    constexpr char Utf8Bom[] = "\xEF\xBB\xBF";
    if (token.compare(0, sizeof(Utf8Bom) - 1, Utf8Bom) == 0)
    {
        token.erase(0, sizeof(Utf8Bom) - 1);
    }
    if (!IsKeyword(token, "solid"))
    {
        TraceLog(LOG_ERROR, "Invalid ASCII STL header");
        return false;
    }

    bool hasEndSolid = false;
    while (file >> token)
    {
        if (IsKeyword(token, "endsolid"))
        {
            hasEndSolid = true;
            break;
        }
        if (!IsKeyword(token, "facet"))
        {
            continue;
        }

        AsciiTriangle triangle{};
        if (!(file >> token) || !IsKeyword(token, "normal") ||
            !(file >> triangle.normal.x >> triangle.normal.y >> triangle.normal.z) ||
            !std::isfinite(triangle.normal.x) || !std::isfinite(triangle.normal.y) ||
            !std::isfinite(triangle.normal.z) ||
            !(file >> token) || !IsKeyword(token, "outer") ||
            !(file >> token) || !IsKeyword(token, "loop"))
        {
            TraceLog(LOG_ERROR, "Invalid ASCII STL facet");
            return false;
        }

        for (Vector3& vertex : triangle.vertices)
        {
            if (!(file >> token) || !IsKeyword(token, "vertex") ||
                !(file >> vertex.x >> vertex.y >> vertex.z) ||
                !std::isfinite(vertex.x) || !std::isfinite(vertex.y) ||
                !std::isfinite(vertex.z))
            {
                TraceLog(LOG_ERROR, "Invalid ASCII STL vertex");
                return false;
            }
        }

        if (!(file >> token) || !IsKeyword(token, "endloop") ||
            !(file >> token) || !IsKeyword(token, "endfacet"))
        {
            TraceLog(LOG_ERROR, "Invalid ASCII STL facet terminator");
            return false;
        }
        triangles.push_back(triangle);
        if (triangles.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max() / 3))
        {
            TraceLog(LOG_ERROR, "ASCII STL has too many triangles");
            return false;
        }
    }

    if (file.bad() || !hasEndSolid || triangles.empty())
    {
        TraceLog(LOG_ERROR, "Incomplete or empty ASCII STL file");
        return false;
    }
    return true;
}

Model LoadAsciiStl(const std::filesystem::path& path, float& modelHeight)
{
    std::vector<AsciiTriangle> triangles;
    if (!ReadAsciiTriangles(path, triangles))
    {
        return {};
    }

    const std::size_t vertexCount = triangles.size() * 3;
    const std::size_t vertexDataSize = vertexCount * 3 * sizeof(float);
    if (vertexDataSize > std::numeric_limits<unsigned int>::max())
    {
        TraceLog(LOG_ERROR, "ASCII STL mesh is too large");
        return {};
    }

    Mesh mesh{};
    mesh.triangleCount = static_cast<int>(triangles.size());
    mesh.vertexCount = static_cast<int>(vertexCount);
    const unsigned int allocationSize = static_cast<unsigned int>(vertexDataSize);
    mesh.vertices = static_cast<float*>(MemAlloc(allocationSize));
    mesh.normals = static_cast<float*>(MemAlloc(allocationSize));
    if (mesh.vertices == nullptr || mesh.normals == nullptr)
    {
        TraceLog(LOG_ERROR, "Unable to allocate memory for ASCII STL mesh");
        FreeMeshData(mesh);
        return {};
    }

    Vector3 minimum = {std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max()};
    Vector3 maximum = {-std::numeric_limits<float>::max(),
                       -std::numeric_limits<float>::max(),
                       -std::numeric_limits<float>::max()};

    for (std::size_t triangleIndex = 0; triangleIndex < triangles.size(); ++triangleIndex)
    {
        const AsciiTriangle& triangle = triangles[triangleIndex];
        Vector3 normal = {triangle.normal.x, triangle.normal.z, -triangle.normal.y};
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

        const std::size_t first = triangleIndex * 9;
        for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
        {
            const Vector3 source = triangle.vertices[vertexIndex];
            const Vector3 position = {source.x, source.z, -source.y};
            const std::size_t index = first + static_cast<std::size_t>(vertexIndex) * 3;
            mesh.vertices[index] = position.x;
            mesh.vertices[index + 1] = position.y;
            mesh.vertices[index + 2] = position.z;
            minimum.x = std::min(minimum.x, position.x);
            minimum.y = std::min(minimum.y, position.y);
            minimum.z = std::min(minimum.z, position.z);
            maximum.x = std::max(maximum.x, position.x);
            maximum.y = std::max(maximum.y, position.y);
            maximum.z = std::max(maximum.z, position.z);
        }

        if (!hasNormal)
        {
            const Vector3 a = {mesh.vertices[first], mesh.vertices[first + 1],
                               mesh.vertices[first + 2]};
            const Vector3 b = {mesh.vertices[first + 3], mesh.vertices[first + 4],
                               mesh.vertices[first + 5]};
            const Vector3 c = {mesh.vertices[first + 6], mesh.vertices[first + 7],
                               mesh.vertices[first + 8]};
            normal = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
            const float length = Vector3Length(normal);
            if (length > 0.000001f)
            {
                normal = Vector3Scale(normal, 1.0f / length);
            }
        }

        for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
        {
            const std::size_t index = first + static_cast<std::size_t>(vertexIndex) * 3;
            mesh.normals[index] = normal.x;
            mesh.normals[index + 1] = normal.y;
            mesh.normals[index + 2] = normal.z;
        }
    }

    const Vector3 center = {(minimum.x + maximum.x) * 0.5f, minimum.y,
                            (minimum.z + maximum.z) * 0.5f};
    const float largestDimension = std::max({maximum.x - minimum.x,
                                             maximum.y - minimum.y,
                                             maximum.z - minimum.z});
    if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
    {
        TraceLog(LOG_ERROR, "ASCII STL has invalid dimensions");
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

struct ThreeMfTriangle
{
    Vector3 vertices[3]{};
};

bool AppendThreeMfObject(
    const Lib3MF::PObject& object,
    const Lib3MF::sTransform& transform,
    std::vector<ThreeMfTriangle>& triangles,
    std::size_t& objectCount)
{
    if (!object)
    {
        return true;
    }

    if (auto mesh = std::dynamic_pointer_cast<Lib3MF::CMeshObject>(object))
    {
        std::vector<Lib3MF::sPosition> vertices;
        std::vector<Lib3MF::sTriangle> indices;
        mesh->GetVertices(vertices);
        mesh->GetTriangleIndices(indices);
        if (vertices.empty() || indices.empty())
        {
            return true;
        }

        if (indices.size() > (std::numeric_limits<std::size_t>::max() -
                              triangles.size()))
        {
            return false;
        }

        for (const Lib3MF::sTriangle& triangle : indices)
        {
            ThreeMfTriangle converted{};
            for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
            {
                const Lib3MF_uint32 vertex = triangle.m_Indices[vertexIndex];
                if (vertex >= vertices.size())
                {
                    return false;
                }

                const Vector3 source = Transform3MfPosition(
                    vertices[vertex], transform);
                if (!std::isfinite(source.x) ||
                    !std::isfinite(source.y) ||
                    !std::isfinite(source.z))
                {
                    return false;
                }
                converted.vertices[vertexIndex] = {
                    source.x,
                    source.z,
                    -source.y
                };
            }
            triangles.push_back(converted);
        }
        ++objectCount;
        return true;
    }

    if (auto components =
            std::dynamic_pointer_cast<Lib3MF::CComponentsObject>(object))
    {
        for (Lib3MF_uint32 componentIndex = 0;
             componentIndex < components->GetComponentCount();
             ++componentIndex)
        {
            const Lib3MF::PComponent component =
                components->GetComponent(componentIndex);
            if (!component)
            {
                continue;
            }

            Lib3MF::sTransform componentTransform =
                Identity3MfTransform();
            if (component->HasTransform())
            {
                componentTransform = component->GetTransform();
            }
            const Lib3MF::sTransform combined =
                MultiplyTransforms(transform, componentTransform);
            if (!AppendThreeMfObject(
                    component->GetObjectResource(),
                    combined,
                    triangles,
                    objectCount))
            {
                return false;
            }
        }
        return true;
    }

    return true;
}

Model LoadThreeMf(const std::filesystem::path& path, float& modelHeight)
{
    try
    {
        const Lib3MF::PWrapper wrapper = Lib3MF::CWrapper::loadLibrary();
        const Lib3MF::PModel model = wrapper->CreateModel();
        const Lib3MF::PReader reader = model->QueryReader("3mf");
        reader->ReadFromFile(path.string());

        std::vector<ThreeMfTriangle> triangles;
        std::size_t objectCount = 0;
        const Lib3MF::PBuildItemIterator buildItems = model->GetBuildItems();
        if (!buildItems)
        {
            return {};
        }

        while (buildItems->MoveNext())
        {
            const Lib3MF::PBuildItem buildItem = buildItems->GetCurrent();
            if (!buildItem)
            {
                continue;
            }
            Lib3MF::sTransform transform = Identity3MfTransform();
            if (buildItem->HasObjectTransform())
            {
                transform = buildItem->GetObjectTransform();
            }
            if (!AppendThreeMfObject(
                    buildItem->GetObjectResource(),
                    transform,
                    triangles,
                    objectCount))
            {
                TraceLog(LOG_ERROR, "Invalid geometry in 3MF file");
                return {};
            }
        }

        if (triangles.empty() || objectCount == 0)
        {
            TraceLog(LOG_ERROR, "3MF file contains no mesh geometry");
            return {};
        }
        if (triangles.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max() / 3))
        {
            TraceLog(LOG_ERROR, "3MF mesh has too many triangles");
            return {};
        }

        const std::size_t vertexCount = triangles.size() * 3;
        if (vertexCount > std::numeric_limits<unsigned int>::max() / 3u)
        {
            TraceLog(LOG_ERROR, "3MF mesh is too large");
            return {};
        }

        const unsigned int allocationSize =
            static_cast<unsigned int>(vertexCount * 3u * sizeof(float));
        Mesh mesh{};
        mesh.triangleCount = static_cast<int>(triangles.size());
        mesh.vertexCount = static_cast<int>(vertexCount);
        mesh.vertices = static_cast<float*>(MemAlloc(allocationSize));
        mesh.normals = static_cast<float*>(MemAlloc(allocationSize));
        if (mesh.vertices == nullptr || mesh.normals == nullptr)
        {
            TraceLog(LOG_ERROR, "Unable to allocate memory for 3MF mesh");
            FreeMeshData(mesh);
            return {};
        }

        Vector3 minimum = {std::numeric_limits<float>::max(),
                           std::numeric_limits<float>::max(),
                           std::numeric_limits<float>::max()};
        Vector3 maximum = {-std::numeric_limits<float>::max(),
                           -std::numeric_limits<float>::max(),
                           -std::numeric_limits<float>::max()};

        for (std::size_t triangleIndex = 0;
             triangleIndex < triangles.size();
             ++triangleIndex)
        {
            const ThreeMfTriangle& triangle = triangles[triangleIndex];
            const Vector3 normalSource =
                Vector3CrossProduct(
                    Vector3Subtract(triangle.vertices[1], triangle.vertices[0]),
                    Vector3Subtract(triangle.vertices[2], triangle.vertices[0]));
            const float normalLength = Vector3Length(normalSource);
            Vector3 normal = normalSource;
            if (normalLength > 0.000001f)
            {
                normal = Vector3Scale(normalSource, 1.0f / normalLength);
            }
            else
            {
                normal = {};
            }

            for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
            {
                const Vector3 vertex = triangle.vertices[vertexIndex];
                if (!std::isfinite(vertex.x) ||
                    !std::isfinite(vertex.y) ||
                    !std::isfinite(vertex.z))
                {
                    TraceLog(LOG_ERROR, "3MF mesh contains non-finite vertices");
                    FreeMeshData(mesh);
                    return {};
                }

                const std::size_t index =
                    (triangleIndex * 3u + static_cast<std::size_t>(vertexIndex)) * 3u;
                mesh.vertices[index] = vertex.x;
                mesh.vertices[index + 1] = vertex.y;
                mesh.vertices[index + 2] = vertex.z;
                mesh.normals[index] = normal.x;
                mesh.normals[index + 1] = normal.y;
                mesh.normals[index + 2] = normal.z;

                minimum.x = std::min(minimum.x, vertex.x);
                minimum.y = std::min(minimum.y, vertex.y);
                minimum.z = std::min(minimum.z, vertex.z);
                maximum.x = std::max(maximum.x, vertex.x);
                maximum.y = std::max(maximum.y, vertex.y);
                maximum.z = std::max(maximum.z, vertex.z);
            }
        }

        const Vector3 center = {(minimum.x + maximum.x) * 0.5f, minimum.y,
                                (minimum.z + maximum.z) * 0.5f};
        const float largestDimension = std::max({maximum.x - minimum.x,
                                                 maximum.y - minimum.y,
                                                 maximum.z - minimum.z});
        if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
        {
            TraceLog(LOG_ERROR, "3MF mesh has invalid dimensions");
            FreeMeshData(mesh);
            return {};
        }

        const float scale = ModelSize / largestDimension;
        for (std::size_t i = 0; i < vertexCount; ++i)
        {
            const std::size_t index = i * 3u;
            mesh.vertices[index] =
                (mesh.vertices[index] - center.x) * scale;
            mesh.vertices[index + 1] =
                (mesh.vertices[index + 1] - center.y) * scale;
            mesh.vertices[index + 2] =
                (mesh.vertices[index + 2] - center.z) * scale;
        }

        modelHeight = (maximum.y - minimum.y) * scale;
        UploadMesh(&mesh, false);
        return LoadModelFromMesh(mesh);
    }
    catch (...)
    {
        TraceLog(LOG_ERROR, "Unable to load 3MF file");
        return {};
    }
}

Model LoadStl(const std::filesystem::path& path, float& modelHeight)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        TraceLog(LOG_ERROR, "Unable to open STL file");
        return {};
    }

    const std::streamoff fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    std::array<char, 84> header{};
    std::uint32_t triangleCount = 0;
    file.read(header.data(), header.size());
    if (file && fileSize >= static_cast<std::streamoff>(header.size()))
    {
        std::memcpy(&triangleCount, header.data() + 80, sizeof(triangleCount));
        const std::uint64_t expectedSize = 84ull + 50ull * triangleCount;
        if (triangleCount > 0 &&
            expectedSize == static_cast<std::uint64_t>(fileSize))
        {
            return LoadBinaryStl(path, modelHeight);
        }
    }

    if (IsAsciiStl(path))
    {
        return LoadAsciiStl(path, modelHeight);
    }
    return LoadBinaryStl(path, modelHeight);
}
}

StlModel::~StlModel()
{
    UnloadStlModel(model_);
}

bool StlModel::Load(const std::filesystem::path& path)
{
    float loadedHeight = 0.0f;
    std::wstring extension = path.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](wchar_t character) {
            return character >= L'A' && character <= L'Z'
                ? static_cast<wchar_t>(character - L'A' + L'a')
                : character;
        });

    Model loadedModel;
    if (extension == L".3mf")
    {
        loadedModel = LoadThreeMf(path, loadedHeight);
    }
    else
    {
        loadedModel = LoadStl(path, loadedHeight);
    }
    if (!IsModelValid(loadedModel))
    {
        return false;
    }

    const BoundingBox bounds = GetModelBoundingBox(loadedModel);
    const Vector3 dimensions = Vector3Subtract(bounds.max, bounds.min);
    UnloadStlModel(model_);
    model_ = loadedModel;
    center_ = Vector3Scale(Vector3Add(bounds.min, bounds.max), 0.5f);
    height_ = loadedHeight;
    size_ = std::max({dimensions.x, dimensions.y, dimensions.z});
    return true;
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

Vector3 StlModel::GetCenter() const
{
    return center_;
}

float StlModel::GetSize() const
{
    return size_;
}
