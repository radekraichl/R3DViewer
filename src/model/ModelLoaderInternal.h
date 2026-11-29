#pragma once

#include "raylib.h"

#include <filesystem>
#include <cstdint>
#include <optional>
#include <stop_token>

namespace ModelLoaderInternal
{
	inline constexpr float ModelSize = 2.4f;
	inline constexpr std::size_t MaximumStepTriangles = 5'000'000;

	enum class MeshCacheFormat { ThreeMf, Step };
	using MeshDecoder = Mesh(*)(const std::filesystem::path&, float&, std::stop_token);
	void TrimGeometryCache();
	std::optional<std::uintmax_t> GetGeometryCacheSize();
	bool ClearGeometryCache();
	Mesh LoadCachedMesh(const std::filesystem::path& path, float& modelHeight,
		MeshCacheFormat format, MeshDecoder decode, std::stop_token stopToken);

	inline void FreeMeshData(Mesh& mesh)
	{
		MemFree(mesh.vertices);
		MemFree(mesh.normals);
	}

	Mesh LoadStl(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken = {});
	Mesh LoadObj(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken = {});
	Mesh LoadThreeMf(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken = {});
	Mesh LoadStep(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken = {});
}
