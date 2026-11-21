#pragma push_macro("_CRT_SECURE_NO_WARNINGS")
#define _CRT_SECURE_NO_WARNINGS
#include "raylib.h"
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4267)
#endif
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#undef RAYGUI_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#pragma pop_macro("_CRT_SECURE_NO_WARNINGS")
#include "raymath.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>

namespace
{
constexpr float ModelSize = 2.4f;
constexpr float ToolbarHeight = 52.0f;

void FreeMeshData(Mesh& mesh)
{
    MemFree(mesh.vertices);
    MemFree(mesh.normals);
}

constexpr const char* LightingVertexShader = R"GLSL(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragPosition;
out vec3 fragNormal;

void main()
{
    vec4 worldPosition = matModel * vec4(vertexPosition, 1.0);
    fragPosition = worldPosition.xyz;
    fragNormal = normalize(mat3(transpose(inverse(matModel))) * vertexNormal);
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

constexpr const char* LightingFragmentShader = R"GLSL(#version 330
in vec3 fragPosition;
in vec3 fragNormal;

uniform vec3 cameraPosition;
uniform vec3 keyLightDirection;
uniform vec4 colDiffuse;

out vec4 finalColor;

void main()
{
    vec3 normal = normalize(fragNormal);
    vec3 viewDirection = normalize(cameraPosition - fragPosition);
    float keyLight = max(dot(normal, normalize(keyLightDirection)), 0.0);
    float cameraLight = max(dot(normal, viewDirection), 0.0);
    float illumination = 0.40 + 0.35 * keyLight + 0.25 * cameraLight;
    finalColor = vec4(colDiffuse.rgb * illumination, colDiffuse.a);
}
)GLSL";

float ReadFloat(const char* data)
{
    float value;
    std::memcpy(&value, data, sizeof(value));
    return value;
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

    const Vector3 center = { (minimum.x + maximum.x) * 0.5f, minimum.y,
                             (minimum.z + maximum.z) * 0.5f };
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

int main()
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1000, 700, "STL Viewer - 3D Benchy");
    SetTargetFPS(60);

    const std::string modelPath = std::string(GetApplicationDirectory()) + "3d_benchy.stl";
    float modelHeight = 0.0f;
    Model model = LoadBinaryStl(modelPath.c_str(), modelHeight);
    if (!IsModelValid(model))
    {
        CloseWindow();
        return 1;
    }

