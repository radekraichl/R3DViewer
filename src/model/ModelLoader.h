#pragma once

#include "raylib.h"

#include <filesystem>
#include <stop_token>

class ModelLoader
{
public:
	ModelLoader() = default;
	~ModelLoader();

	ModelLoader(const ModelLoader&) = delete;
	ModelLoader& operator=(const ModelLoader&) = delete;

	class DecodedModel
	{
	public:
		DecodedModel() = default;
		DecodedModel(DecodedModel&& other) noexcept;
		DecodedModel& operator=(DecodedModel&& other) noexcept;
		~DecodedModel();

	private:
		friend class ModelLoader;
		Mesh mesh_{};
		float height_ = 0.0f;
	};

	static DecodedModel Decode(const std::filesystem::path& path, std::stop_token stopToken = {});
	bool Install(DecodedModel decoded);
	void Clear();
	Model& GetModel();
	const Model& GetModel() const;
	float GetHeight() const;
	Vector3 GetCenter() const;
	float GetSize() const;

private:
	Model model_{};
	Vector3 center_{};
	float height_ = 0.0f;
	float size_ = 0.0f;
};
