#include "ModelLoader.h"

#include "ModelLoaderInternal.h"

#include "raymath.h"

#include <algorithm>
#include <string>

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

bool ModelLoader::Load(const std::filesystem::path& path)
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
        loadedModel = ModelLoaderInternal::LoadThreeMf(path, loadedHeight);
    }
    else if (extension == L".step" || extension == L".stp")
    {
        loadedModel = ModelLoaderInternal::LoadStep(path, loadedHeight);
    }
    else if (extension == L".obj")
    {
        loadedModel = ModelLoaderInternal::LoadObj(path, loadedHeight);
    }
    else
    {
        loadedModel = ModelLoaderInternal::LoadStl(path, loadedHeight);
    }
    if (!IsModelValid(loadedModel))
    {
        return false;
    }

    const BoundingBox bounds = GetModelBoundingBox(loadedModel);
    const Vector3 dimensions = Vector3Subtract(bounds.max, bounds.min);
    UnloadModelData(model_);
    model_ = loadedModel;
    center_ = Vector3Scale(Vector3Add(bounds.min, bounds.max), 0.5f);
    height_ = loadedHeight;
    size_ = std::max({dimensions.x, dimensions.y, dimensions.z});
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
