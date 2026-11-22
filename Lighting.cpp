#include "Lighting.h"

#include "raymath.h"

namespace
{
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
    float illumination = 0.40 + 0.10 * keyLight + 0.50 * cameraLight;
    finalColor = vec4(colDiffuse.rgb * illumination, colDiffuse.a);
}
)GLSL";
}

Lighting::~Lighting()
{
    if (IsShaderValid(shader_))
    {
        UnloadShader(shader_);
    }
}

bool Lighting::Initialize()
{
    shader_ = LoadShaderFromMemory(LightingVertexShader, LightingFragmentShader);
    if (!IsShaderValid(shader_))
    {
        return false;
    }

    cameraPositionLocation_ = GetShaderLocation(shader_, "cameraPosition");
    keyLightDirectionLocation_ = GetShaderLocation(shader_, "keyLightDirection");
    if (cameraPositionLocation_ < 0 || keyLightDirectionLocation_ < 0)
    {
        TraceLog(LOG_ERROR, "Lighting shader is missing a required uniform");
        return false;
    }

    const Vector3 keyLightDirection = Vector3Normalize({-0.5f, 0.85f, -0.7f});
    SetShaderValue(shader_, keyLightDirectionLocation_, &keyLightDirection,
                   SHADER_UNIFORM_VEC3);
    return true;
}

void Lighting::ApplyTo(Model& model) const
{
    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = shader_;
    }
}

void Lighting::SetCameraPosition(Vector3 position) const
{
    SetShaderValue(shader_, cameraPositionLocation_, &position, SHADER_UNIFORM_VEC3);
}
