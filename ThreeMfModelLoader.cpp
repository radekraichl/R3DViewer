#include "ModelLoaderInternal.h"

#include "ApplicationPaths.h"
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
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "lib3mf.lib")

namespace ModelLoaderInternal
{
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

struct ThreeMfSourceFingerprint
{
    std::uint64_t size = 0;
    std::int64_t modifiedTime = 0;

    bool operator==(const ThreeMfSourceFingerprint&) const = default;
};

constexpr std::array<char, 8> ThreeMfCacheMagic = {
    'R', '3', 'D', 'M', 'F', 'C', '2', '\0'
};
constexpr std::uint32_t ThreeMfCacheVersion = 2;
constexpr std::uint64_t ThreeMfCacheHeaderSize =
    ThreeMfCacheMagic.size() + sizeof(ThreeMfCacheVersion) +
    sizeof(ThreeMfSourceFingerprint::size) +
    sizeof(ThreeMfSourceFingerprint::modifiedTime) +
    sizeof(std::uint32_t) +
    sizeof(std::uint64_t) + sizeof(float);

bool GetThreeMfCacheLocation(
    const std::filesystem::path& modelPath,
    std::wstring& sourceIdentity,
    std::filesystem::path& cachePath)
{
    static_assert(sizeof(wchar_t) == 2);

    std::error_code error;
    const std::filesystem::path absolutePath =
        std::filesystem::absolute(modelPath, error);
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to resolve model path for 3MF cache");
        return false;
    }

    sourceIdentity = absolutePath.lexically_normal().wstring();
    if (sourceIdentity.empty() || sourceIdentity.size() > 32767)
    {
        TraceLog(LOG_WARNING, "Model path is too long for 3MF cache");
        return false;
    }

    constexpr std::uint64_t FnvOffsetBasis = 14695981039346656037ull;
    constexpr std::uint64_t FnvPrime = 1099511628211ull;
    std::uint64_t pathHash = FnvOffsetBasis;
    for (const wchar_t character : sourceIdentity)
    {
        const std::uint16_t codeUnit = static_cast<std::uint16_t>(character);
        pathHash = (pathHash ^ (codeUnit & 0xffu)) * FnvPrime;
        pathHash = (pathHash ^ (codeUnit >> 8u)) * FnvPrime;
    }

    constexpr wchar_t HexDigits[] = L"0123456789abcdef";
    std::wstring hashText(16, L'0');
    for (std::size_t i = 0; i < hashText.size(); ++i)
    {
        hashText[hashText.size() - i - 1] = HexDigits[pathHash & 0xfu];
        pathHash >>= 4u;
    }

    std::filesystem::path settingsDirectory;
    if (!ApplicationPaths::GetSettingsDirectory(settingsDirectory))
    {
        TraceLog(LOG_WARNING, "Unable to locate the 3MF cache directory");
        return false;
    }
    std::filesystem::create_directories(settingsDirectory, error);
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to create the 3MF cache directory");
        return false;
    }

    cachePath = settingsDirectory /
        (L"3mf-" + hashText + L".r3dviewer.cache");
    return true;
}

bool GetThreeMfSourceFingerprint(
    const std::filesystem::path& path,
    ThreeMfSourceFingerprint& fingerprint)
{
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error)
    {
        return false;
    }

    const std::filesystem::file_time_type modifiedTime =
        std::filesystem::last_write_time(path, error);
    if (error)
    {
        return false;
    }

    fingerprint.size = static_cast<std::uint64_t>(size);
    fingerprint.modifiedTime = static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            modifiedTime.time_since_epoch()).count());
    return true;
}