    Shader lightingShader = LoadShaderFromMemory(LightingVertexShader, LightingFragmentShader);
    if (!IsShaderValid(lightingShader))
    {
        UnloadModel(model);
        CloseWindow();
        return 1;
    }

    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = lightingShader;
    }

    const int cameraPositionLocation = GetShaderLocation(lightingShader, "cameraPosition");
    const int keyLightDirectionLocation = GetShaderLocation(lightingShader, "keyLightDirection");
    if (cameraPositionLocation < 0 || keyLightDirectionLocation < 0)
    {
        TraceLog(LOG_ERROR, "Lighting shader is missing a required uniform");
        UnloadModel(model);
        UnloadShader(lightingShader);
        CloseWindow();
        return 1;
    }

    const Vector3 keyLightDirection = Vector3Normalize({-0.5f, 0.85f, -0.7f});
    SetShaderValue(lightingShader, keyLightDirectionLocation, &keyLightDirection,
                   SHADER_UNIFORM_VEC3);

    Camera3D camera = {};
    camera.target = {0.0f, modelHeight * 0.5f, 0.0f};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    const Vector3 initialOffset = {3.0f, 2.2f, 3.2f};
    float cameraDistance = Vector3Length(initialOffset);
    float cameraYaw = std::atan2(initialOffset.x, initialOffset.z);
    float cameraPitch = std::asin(initialOffset.y / cameraDistance);
    camera.position = Vector3Add(camera.target, initialOffset);
    bool showFloor = true;
    bool cameraDragging = false;
    bool cameraPanning = false;

    GuiSetStyle(DEFAULT, TEXT_SIZE, 16);

    while (!WindowShouldClose())
    {
        const Rectangle toolbarBounds = {0.0f, 0.0f, static_cast<float>(GetScreenWidth()),
                                          ToolbarHeight};
        const Rectangle floorControlBounds = {16.0f, 8.0f, 144.0f, 40.0f};
        const Rectangle floorSwitchBounds = {104.0f, 14.0f, 48.0f, 24.0f};
        const Vector2 mousePosition = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            cameraDragging = !CheckCollisionPointRec(mousePosition, toolbarBounds);
            cameraPanning = false;
            if (CheckCollisionPointRec(mousePosition, floorControlBounds))
            {
                showFloor = !showFloor;
            }
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            cameraPanning = !CheckCollisionPointRec(mousePosition, toolbarBounds);
            cameraDragging = false;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            cameraDragging = false;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
        {
            cameraPanning = false;
        }

        if (cameraDragging)
        {
            const Vector2 mouseDelta = GetMouseDelta();
            cameraYaw -= mouseDelta.x * 0.005f;
            cameraPitch = std::clamp(cameraPitch + mouseDelta.y * 0.005f, -1.45f, 1.45f);
        }

        if (cameraPanning)
        {
            const Vector2 mouseDelta = GetMouseDelta();
            const Vector3 viewDirection = Vector3Normalize(
                Vector3Subtract(camera.target, camera.position));
            const Vector3 cameraRight = Vector3Normalize(
                Vector3CrossProduct(viewDirection, camera.up));
            const Vector3 cameraUp = Vector3Normalize(
                Vector3CrossProduct(cameraRight, viewDirection));
            const float screenHeight = static_cast<float>(std::max(GetScreenHeight(), 1));
            const float panScale = 2.0f * cameraDistance *
                                   std::tan(camera.fovy * DEG2RAD * 0.5f) / screenHeight;
            const Vector3 pan = Vector3Add(
                Vector3Scale(cameraRight, -mouseDelta.x * panScale),
                Vector3Scale(cameraUp, mouseDelta.y * panScale));
            camera.target = Vector3Add(camera.target, pan);
        }

        if (!CheckCollisionPointRec(mousePosition, toolbarBounds))
        {
            cameraDistance = std::clamp(cameraDistance * std::pow(0.9f, GetMouseWheelMove()),
                                        1.5f, 10.0f);
        }
        const float horizontalDistance = cameraDistance * std::cos(cameraPitch);
        camera.position = {
            camera.target.x + horizontalDistance * std::sin(cameraYaw),
            camera.target.y + cameraDistance * std::sin(cameraPitch),
            camera.target.z + horizontalDistance * std::cos(cameraYaw)
        };
        SetShaderValue(lightingShader, cameraPositionLocation, &camera.position,
                       SHADER_UNIFORM_VEC3);

        BeginDrawing();
        ClearBackground({28, 30, 36, 255});

        BeginMode3D(camera);
        if (showFloor)
        {
            DrawGrid(10, 0.25f);
            DrawCircle3D({0.0f, 0.006f, 0.0f}, 0.82f, {1.0f, 0.0f, 0.0f}, 90.0f,
                         {8, 10, 14, 52});
            DrawCircle3D({0.0f, 0.008f, 0.0f}, 0.58f, {1.0f, 0.0f, 0.0f}, 90.0f,
                         {8, 10, 14, 36});
        }
        DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, {255, 238, 210, 255});
        EndMode3D();

        DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(ToolbarHeight),
                      {34, 37, 44, 255});
        DrawLine(0, static_cast<int>(ToolbarHeight) - 1, GetScreenWidth(),
                 static_cast<int>(ToolbarHeight) - 1, {65, 69, 76, 255});
        GuiLabel({20.0f, 12.0f, 78.0f, 28.0f}, "Podlaha");
        DrawRectangleRounded(floorSwitchBounds, 1.0f, 8,
                             showFloor ? Color{64, 160, 120, 255} : Color{90, 95, 105, 255});
        const float knobCenterX = showFloor
            ? floorSwitchBounds.x + floorSwitchBounds.width - floorSwitchBounds.height * 0.5f
            : floorSwitchBounds.x + floorSwitchBounds.height * 0.5f;
        DrawCircleV({knobCenterX, floorSwitchBounds.y + floorSwitchBounds.height * 0.5f},
                    floorSwitchBounds.height * 0.42f, RAYWHITE);

        EndDrawing();
    }

    UnloadModel(model);
    UnloadShader(lightingShader);
    CloseWindow();
    return 0;
}
