#include "ModelLoaderInternal.h"

#include "../app/Config.h"
#include "raymath.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI
#define NOUSER
#include <windows.h>

#include <opencascade/BRepMesh_IncrementalMesh.hxx>
#include <opencascade/BRep_Tool.hxx>
#include <opencascade/IFSelect_ReturnStatus.hxx>
#include <opencascade/Message_ProgressIndicator.hxx>
#include <opencascade/Poly_Triangulation.hxx>
#include <opencascade/STEPControl_Reader.hxx>
#include <opencascade/TopAbs.hxx>
#include <opencascade/TopExp_Explorer.hxx>
#include <opencascade/TopoDS.hxx>
#include <opencascade/TopoDS_Face.hxx>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <vector>

namespace
{
	class StepLoadProgress final : public Message_ProgressIndicator
	{
	public:
		explicit StepLoadProgress(std::stop_token stopToken) : stopToken_(stopToken) {}

	protected:
		bool UserBreak() override { return stopToken_.stop_requested(); }
		void Show(const Message_ProgressScope&, bool) override {}

	private:
		std::stop_token stopToken_;
	};

	std::string Utf8Path(const std::filesystem::path& path)
	{
		const std::wstring wide = path.wstring();
		if (wide.empty())
		{
			return {};
		}

		const int size = WideCharToMultiByte(
			CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
		if (size <= 0)
		{
			return {};
		}

		std::string utf8(static_cast<std::size_t>(size), '\0');
		WideCharToMultiByte(
			CP_UTF8, 0, wide.c_str(), -1, utf8.data(), size, nullptr, nullptr);
		if (!utf8.empty() && utf8.back() == '\0')
		{
			utf8.pop_back();
		}
		return utf8;
	}

	Vector3 ConvertVertex(double x, double y, double z)
	{
		return { static_cast<float>(x),
				static_cast<float>(z),
				static_cast<float>(-y) };
	}

	Vector3 CalculateNormal(const Vector3& a, const Vector3& b, const Vector3& c)
	{
		const Vector3 cross = Vector3CrossProduct(
			Vector3Subtract(b, a), Vector3Subtract(c, a));
		const float length = Vector3Length(cross);
		return length > 0.000001f
			? Vector3Scale(cross, 1.0f / length)
			: Vector3{};
	}
}

namespace ModelLoaderInternal
{
	static Mesh DecodeStep(const std::filesystem::path& path, float& modelHeight,
		std::stop_token stopToken)
	{
		modelHeight = 0.0f;
		static std::mutex stepDecoderMutex;
		const std::lock_guard lock(stepDecoderMutex);
		if (stopToken.stop_requested())
		{
			return {};
		}
		using Clock = std::chrono::steady_clock;
		const auto start = Clock::now();

		STEPControl_Reader reader;
		const std::string utf8Path = Utf8Path(path);
		if (utf8Path.empty() ||
			reader.ReadFile(utf8Path.c_str()) != IFSelect_RetDone)
		{
			TraceLog(LOG_ERROR, "Unable to read STEP file");
			return {};
		}

		const auto read = Clock::now();
		if (stopToken.stop_requested())
		{
			return {};
		}
		const Handle(Message_ProgressIndicator) progress = new StepLoadProgress(stopToken);
		const int transferredRoots = reader.TransferRoots(progress->Start());
		if (stopToken.stop_requested())
		{
			return {};
		}
		if (transferredRoots == 0)
		{
			TraceLog(LOG_ERROR, "STEP file contains no transferable roots");
			return {};
		}

		const TopoDS_Shape shape = reader.OneShape();
		if (shape.IsNull())
		{
			TraceLog(LOG_ERROR, "STEP file contains no shape");
			return {};
		}

		const auto transferred = Clock::now();
		IMeshTools_Parameters meshParameters;
		meshParameters.Deflection = 0.025;
		meshParameters.Angle = 0.2;
		meshParameters.InParallel = true;
		BRepMesh_IncrementalMesh mesher(shape, meshParameters, progress->Start());
		if (stopToken.stop_requested())
		{
			return {};
		}
		if (!mesher.IsDone())
		{
			TraceLog(LOG_ERROR, "Unable to tessellate STEP shape");
			return {};
		}

		const auto meshed = Clock::now();
		std::vector<float> vertices;
		std::vector<float> normals;
		Vector3 minimum = { std::numeric_limits<float>::max(),
						   std::numeric_limits<float>::max(),
						   std::numeric_limits<float>::max() };
		Vector3 maximum = { -std::numeric_limits<float>::max(),
						   -std::numeric_limits<float>::max(),
						   -std::numeric_limits<float>::max() };
		std::size_t triangleCount = 0;

		for (TopExp_Explorer explorer(shape, TopAbs_FACE);
			explorer.More();
			explorer.Next())
		{
			if (stopToken.stop_requested())
			{
				return {};
			}
			const TopoDS_Face face =
				TopoDS::Face(explorer.Current());
			if (face.IsNull())
			{
				continue;
			}

			TopLoc_Location location;
			const Handle(Poly_Triangulation) triangulation =
				BRep_Tool::Triangulation(face, location);
			if (triangulation.IsNull())
			{
				continue;
			}

			const gp_Trsf transform = location.Transformation();
			for (int triangleIndex = 1;
				triangleIndex <= triangulation->NbTriangles();
				++triangleIndex)
			{
				if (stopToken.stop_requested())
				{
					return {};
				}
				if (triangleCount >= MaximumStepTriangles)
				{
					TraceLog(LOG_ERROR, "STEP mesh has too many triangles");
					return {};
				}

				int nodeA = 0;
				int nodeB = 0;
				int nodeC = 0;
				triangulation->Triangle(triangleIndex).Get(nodeA, nodeB, nodeC);
				if (face.Orientation() == TopAbs_REVERSED)
				{
					std::swap(nodeB, nodeC);
				}

				Vector3 triangleVertices[3];
				const int nodes[3] = { nodeA, nodeB, nodeC };
				for (int corner = 0; corner < 3; ++corner)
				{
					gp_Pnt point = triangulation->Node(nodes[corner]);
					point.Transform(transform);
					triangleVertices[corner] =
						ConvertVertex(point.X(), point.Y(), point.Z());
					if (!std::isfinite(triangleVertices[corner].x) ||
						!std::isfinite(triangleVertices[corner].y) ||
						!std::isfinite(triangleVertices[corner].z))
					{
						TraceLog(LOG_ERROR, "STEP mesh contains non-finite vertices");
						return {};
					}
					minimum.x = std::min(minimum.x, triangleVertices[corner].x);
					minimum.y = std::min(minimum.y, triangleVertices[corner].y);
					minimum.z = std::min(minimum.z, triangleVertices[corner].z);
					maximum.x = std::max(maximum.x, triangleVertices[corner].x);
					maximum.y = std::max(maximum.y, triangleVertices[corner].y);
					maximum.z = std::max(maximum.z, triangleVertices[corner].z);
				}

				const Vector3 normal = CalculateNormal(
					triangleVertices[0], triangleVertices[1], triangleVertices[2]);
				for (const Vector3& vertex : triangleVertices)
				{
					vertices.push_back(vertex.x);
					vertices.push_back(vertex.y);
					vertices.push_back(vertex.z);
					normals.push_back(normal.x);
					normals.push_back(normal.y);
					normals.push_back(normal.z);
				}
				++triangleCount;
			}
		}

		if (triangleCount == 0)
		{
			TraceLog(LOG_ERROR, "STEP file contains no mesh geometry");
			return {};
		}

		const Vector3 center = {
			(minimum.x + maximum.x) * 0.5f,
			minimum.y,
			(minimum.z + maximum.z) * 0.5f };
		const float largestDimension = std::max({
			maximum.x - minimum.x,
			maximum.y - minimum.y,
			maximum.z - minimum.z });
		if (!std::isfinite(largestDimension) || largestDimension <= 0.0f)
		{
			TraceLog(LOG_ERROR, "STEP mesh has invalid dimensions");
			return {};
		}

		const float scale = ModelSize / largestDimension;
		for (std::size_t vertexIndex = 0;
			vertexIndex < vertices.size();
			vertexIndex += 3)
		{
			if (stopToken.stop_requested())
			{
				return {};
			}
			vertices[vertexIndex] =
				(vertices[vertexIndex] - center.x) * scale;
			vertices[vertexIndex + 1] =
				(vertices[vertexIndex + 1] - center.y) * scale;
			vertices[vertexIndex + 2] =
				(vertices[vertexIndex + 2] - center.z) * scale;
		}

		modelHeight = (maximum.y - minimum.y) * scale;

		if (vertices.size() >
			static_cast<std::size_t>(std::numeric_limits<unsigned int>::max()))
		{
			TraceLog(LOG_ERROR, "STEP mesh is too large");
			return {};
		}

		Mesh mesh{};
		mesh.triangleCount = static_cast<int>(triangleCount);
		mesh.vertexCount = mesh.triangleCount * 3;
		const unsigned int dataSize =
			static_cast<unsigned int>(vertices.size()) * sizeof(float);
		mesh.vertices =
			static_cast<float*>(MemAlloc(dataSize));
		mesh.normals =
			static_cast<float*>(MemAlloc(dataSize));
		if (mesh.vertices == nullptr || mesh.normals == nullptr)
		{
			TraceLog(LOG_ERROR, "Unable to allocate memory for STEP mesh");
			FreeMeshData(mesh);
			return {};
		}

		std::memcpy(mesh.vertices, vertices.data(), dataSize);
		std::memcpy(mesh.normals, normals.data(), dataSize);
		const auto seconds = [](Clock::duration elapsed)
		{
			return std::chrono::duration<double>(elapsed).count();
		};
		TraceLog(LOG_INFO, "STEP load: read %.3fs, transfer %.3fs, mesh %.3fs, pack %.3fs",
			seconds(read - start), seconds(transferred - read), seconds(meshed - transferred),
			seconds(Clock::now() - meshed));
		return mesh;
	}

	Mesh LoadStep(const std::filesystem::path& path, float& modelHeight, std::stop_token stopToken)
	{
		if constexpr (ENABLE_STEP_MESH_CACHE)
		{
			return LoadCachedMesh(path, modelHeight, MeshCacheFormat::Step, DecodeStep, stopToken);
		}
		return DecodeStep(path, modelHeight, stopToken);
	}
}