bool TryReadThreeMfCache(
    const std::filesystem::path& cachePath,
    const ThreeMfSourceFingerprint& source,
    const std::wstring& sourceIdentity,
    Mesh& mesh,
    float& modelHeight)
{
    static_assert(std::endian::native == std::endian::little);
    static_assert(sizeof(float) == 4);
    static_assert(sizeof(wchar_t) == 2);

    std::error_code error;
    if (!std::filesystem::exists(cachePath, error) || error)
    {
        return false;
    }

    std::ifstream cache(cachePath, std::ios::binary | std::ios::ate);
    if (!cache)
    {
        TraceLog(LOG_WARNING, "Unable to open 3MF geometry cache");
        return false;
    }

    const std::streamoff cacheSize = cache.tellg();
    cache.seekg(0, std::ios::beg);
    std::array<char, ThreeMfCacheMagic.size()> magic{};
    std::uint32_t version = 0;
    ThreeMfSourceFingerprint cachedSource{};
    std::uint32_t cachedPathLength = 0;
    std::uint64_t triangleCount = 0;
    float cachedHeight = 0.0f;
    cache.read(magic.data(), magic.size());
    cache.read(reinterpret_cast<char*>(&version), sizeof(version));
    cache.read(reinterpret_cast<char*>(&cachedSource.size), sizeof(cachedSource.size));
    cache.read(reinterpret_cast<char*>(&cachedSource.modifiedTime),
               sizeof(cachedSource.modifiedTime));
    cache.read(reinterpret_cast<char*>(&cachedPathLength),
               sizeof(cachedPathLength));
    cache.read(reinterpret_cast<char*>(&triangleCount), sizeof(triangleCount));
    cache.read(reinterpret_cast<char*>(&cachedHeight), sizeof(cachedHeight));
    if (!cache || magic != ThreeMfCacheMagic ||
        version != ThreeMfCacheVersion || cachedSource != source ||
        cachedPathLength == 0 || cachedPathLength > 32767)
    {
        return false;
    }

    std::wstring cachedIdentity(cachedPathLength, L'\0');
    cache.read(reinterpret_cast<char*>(cachedIdentity.data()),
               cachedPathLength * sizeof(wchar_t));
    if (!cache || cachedIdentity != sourceIdentity)
    {
        return false;
    }

    if (triangleCount == 0 ||
        triangleCount >
            static_cast<std::uint64_t>(std::numeric_limits<int>::max() / 3) ||
        triangleCount >
            std::numeric_limits<unsigned int>::max() / (9u * sizeof(float)) ||
        !std::isfinite(cachedHeight) || cachedHeight < 0.0f)
    {
        TraceLog(LOG_WARNING, "Invalid 3MF geometry cache header");
        return false;
    }

    const std::uint64_t vertexDataSize = triangleCount * 9u * sizeof(float);
    const std::uint64_t expectedSize =
        ThreeMfCacheHeaderSize +
        static_cast<std::uint64_t>(cachedPathLength) * sizeof(wchar_t) +
        2u * vertexDataSize;
    if (cacheSize < 0 ||
        static_cast<std::uint64_t>(cacheSize) != expectedSize)
    {
        TraceLog(LOG_WARNING, "Invalid 3MF geometry cache size");
        return false;
    }

    mesh.triangleCount = static_cast<int>(triangleCount);
    mesh.vertexCount = mesh.triangleCount * 3;
    const unsigned int allocationSize =
        static_cast<unsigned int>(vertexDataSize);
    mesh.vertices = static_cast<float*>(MemAlloc(allocationSize));
    mesh.normals = static_cast<float*>(MemAlloc(allocationSize));
    if (mesh.vertices == nullptr || mesh.normals == nullptr)
    {
        TraceLog(LOG_WARNING, "Unable to allocate memory for 3MF geometry cache");
        FreeMeshData(mesh);
        return false;
    }

    cache.read(reinterpret_cast<char*>(mesh.vertices), allocationSize);
    cache.read(reinterpret_cast<char*>(mesh.normals), allocationSize);
    if (!cache)
    {
        TraceLog(LOG_WARNING, "Unable to read 3MF geometry cache");
        FreeMeshData(mesh);
        return false;
    }

    const std::size_t floatCount =
        static_cast<std::size_t>(mesh.vertexCount) * 3u;
    for (std::size_t i = 0; i < floatCount; ++i)
    {
        if (!std::isfinite(mesh.vertices[i]) || !std::isfinite(mesh.normals[i]))
        {
            TraceLog(LOG_WARNING, "3MF geometry cache contains non-finite data");
            FreeMeshData(mesh);
            return false;
        }
    }

    modelHeight = cachedHeight;
    return true;
}

