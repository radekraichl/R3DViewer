#include "ModelLoaderInternal.h"
#include "raymath.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <new>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace ModelLoaderInternal
{
namespace
{
float ReadFloat(const char* data)
{
    float value;
    std::memcpy(&value, data, sizeof(value));
    return value;
}

struct Bounds
{
    Vector3 minimum = {
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()};
    Vector3 maximum = {
        -std::numeric_limits<float>::max(),
        -std::numeric_limits<float>::max(),
        -std::numeric_limits<float>::max()};
    bool valid = true;
};

std::size_t GetWorkerCount(std::size_t itemCount)
{
    constexpr std::size_t ItemsPerWorker = 32768;
    const unsigned int availableWorkers = std::thread::hardware_concurrency();
    const std::size_t hardwareLimit = availableWorkers == 0
        ? 1
        : static_cast<std::size_t>(availableWorkers);
    const std::size_t workLimit =
        (itemCount + ItemsPerWorker - 1) / ItemsPerWorker;
    return std::max<std::size_t>(
        1, std::min(hardwareLimit, workLimit));
}

template <typename Function>
void RunParallelChunks(
    std::size_t itemCount,
    std::size_t workerCount,
    Function&& function)
{
    if (workerCount <= 1)
    {
        function(0, 0, itemCount);
        return;
    }

    const std::size_t baseChunk = itemCount / workerCount;
    const std::size_t remainder = itemCount % workerCount;
    const auto getRange = [baseChunk, remainder](std::size_t worker)
    {
        const std::size_t begin =
            worker * baseChunk + std::min(worker, remainder);
        const std::size_t end =
            begin + baseChunk + (worker < remainder ? 1 : 0);
        return std::pair{begin, end};
    };

    std::vector<std::thread> threads;
    try
    {
        threads.reserve(workerCount - 1);
        for (std::size_t worker = 1; worker < workerCount; ++worker)
        {
            const auto [begin, end] = getRange(worker);
            threads.emplace_back(
                [&function, worker, begin, end]()
                {
                    function(worker, begin, end);
                });
        }
    }
    catch (const std::system_error&)
    {
        for (std::thread& thread : threads)
        {
            thread.join();
        }
        TraceLog(LOG_WARNING, "Unable to start STL worker threads; using serial processing");
        function(0, 0, itemCount);
        return;
    }
    catch (const std::bad_alloc&)
    {
        for (std::thread& thread : threads)
        {
            thread.join();
        }
        TraceLog(LOG_WARNING, "Unable to allocate STL worker threads; using serial processing");
        function(0, 0, itemCount);
        return;
    }

    const auto [begin, end] = getRange(0);
    function(0, begin, end);
    for (std::thread& thread : threads)
    {
        thread.join();
    }
}

Model LoadBinaryStl(std::vector<char>&& fileData, float& modelHeight)
{
    static_assert(std::endian::native == std::endian::little);

    const std::uint64_t fileSize =
        static_cast<std::uint64_t>(fileData.size());
    if (fileSize < 84 || (fileSize - 84) % 50u != 0)
    {
        TraceLog(LOG_ERROR, "Invalid binary STL size");
        return {};
    }

    const std::uint64_t triangleCount64 =
        (fileSize - 84u) / 50u;
    if (triangleCount64 == 0 ||
        triangleCount64 > static_cast<std::uint64_t>(
            std::numeric_limits<int>::max() / 3) ||
        triangleCount64 >
            std::numeric_limits<unsigned int>::max() / (9u * sizeof(float)))
    {
        TraceLog(LOG_ERROR, "Binary STL is too large or contains no triangles");
        return {};
    }

    std::uint32_t triangleCount = 0;
    std::memcpy(&triangleCount, fileData.data() + 80, sizeof(triangleCount));
    if (triangleCount != triangleCount64)
    {
        TraceLog(LOG_ERROR, "Binary STL triangle count does not match file size");
        return {};
    }

    const std::size_t triangleCountSize =
        static_cast<std::size_t>(triangleCount);
    const char* triangles = fileData.data() + 84;
    const std::size_t workerCount = GetWorkerCount(triangleCountSize);
    std::vector<Bounds> partialBounds(workerCount);
    const auto computeBounds =
        [triangles, &partialBounds](std::size_t worker,
                                    std::size_t begin,
                                    std::size_t end)
        {
            Bounds& bounds = partialBounds[worker];
            for (std::size_t i = begin; i < end; ++i)
            {
                const char* triangle = triangles + i * 50u + 12u;
                for (int corner = 0; corner < 3; ++corner)
                {
                    const char* vertex = triangle + corner * 12;
                    const float x = ReadFloat(vertex);
                    const float y = ReadFloat(vertex + 4);
                    const float z = ReadFloat(vertex + 8);
                    if (!std::isfinite(x) ||
                        !std::isfinite(y) ||
                        !std::isfinite(z))
                    {
                        bounds.valid = false;
                        return;
                    }

                    const Vector3 position = {x, z, -y};
                    bounds.minimum.x = std::min(bounds.minimum.x, position.x);
                    bounds.minimum.y = std::min(bounds.minimum.y, position.y);
                    bounds.minimum.z = std::min(bounds.minimum.z, position.z);
                    bounds.maximum.x = std::max(bounds.maximum.x, position.x);
                    bounds.maximum.y = std::max(bounds.maximum.y, position.y);
                    bounds.maximum.z = std::max(bounds.maximum.z, position.z);
                }
            }
        };
    RunParallelChunks(triangleCountSize, workerCount, computeBounds);

    Bounds bounds;
    for (const Bounds& partial : partialBounds)
    {
        if (!partial.valid)
        {
            TraceLog(LOG_ERROR, "Binary STL contains a non-finite vertex");
            return {};
        }
        bounds.minimum.x = std::min(bounds.minimum.x, partial.minimum.x);
        bounds.minimum.y = std::min(bounds.minimum.y, partial.minimum.y);
        bounds.minimum.z = std::min(bounds.minimum.z, partial.minimum.z);
        bounds.maximum.x = std::max(bounds.maximum.x, partial.maximum.x);
        bounds.maximum.y = std::max(bounds.maximum.y, partial.maximum.y);
        bounds.maximum.z = std::max(bounds.maximum.z, partial.maximum.z);
    }

    const Vector3 center = {
        (bounds.minimum.x + bounds.maximum.x) * 0.5f,
        bounds.minimum.y,
        (bounds.minimum.z + bounds.maximum.z) * 0.5f};
    const float largestDimension = std::max({
        bounds.maximum.x - bounds.minimum.x,
        bounds.maximum.y - bounds.minimum.y,
        bounds.maximum.z - bounds.minimum.z});
    if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
    {
        TraceLog(LOG_ERROR, "Binary STL has invalid dimensions");
        return {};
    }

    const float scale = ModelSize / largestDimension;
    Mesh mesh{};
    mesh.triangleCount = static_cast<int>(triangleCount);
    mesh.vertexCount = mesh.triangleCount * 3;
    const unsigned int vertexDataSize =
        static_cast<unsigned int>(triangleCountSize * 9u * sizeof(float));
    mesh.vertices = static_cast<float*>(MemAlloc(vertexDataSize));
    mesh.normals = static_cast<float*>(MemAlloc(vertexDataSize));
    if (mesh.vertices == nullptr || mesh.normals == nullptr)
    {
        TraceLog(LOG_ERROR, "Unable to allocate memory for STL mesh");
        FreeMeshData(mesh);
        return {};
    }

    const auto writeMesh =
        [triangles, &mesh, center, scale](std::size_t,
                                         std::size_t begin,
                                         std::size_t end)
        {
            for (std::size_t i = begin; i < end; ++i)
            {
                const char* triangle = triangles + i * 50u;
                float positions[9]{};
                for (int corner = 0; corner < 3; ++corner)
                {
                    const char* vertex = triangle + 12u + corner * 12;
                    const float x = ReadFloat(vertex);
                    const float y = ReadFloat(vertex + 4);
                    const float z = ReadFloat(vertex + 8);
                    const std::size_t offset =
                        static_cast<std::size_t>(corner) * 3u;
                    positions[offset] = (x - center.x) * scale;
                    positions[offset + 1] = (z - center.y) * scale;
                    positions[offset + 2] = (-y - center.z) * scale;
                }

                Vector3 normal = {
                    ReadFloat(triangle),
                    ReadFloat(triangle + 8),
                    -ReadFloat(triangle + 4)};
                float normalLength = std::sqrt(
                    normal.x * normal.x +
                    normal.y * normal.y +
                    normal.z * normal.z);
                if (std::isfinite(normalLength) && normalLength > 0.000001f)
                {
                    normal = Vector3Scale(normal, 1.0f / normalLength);
                }
                else
                {
                    const Vector3 a = {positions[0], positions[1], positions[2]};
                    const Vector3 b = {positions[3], positions[4], positions[5]};
                    const Vector3 c = {positions[6], positions[7], positions[8]};
                    normal = Vector3CrossProduct(
                        Vector3Subtract(b, a), Vector3Subtract(c, a));
                    normalLength = Vector3Length(normal);
                    if (normalLength > 0.000001f)
                    {
                        normal = Vector3Scale(normal, 1.0f / normalLength);
                    }
                }

                const std::size_t first = i * 9u;
                std::memcpy(mesh.vertices + first, positions, sizeof(positions));
                for (int corner = 0; corner < 3; ++corner)
                {
                    std::memcpy(
                        mesh.normals + first + static_cast<std::size_t>(corner) * 3u,
                        &normal,
                        sizeof(normal));
                }
            }
        };
    RunParallelChunks(triangleCountSize, workerCount, writeMesh);

    modelHeight = (bounds.maximum.y - bounds.minimum.y) * scale;
    std::vector<char>().swap(fileData);
    UploadMesh(&mesh, false);
    return LoadModelFromMesh(mesh);
}

bool IsKeyword(std::string_view value, const char* keyword)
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

class AsciiStlParser
{
public:
    explicit AsciiStlParser(std::string_view input)
        : input_(input)
    {
    }

    bool ReadToken(std::string_view& token)
    {
        while (position_ < input_.size() &&
               std::isspace(static_cast<unsigned char>(input_[position_])))
        {
            ++position_;
        }

        const std::size_t start = position_;
        while (position_ < input_.size() &&
               !std::isspace(static_cast<unsigned char>(input_[position_])))
        {
            ++position_;
        }
        token = input_.substr(start, position_ - start);
        return !token.empty();
    }

    bool ReadFloat(float& value)
    {
        std::string_view token;
        if (!ReadToken(token))
        {
            return false;
        }

        if (token.front() == '+')
        {
            token.remove_prefix(1);
        }
        if (token.empty())
        {
            return false;
        }

        const char* const begin = token.data();
        const char* const end = begin + token.size();
        const std::from_chars_result result =
            std::from_chars(begin, end, value, std::chars_format::general);
        return result.ec == std::errc{} && result.ptr == end;
    }

private:
    std::string_view input_;
    std::size_t position_ = 0;
};

bool IsAsciiStl(std::string_view contents)
{
    AsciiStlParser parser(contents);
    std::string_view firstToken;
    if (!parser.ReadToken(firstToken))
    {
        return false;
    }

    constexpr char Utf8Bom[] = "\xEF\xBB\xBF";
    if (firstToken.compare(0, sizeof(Utf8Bom) - 1, Utf8Bom) == 0)
    {
        firstToken.remove_prefix(sizeof(Utf8Bom) - 1);
    }
    return IsKeyword(firstToken, "solid");
}

struct AsciiTriangle
{
    Vector3 normal{};
    Vector3 vertices[3]{};
};

bool ReadAsciiTriangles(
    std::string_view contents,
    std::vector<AsciiTriangle>& triangles)
{
    AsciiStlParser parser(contents);
    std::string_view token;
    if (!parser.ReadToken(token))
    {
        TraceLog(LOG_ERROR, "ASCII STL file is empty");
        return false;
    }
    constexpr char Utf8Bom[] = "\xEF\xBB\xBF";
    if (token.compare(0, sizeof(Utf8Bom) - 1, Utf8Bom) == 0)
    {
        token.remove_prefix(sizeof(Utf8Bom) - 1);
    }
    if (!IsKeyword(token, "solid"))
    {
        TraceLog(LOG_ERROR, "Invalid ASCII STL header");
        return false;
    }

    bool hasEndSolid = false;
    while (parser.ReadToken(token))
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
        if (!parser.ReadToken(token) || !IsKeyword(token, "normal") ||
            !parser.ReadFloat(triangle.normal.x) ||
            !parser.ReadFloat(triangle.normal.y) ||
            !parser.ReadFloat(triangle.normal.z) ||
            !std::isfinite(triangle.normal.x) || !std::isfinite(triangle.normal.y) ||
            !std::isfinite(triangle.normal.z) ||
            !parser.ReadToken(token) || !IsKeyword(token, "outer") ||
            !parser.ReadToken(token) || !IsKeyword(token, "loop"))
        {
            TraceLog(LOG_ERROR, "Invalid ASCII STL facet");
            return false;
        }

        for (Vector3& vertex : triangle.vertices)
        {
            if (!parser.ReadToken(token) || !IsKeyword(token, "vertex") ||
                !parser.ReadFloat(vertex.x) ||
                !parser.ReadFloat(vertex.y) ||
                !parser.ReadFloat(vertex.z) ||
                !std::isfinite(vertex.x) || !std::isfinite(vertex.y) ||
                !std::isfinite(vertex.z))
            {
                TraceLog(LOG_ERROR, "Invalid ASCII STL vertex");
                return false;
            }
        }

        if (!parser.ReadToken(token) || !IsKeyword(token, "endloop") ||
            !parser.ReadToken(token) || !IsKeyword(token, "endfacet"))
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

    if (!hasEndSolid || triangles.empty())
    {
        TraceLog(LOG_ERROR, "Incomplete or empty ASCII STL file");
        return false;
    }
    return true;
}

Model LoadAsciiStl(std::vector<char>&& fileData, float& modelHeight)
{
    std::vector<AsciiTriangle> triangles;
    const std::string_view contents = fileData.empty()
        ? std::string_view{}
        : std::string_view(fileData.data(), fileData.size());
    if (!ReadAsciiTriangles(contents, triangles))
    {
        return {};
    }
    std::vector<char>().swap(fileData);

    const std::size_t vertexCount = triangles.size() * 3;
    const std::size_t vertexDataSize = vertexCount * 3 * sizeof(float);
    if (vertexDataSize > std::numeric_limits<unsigned int>::max())
    {
        TraceLog(LOG_ERROR, "ASCII STL mesh is too large");
        return {};
    }

    const std::size_t triangleCount = triangles.size();
    const std::size_t workerCount = GetWorkerCount(triangleCount);
    std::vector<Bounds> partialBounds(workerCount);
    const auto computeBounds =
        [&triangles, &partialBounds](std::size_t worker,
                                     std::size_t begin,
                                     std::size_t end)
        {
            Bounds& bounds = partialBounds[worker];
            for (std::size_t i = begin; i < end; ++i)
            {
                for (const Vector3& source : triangles[i].vertices)
                {
                    const Vector3 position = {source.x, source.z, -source.y};
                    bounds.minimum.x = std::min(bounds.minimum.x, position.x);
                    bounds.minimum.y = std::min(bounds.minimum.y, position.y);
                    bounds.minimum.z = std::min(bounds.minimum.z, position.z);
                    bounds.maximum.x = std::max(bounds.maximum.x, position.x);
                    bounds.maximum.y = std::max(bounds.maximum.y, position.y);
                    bounds.maximum.z = std::max(bounds.maximum.z, position.z);
                }
            }
        };
    RunParallelChunks(triangleCount, workerCount, computeBounds);

    Bounds bounds;
    for (const Bounds& partial : partialBounds)
    {
        bounds.minimum.x = std::min(bounds.minimum.x, partial.minimum.x);
        bounds.minimum.y = std::min(bounds.minimum.y, partial.minimum.y);
        bounds.minimum.z = std::min(bounds.minimum.z, partial.minimum.z);
        bounds.maximum.x = std::max(bounds.maximum.x, partial.maximum.x);
        bounds.maximum.y = std::max(bounds.maximum.y, partial.maximum.y);
        bounds.maximum.z = std::max(bounds.maximum.z, partial.maximum.z);
    }

    const Vector3 center = {
        (bounds.minimum.x + bounds.maximum.x) * 0.5f,
        bounds.minimum.y,
        (bounds.minimum.z + bounds.maximum.z) * 0.5f};
    const float largestDimension = std::max({bounds.maximum.x - bounds.minimum.x,
                                             bounds.maximum.y - bounds.minimum.y,
                                             bounds.maximum.z - bounds.minimum.z});
    if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
    {
        TraceLog(LOG_ERROR, "ASCII STL has invalid dimensions");
        return {};
    }

    const float scale = ModelSize / largestDimension;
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

    const auto writeMesh =
        [&triangles, &mesh, center, scale](std::size_t,
                                           std::size_t begin,
                                           std::size_t end)
        {
            for (std::size_t triangleIndex = begin;
                 triangleIndex < end;
                 ++triangleIndex)
            {
                const AsciiTriangle& triangle = triangles[triangleIndex];
                const std::size_t first = triangleIndex * 9;
                Vector3 normal = {
                    triangle.normal.x, triangle.normal.z, -triangle.normal.y};
                for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
                {
                    const Vector3 source = triangle.vertices[vertexIndex];
                    const std::size_t index =
                        first + static_cast<std::size_t>(vertexIndex) * 3;
                    mesh.vertices[index] = (source.x - center.x) * scale;
                    mesh.vertices[index + 1] = (source.z - center.y) * scale;
                    mesh.vertices[index + 2] = (-source.y - center.z) * scale;
                }

                float normalLength = Vector3Length(normal);
                if (std::isfinite(normalLength) && normalLength > 0.000001f)
                {
                    normal = Vector3Scale(normal, 1.0f / normalLength);
                }
                else
                {
                    const Vector3 a = {mesh.vertices[first], mesh.vertices[first + 1],
                                       mesh.vertices[first + 2]};
                    const Vector3 b = {mesh.vertices[first + 3], mesh.vertices[first + 4],
                                       mesh.vertices[first + 5]};
                    const Vector3 c = {mesh.vertices[first + 6], mesh.vertices[first + 7],
                                       mesh.vertices[first + 8]};
                    normal = Vector3CrossProduct(
                        Vector3Subtract(b, a), Vector3Subtract(c, a));
                    normalLength = Vector3Length(normal);
                    if (normalLength > 0.000001f)
                    {
                        normal = Vector3Scale(normal, 1.0f / normalLength);
                    }
                }

                for (int vertexIndex = 0; vertexIndex < 3; ++vertexIndex)
                {
                    const std::size_t index =
                        first + static_cast<std::size_t>(vertexIndex) * 3;
                    mesh.normals[index] = normal.x;
                    mesh.normals[index + 1] = normal.y;
                    mesh.normals[index + 2] = normal.z;
                }
            }
        };
    RunParallelChunks(triangleCount, workerCount, writeMesh);

    modelHeight = (bounds.maximum.y - bounds.minimum.y) * scale;
    UploadMesh(&mesh, false);
    return LoadModelFromMesh(mesh);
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
    if (fileSize < 0 ||
        static_cast<std::uint64_t>(fileSize) >
            static_cast<std::uint64_t>(
                std::numeric_limits<std::streamsize>::max()) ||
        static_cast<std::uint64_t>(fileSize) >
            std::vector<char>().max_size())
    {
        TraceLog(LOG_ERROR, "STL file is too large or has an invalid size");
        return {};
    }

    std::vector<char> fileData;
    try
    {
        fileData.resize(static_cast<std::size_t>(fileSize));
    }
    catch (const std::bad_alloc&)
    {
        TraceLog(LOG_ERROR, "Unable to allocate memory for STL input");
        return {};
    }

    file.seekg(0, std::ios::beg);
    if (!fileData.empty())
    {
        file.read(
            fileData.data(),
            static_cast<std::streamsize>(fileData.size()));
    }
    if (!file)
    {
        TraceLog(LOG_ERROR, "Unable to read STL file");
        return {};
    }

    if (fileData.size() >= 84)
    {
        std::uint32_t triangleCount = 0;
        std::memcpy(&triangleCount, fileData.data() + 80, sizeof(triangleCount));
        const std::uint64_t expectedSize = 84ull + 50ull * triangleCount;
        if (triangleCount > 0 &&
            expectedSize == fileData.size())
        {
            return LoadBinaryStl(std::move(fileData), modelHeight);
        }
    }

    const std::string_view contents = fileData.empty()
        ? std::string_view{}
        : std::string_view(fileData.data(), fileData.size());
    if (IsAsciiStl(contents))
    {
        return LoadAsciiStl(std::move(fileData), modelHeight);
    }
    return LoadBinaryStl(std::move(fileData), modelHeight);
}
}
