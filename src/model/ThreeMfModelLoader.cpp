#include "ModelLoaderInternal.h"

#include "../app/Config.h"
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
#include <cmath>
#include <filesystem>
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
				meshes.push_back({ std::move(mesh), transform, 0 });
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
	static Mesh DecodeThreeMf(const std::filesystem::path& path, float& modelHeight,
		std::stop_token stopToken)
	{
		try
		{
			static const Lib3MF::PWrapper wrapper =
				Lib3MF::CWrapper::loadLibrary();
			const Lib3MF::PModel model = wrapper->CreateModel();
			const Lib3MF::PReader reader = model->QueryReader("3mf");
			const auto utf8Path = path.u8string();
			reader->ReadFromFile(std::string(utf8Path.begin(), utf8Path.end()));

			std::vector<ThreeMfMeshInstance> meshes;
			const Lib3MF::PBuildItemIterator buildItems = model->GetBuildItems();
			if (!buildItems)
			{
				return {};
			}

			while (buildItems->MoveNext())
			{
				if (stopToken.stop_requested())
				{
					return {};
				}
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
				if (stopToken.stop_requested())
				{
					return {};
				}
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

			Vector3 minimum = { std::numeric_limits<float>::max(),
							   std::numeric_limits<float>::max(),
							   std::numeric_limits<float>::max() };
			Vector3 maximum = { -std::numeric_limits<float>::max(),
							   -std::numeric_limits<float>::max(),
							   -std::numeric_limits<float>::max() };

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
					if (stopToken.stop_requested())
					{
						FreeMeshData(mesh);
						return {};
					}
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
							-source.m_Coordinates[1] };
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

			const Vector3 center = { (minimum.x + maximum.x) * 0.5f, minimum.y,
									(minimum.z + maximum.z) * 0.5f };
			const float largestDimension = std::max({ maximum.x - minimum.x,
													 maximum.y - minimum.y,
													 maximum.z - minimum.z });
			if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
			{
				TraceLog(LOG_ERROR, "3MF mesh has invalid dimensions");
				FreeMeshData(mesh);
				return {};
			}

			const float scale = ModelSize / largestDimension;
			for (std::size_t i = 0; i < vertexCount; ++i)
			{
				if (stopToken.stop_requested())
				{
					FreeMeshData(mesh);
					return {};
				}
				const std::size_t index = i * 3u;
				mesh.vertices[index] =
					(mesh.vertices[index] - center.x) * scale;
				mesh.vertices[index + 1] =
					(mesh.vertices[index + 1] - center.y) * scale;
				mesh.vertices[index + 2] =
					(mesh.vertices[index + 2] - center.z) * scale;
			}

			modelHeight = (maximum.y - minimum.y) * scale;
			return mesh;
		}
		catch (...)
		{
			TraceLog(LOG_ERROR, "Unable to load 3MF file");
			return {};
		}
	}

	Mesh LoadThreeMf(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken)
	{
		if constexpr (ENABLE_3MF_MESH_CACHE)
		{
			return LoadCachedMesh(path, modelHeight, MeshCacheFormat::ThreeMf, DecodeThreeMf, stopToken);
		}
		return DecodeThreeMf(path, modelHeight, stopToken);
	}
}
