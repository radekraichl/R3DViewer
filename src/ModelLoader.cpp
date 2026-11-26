#include "ModelLoader.h"

#include "ModelLoaderInternal.h"

#include "raymath.h"

#include <algorithm>
#include <string>
#include <utility>

namespace
{
	void UnloadModelData(Model& model)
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
}

ModelLoader::~ModelLoader()
{
	UnloadModelData(model_);
}

ModelLoader::DecodedModel::DecodedModel(DecodedModel&& other) noexcept
	: mesh_(std::exchange(other.mesh_, Mesh{})), height_(other.height_)
{
}

ModelLoader::DecodedModel::~DecodedModel()
{
	ModelLoaderInternal::FreeMeshData(mesh_);
}

ModelLoader::DecodedModel& ModelLoader::DecodedModel::operator=(DecodedModel&& other) noexcept
{
	std::swap(mesh_, other.mesh_);
	std::swap(height_, other.height_);
	return *this;
}

ModelLoader::DecodedModel ModelLoader::Decode(
	const std::filesystem::path& path, std::stop_token stopToken)
{
	DecodedModel decoded;
	if (stopToken.stop_requested())
	{
		return decoded;
	}
	std::wstring extension = path.extension().wstring();
	std::transform(extension.begin(), extension.end(), extension.begin(),
		[](wchar_t character)
		{
			return character >= L'A' && character <= L'Z'
				? static_cast<wchar_t>(character - L'A' + L'a')
				: character;
		});

	if (extension == L".3mf")
	{
		decoded.mesh_ = ModelLoaderInternal::LoadThreeMf(path, decoded.height_, stopToken);
	}
	else if (extension == L".step" || extension == L".stp")
	{
		decoded.mesh_ = ModelLoaderInternal::LoadStep(path, decoded.height_, stopToken);
	}
	else if (extension == L".obj")
	{
		decoded.mesh_ = ModelLoaderInternal::LoadObj(path, decoded.height_, stopToken);
	}
	else
	{
		decoded.mesh_ = ModelLoaderInternal::LoadStl(path, decoded.height_, stopToken);
	}
	return decoded;
}

void ModelLoader::Clear()
{
	UnloadModelData(model_);
	model_ = {};
	center_ = {};
	height_ = 0.0f;
	size_ = 0.0f;
}

bool ModelLoader::Install(DecodedModel decoded)
{
	if (decoded.mesh_.vertexCount <= 0 || !decoded.mesh_.vertices)
	{
		return false;
	}

	Mesh mesh = std::exchange(decoded.mesh_, Mesh{});
	UploadMesh(&mesh, false);
	Model loadedModel = LoadModelFromMesh(mesh);
	if (!IsModelValid(loadedModel))
	{
		UnloadModel(loadedModel);
		return false;
	}

	const BoundingBox bounds = GetModelBoundingBox(loadedModel);
	const Vector3 dimensions = Vector3Subtract(bounds.max, bounds.min);
	UnloadModelData(model_);
	model_ = loadedModel;
	center_ = Vector3Scale(Vector3Add(bounds.min, bounds.max), 0.5f);
	height_ = decoded.height_;
	size_ = std::max({ dimensions.x, dimensions.y, dimensions.z });
	return true;
}

Model& ModelLoader::GetModel()
{
	return model_;
}

const Model& ModelLoader::GetModel() const
{
	return model_;
}

float ModelLoader::GetHeight() const
{
	return height_;
}

Vector3 ModelLoader::GetCenter() const
{
	return center_;
}

float ModelLoader::GetSize() const
{
	return size_;
}
