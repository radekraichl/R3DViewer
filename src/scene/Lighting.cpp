#include "Lighting.h"
#include "../app/Config.h"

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
uniform float brightness;
uniform float ambient;
uniform float specularStrength;
uniform vec4 colDiffuse;

out vec4 finalColor;

void main()
{
    vec3 normal = normalize(fragNormal);
    vec3 viewDirection = normalize(cameraPosition - fragPosition);
    vec3 keyDirection = normalize(keyLightDirection);
    float keyLight = max(dot(normal, keyDirection), 0.0);
    float cameraLight = max(dot(normal, viewDirection), 0.0);
    float illumination = ambient + ((1.0 - ambient) / 0.65) *
        (0.25 * keyLight + 0.40 * cameraLight);
    float adjustedIllumination = brightness <= 1.0
        ? illumination * brightness
        : mix(illumination, 1.0, brightness - 1.0);
    vec3 reflectedLight = reflect(-keyDirection, normal);
    float highlight = specularStrength * keyLight *
        pow(max(dot(reflectedLight, viewDirection), 0.0), 24.0);
    vec3 shadedColor = colDiffuse.rgb * adjustedIllumination;
    finalColor = vec4(mix(shadedColor, vec3(1.0), highlight), colDiffuse.a);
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
	brightnessLocation_ = GetShaderLocation(shader_, "brightness");
	ambientLocation_ = GetShaderLocation(shader_, "ambient");
	const int specularStrengthLocation = GetShaderLocation(shader_, "specularStrength");
	if (cameraPositionLocation_ < 0 || keyLightDirectionLocation_ < 0 ||
		brightnessLocation_ < 0 || ambientLocation_ < 0 || specularStrengthLocation < 0)
	{
		TraceLog(LOG_ERROR, "Lighting shader is missing a required uniform");
		return false;
	}

	static_assert(LIGHTING_SPECULAR_STRENGTH >= 0.0f && LIGHTING_SPECULAR_STRENGTH <= 1.0f);
	SetShaderValue(shader_, specularStrengthLocation, &LIGHTING_SPECULAR_STRENGTH, SHADER_UNIFORM_FLOAT);
	return true;
}

void Lighting::ApplyTo(Model& model) const
{
	for (int i = 0; i < model.materialCount; ++i)
	{
		model.materials[i].shader = shader_;
	}
}

void Lighting::SetCamera(const Camera3D& camera, float angleOffset, float elevationOffset) const
{
	const Vector3 back = Vector3Normalize(Vector3Subtract(camera.position, camera.target));
	const Vector3 right = Vector3Normalize(Vector3CrossProduct(camera.up, back));
	const Vector3 up = Vector3CrossProduct(back, right);
	Vector3 keyLightDirection = back;

	if (angleOffset != DEFAULT_LIGHTING_ANGLE_OFFSET)
	{
		keyLightDirection = Vector3RotateByAxisAngle(keyLightDirection, up, angleOffset * DEG2RAD);
	}

	if (elevationOffset != DEFAULT_LIGHTING_ELEVATION_OFFSET)
	{
		const Vector3 elevationAxis = Vector3CrossProduct(keyLightDirection, up);
		keyLightDirection = Vector3RotateByAxisAngle(keyLightDirection, elevationAxis, elevationOffset * DEG2RAD);
	}

	SetShaderValue(shader_, cameraPositionLocation_, &camera.position, SHADER_UNIFORM_VEC3);
	SetShaderValue(shader_, keyLightDirectionLocation_, &keyLightDirection, SHADER_UNIFORM_VEC3);
}

void Lighting::SetLevels(float brightness, float ambient) const
{
	SetShaderValue(shader_, brightnessLocation_, &brightness, SHADER_UNIFORM_FLOAT);
	SetShaderValue(shader_, ambientLocation_, &ambient, SHADER_UNIFORM_FLOAT);
}