void WriteThreeMfCache(
    const std::filesystem::path& sourcePath,
    const std::filesystem::path& cachePath,
    const ThreeMfSourceFingerprint& source,
    const std::wstring& sourceIdentity,
    const Mesh& mesh,
    float modelHeight)
{
    static_assert(sizeof(wchar_t) == 2);

    ThreeMfSourceFingerprint currentSource{};
    if (!GetThreeMfSourceFingerprint(sourcePath, currentSource) ||
        currentSource != source)
    {
        TraceLog(LOG_WARNING, "3MF source changed while loading; cache was skipped");
        return;
    }

    const std::filesystem::path temporaryPath = cachePath.wstring() + L".tmp";
    std::ofstream cache(temporaryPath, std::ios::binary | std::ios::trunc);
    if (!cache)
    {
        TraceLog(LOG_WARNING, "Unable to create 3MF geometry cache");
        return;
    }

    const std::uint64_t triangleCount =
        static_cast<std::uint64_t>(mesh.triangleCount);
    const std::uint32_t sourcePathLength =
        static_cast<std::uint32_t>(sourceIdentity.size());
    const std::size_t allocationSize =
        static_cast<std::size_t>(mesh.vertexCount) * 3u * sizeof(float);
    cache.write(ThreeMfCacheMagic.data(), ThreeMfCacheMagic.size());
    cache.write(reinterpret_cast<const char*>(&ThreeMfCacheVersion),
                sizeof(ThreeMfCacheVersion));
    cache.write(reinterpret_cast<const char*>(&source.size), sizeof(source.size));
    cache.write(reinterpret_cast<const char*>(&source.modifiedTime),
                sizeof(source.modifiedTime));
    cache.write(reinterpret_cast<const char*>(&sourcePathLength),
                sizeof(sourcePathLength));
    cache.write(reinterpret_cast<const char*>(&triangleCount), sizeof(triangleCount));
    cache.write(reinterpret_cast<const char*>(&modelHeight), sizeof(modelHeight));
    cache.write(reinterpret_cast<const char*>(sourceIdentity.data()),
                sourcePathLength * sizeof(wchar_t));
    cache.write(reinterpret_cast<const char*>(mesh.vertices), allocationSize);
    cache.write(reinterpret_cast<const char*>(mesh.normals), allocationSize);
    cache.close();
    if (!cache)
    {
        TraceLog(LOG_WARNING, "Unable to write 3MF geometry cache");
        std::error_code cleanupError;
        std::filesystem::remove(temporaryPath, cleanupError);
        return;
    }

    std::error_code error;
    std::filesystem::rename(temporaryPath, cachePath, error);
    if (error)
    {
        error.clear();
        std::filesystem::remove(cachePath, error);
        if (!error)
        {
            std::filesystem::rename(temporaryPath, cachePath, error);
        }
    }
    if (error)
    {
        TraceLog(LOG_WARNING, "Unable to replace 3MF geometry cache");
        std::error_code cleanupError;
        std::filesystem::remove(temporaryPath, cleanupError);
    }
}

struct ThreeMfMeshInstance
{
    Lib3MF::PMeshObject mesh;
    Lib3MF::sTransform transform;
    std::size_t triangleCount = 0;
};

bool CollectThreeMfMeshes(
    const Lib3MF::PObject& object,
    const Lib3MF::sTransform& transform,
    std::vector<ThreeMfMeshInstance>& meshes)
{
    if (!object)
    {
        return true;
    }

    if (auto mesh = std::dynamic_pointer_cast<Lib3MF::CMeshObject>(object))
    {
        meshes.push_back({std::move(mesh), transform, 0});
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
            if (!CollectThreeMfMeshes(
                    component->GetObjectResource(),
                    combined,
                    meshes))
            {
                return false;
            }
        }
        return true;
    }

    return true;
}
}
Model LoadThreeMf(const std::filesystem::path& path, float& modelHeight)
{
    try
    {
        ThreeMfSourceFingerprint source{};
        std::wstring sourceIdentity;
        std::filesystem::path cachePath;
        const bool canCache =
            GetThreeMfSourceFingerprint(path, source) &&
            GetThreeMfCacheLocation(path, sourceIdentity, cachePath);
        Mesh cachedMesh{};
        if (canCache &&
            TryReadThreeMfCache(
                cachePath, source, sourceIdentity, cachedMesh, modelHeight))
        {
            TraceLog(LOG_INFO, "Loaded 3MF geometry from cache");
            UploadMesh(&cachedMesh, false);
            return LoadModelFromMesh(cachedMesh);
        }

        static const Lib3MF::PWrapper wrapper =
            Lib3MF::CWrapper::loadLibrary();
        const Lib3MF::PModel model = wrapper->CreateModel();
        const Lib3MF::PReader reader = model->QueryReader("3mf");
        reader->ReadFromFile(path.string());

        std::vector<ThreeMfMeshInstance> meshes;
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
            if (!CollectThreeMfMeshes(
                    buildItem->GetObjectResource(),
                    transform,
                    meshes))
            {
                TraceLog(LOG_ERROR, "Invalid geometry in 3MF file");
                return {};
            }
        }

        std::size_t triangleCount = 0;
        for (ThreeMfMeshInstance& meshInstance : meshes)
        {
            meshInstance.triangleCount = meshInstance.mesh->GetTriangleCount();
            if (meshInstance.triangleCount >
                std::numeric_limits<std::size_t>::max() - triangleCount)
            {
                TraceLog(LOG_ERROR, "3MF mesh has too many triangles");
                return {};
            }
            triangleCount += meshInstance.triangleCount;
        }

        if (triangleCount == 0)
        {
            TraceLog(LOG_ERROR, "3MF file contains no mesh geometry");
            return {};
        }
        if (triangleCount >
            static_cast<std::size_t>(std::numeric_limits<int>::max() / 3))
        {
            TraceLog(LOG_ERROR, "3MF mesh has too many triangles");
            return {};
        }
        const std::size_t vertexCount = triangleCount * 3u;
        if (triangleCount >
            std::numeric_limits<unsigned int>::max() / (9u * sizeof(float)))
        {
            TraceLog(LOG_ERROR, "3MF mesh is too large");
            return {};
        }

        const unsigned int allocationSize =
            static_cast<unsigned int>(vertexCount * 3u * sizeof(float));
        Mesh mesh{};
        mesh.triangleCount = static_cast<int>(triangleCount);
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

        std::size_t triangleOffset = 0;
        for (ThreeMfMeshInstance& meshInstance : meshes)
        {
            if (meshInstance.triangleCount == 0)
            {
                continue;
            }

            std::vector<Lib3MF::sPosition> vertices;
            std::vector<Lib3MF::sTriangle> indices;
            meshInstance.mesh->GetVertices(vertices);
            meshInstance.mesh->GetTriangleIndices(indices);
            if (vertices.empty() || indices.size() != meshInstance.triangleCount)
            {
                TraceLog(LOG_ERROR, "Invalid geometry in 3MF file");
                FreeMeshData(mesh);
                return {};
            }

            for (Lib3MF::sPosition& vertex : vertices)
            {
                const Vector3 transformed = Transform3MfPosition(
                    vertex, meshInstance.transform);
                vertex.m_Coordinates[0] = transformed.x;
                vertex.m_Coordinates[1] = transformed.y;
                vertex.m_Coordinates[2] = transformed.z;
            }

            for (std::size_t localTriangleIndex = 0;
                 localTriangleIndex < indices.size();
                 ++localTriangleIndex)
            {
                Vector3 triangleVertices[3]{};
                const Lib3MF::sTriangle& triangle = indices[localTriangleIndex];
                for (int corner = 0; corner < 3; ++corner)
                {
                    const Lib3MF_uint32 vertexIndex = triangle.m_Indices[corner];
                    if (vertexIndex >= vertices.size())
                    {
                        TraceLog(LOG_ERROR, "Invalid geometry in 3MF file");
                        FreeMeshData(mesh);
                        return {};
                    }

                    const Lib3MF::sPosition& source = vertices[vertexIndex];
                    const Vector3 vertex = {
                        source.m_Coordinates[0],
                        source.m_Coordinates[2],
                        -source.m_Coordinates[1]};
                    if (!std::isfinite(vertex.x) ||
                        !std::isfinite(vertex.y) ||
                        !std::isfinite(vertex.z))
                    {
                        TraceLog(LOG_ERROR, "3MF mesh contains non-finite vertices");
                        FreeMeshData(mesh);
                        return {};
                    }
                    triangleVertices[corner] = vertex;
                }

                const Vector3 normalSource = Vector3CrossProduct(
                    Vector3Subtract(triangleVertices[1], triangleVertices[0]),
                    Vector3Subtract(triangleVertices[2], triangleVertices[0]));
                const float normalLength = Vector3Length(normalSource);
                const Vector3 normal = normalLength > 0.000001f
                    ? Vector3Scale(normalSource, 1.0f / normalLength)
                    : Vector3{};
                for (int corner = 0; corner < 3; ++corner)
                {
                    const Vector3 vertex = triangleVertices[corner];
                    const std::size_t index =
                        ((triangleOffset + localTriangleIndex) * 3u +
                         static_cast<std::size_t>(corner)) * 3u;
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
            triangleOffset += indices.size();
        }

        if (triangleOffset != triangleCount)
        {
            TraceLog(LOG_ERROR, "Invalid geometry in 3MF file");
            FreeMeshData(mesh);
            return {};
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
        if (canCache)
        {
            WriteThreeMfCache(
                path, cachePath, source, sourceIdentity, mesh, modelHeight);
        }
        UploadMesh(&mesh, false);
        return LoadModelFromMesh(mesh);
    }
    catch (...)
    {
        TraceLog(LOG_ERROR, "Unable to load 3MF file");
        return {};
    }
}
}
