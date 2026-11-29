#include "ModelLoaderInternal.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	using Point = std::array<double, 3>;
	constexpr std::size_t NoNormal = std::numeric_limits<std::size_t>::max();
	constexpr std::size_t MaxTriangles = std::numeric_limits<unsigned int>::max() / (9 * sizeof(float));

	struct Corner
	{
		std::size_t vertex = 0;
		std::size_t normal = NoNormal;
	};

	struct Triangle
	{
		std::array<Corner, 3> corners;
		Point normal;
		std::size_t smoothingGroup;
	};

	std::string_view ReadToken(std::string_view& line)
	{
		const auto start = line.find_first_not_of(" \t\r");
		if (start == std::string_view::npos)
		{
			line = {};
			return {};
		}
		line.remove_prefix(start);
		const auto end = line.find_first_of(" \t\r");
		const auto token = line.substr(0, end);
		line.remove_prefix(token.size());
		return token;
	}

	template <typename Number>
	bool ParseNumber(std::string_view token, Number& number)
	{
		if (!token.empty() && token.front() == '+')
		{
			token.remove_prefix(1);
			if (token.starts_with('-'))
			{
				return false;
			}
		}
		if (token.empty())
		{
			return false;
		}
		const auto end = token.data() + token.size();
		const auto result = std::from_chars(token.data(), end, number);
		return result.ec == std::errc{} && result.ptr == end;
	}

	bool ReadPoint(std::string_view& line, Point& point)
	{
		for (double& coordinate : point)
		{
			if (!ParseNumber(ReadToken(line), coordinate) || !std::isfinite(coordinate))
			{
				return false;
			}
		}
		return true;
	}

	Point Normalize(Point point)
	{
		const double length = std::hypot(point[0], point[1], point[2]);
		if (!(length > 0.0) || !std::isfinite(length))
		{
			return {};
		}
		for (double& coordinate : point)
		{
			coordinate /= length;
		}
		return point;
	}

	bool ResolveIndex(std::string_view token, std::size_t count, std::size_t& resolved)
	{
		long long index = 0;
		if (!ParseNumber(token, index) || index == 0)
		{
			return false;
		}
		const auto distance = index > 0
			? static_cast<unsigned long long>(index)
			: 1ULL + static_cast<unsigned long long>(-(index + 1));
		if (distance > count)
		{
			return false;
		}
		resolved = index > 0 ? static_cast<std::size_t>(distance - 1)
			: count - static_cast<std::size_t>(distance);
		return true;
	}

	bool ParseCorner(std::string_view token, std::size_t vertexCount, std::size_t texcoordCount,
		std::size_t normalCount, Corner& corner)
	{
		const auto slash = token.find('/');
		if (!ResolveIndex(token.substr(0, slash), vertexCount, corner.vertex))
		{
			return false;
		}
		if (slash == std::string_view::npos)
		{
			return true;
		}
		token.remove_prefix(slash + 1);
		const auto secondSlash = token.find('/');
		const auto texcoord = token.substr(0, secondSlash);
		std::size_t unusedTexcoord = 0;
		if ((!texcoord.empty() || secondSlash == std::string_view::npos) &&
			!ResolveIndex(texcoord, texcoordCount, unusedTexcoord))
		{
			return false;
		}
		return secondSlash == std::string_view::npos ||
			ResolveIndex(token.substr(secondSlash + 1), normalCount, corner.normal);
	}

	double Turn(const Point& a, const Point& b, const Point& c, int x, int y)
	{
		return (b[x] - a[x]) * (c[y] - a[y]) - (b[y] - a[y]) * (c[x] - a[x]);
	}

	bool Triangulate(const std::vector<Corner>& face, const std::vector<Point>& positions,
		std::size_t smoothingGroup, std::vector<Triangle>& triangles)
	{
		if (face.size() < 3 || face.size() - 2 > MaxTriangles - triangles.size())
		{
			return false;
		}
		const auto position = [&](std::size_t i) -> const Point& { return positions[face[i].vertex]; };
		Point area{};
		for (std::size_t i = 1; i + 1 < face.size(); ++i)
		{
			area[0] += Turn(position(0), position(i), position(i + 1), 1, 2);
			area[1] += Turn(position(0), position(i), position(i + 1), 2, 0);
			area[2] += Turn(position(0), position(i), position(i + 1), 0, 1);
		}
		const Point normal = Normalize(area);
		if (normal == Point{})
		{
			// Rounded export coordinates can collapse a triangle to a line or point.
			return face.size() == 3 && area == Point{};
		}
		const auto appendTriangle = [&](std::size_t a, std::size_t b, std::size_t c)
			{
				triangles.push_back({ { face[a], face[b], face[c] }, normal, smoothingGroup });
			};
		if (face.size() == 3)
		{
			appendTriangle(0, 1, 2);
			return true;
		}

		// Project onto the plane with the largest area, then clip ears in face order.
		const auto axis = std::max_element(area.begin(), area.end(),
			[](double a, double b) { return std::abs(a) < std::abs(b); });
		const int dropped = static_cast<int>(axis - area.begin());
		const int x = (dropped + 1) % 3;
		const int y = (dropped + 2) % 3;
		const double winding = *axis > 0.0 ? 1.0 : -1.0;
		const auto orientedTurn = [&](std::size_t a, std::size_t b, std::size_t c)
			{
				return winding * Turn(position(a), position(b), position(c), x, y);
			};
		std::vector<std::size_t> remaining(face.size());
		std::iota(remaining.begin(), remaining.end(), std::size_t{ 0 });
		while (remaining.size() > 3)
		{
			bool clipped = false;
			for (std::size_t i = 0; i < remaining.size(); ++i)
			{
				const auto a = remaining[(i + remaining.size() - 1) % remaining.size()];
				const auto b = remaining[i];
				const auto c = remaining[(i + 1) % remaining.size()];
				if (orientedTurn(a, b, c) <= 0.0)
				{
					continue;
				}
				const bool containsVertex = std::any_of(remaining.begin(), remaining.end(),
					[&](std::size_t p)
					{
						return p != a && p != b && p != c && orientedTurn(a, b, p) >= 0.0 &&
							orientedTurn(b, c, p) >= 0.0 && orientedTurn(c, a, p) >= 0.0;
					});
				if (!containsVertex)
				{
					appendTriangle(a, b, c);
					remaining.erase(remaining.begin() + i);
					clipped = true;
					break;
				}
			}
			if (!clipped)
			{
				return false;
			}
		}
		appendTriangle(remaining[0], remaining[1], remaining[2]);
		return true;
	}

	struct ObjData
	{
		std::vector<Point> positions;
		std::vector<Point> normals;
		std::vector<Triangle> triangles;
		std::vector<Corner> face;
		std::size_t texcoordCount = 0;
		std::size_t smoothingGroup = 0;
		bool zUp = true;

		bool ParseLine(std::string_view line);
	};

	bool ObjData::ParseLine(std::string_view line)
	{
		const auto keyword = ReadToken(line);
		if (keyword == "v" || keyword == "vn")
		{
			Point point;
			if (!ReadPoint(line, point))
			{
				return false;
			}
			if (zUp)
			{
				point = { point[0], point[2], -point[1] };
			}
			if (keyword == "vn")
			{
				normals.push_back(Normalize(point));
				return true;
			}
			const auto extra = ReadToken(line);
			if (!extra.empty() && ReadToken(line).empty())
			{
				double weight = 0.0;
				if (!ParseNumber(extra, weight) || !std::isfinite(weight) || weight == 0.0)
				{
					return false;
				}
				for (double& coordinate : point)
				{
					coordinate /= weight;
					if (!std::isfinite(coordinate))
					{
						return false;
					}
				}
			}
			positions.push_back(point);
		}
		else if (keyword == "vt")
		{
			double coordinate = 0.0;
			if (!ParseNumber(ReadToken(line), coordinate) || !std::isfinite(coordinate))
			{
				return false;
			}
			++texcoordCount;
		}
		else if (keyword == "s")
		{
			const auto token = ReadToken(line);
			if (token == "off")
			{
				smoothingGroup = 0;
			}
			else if (token == "on")
			{
				smoothingGroup = 1;
			}
			else if (!ParseNumber(token, smoothingGroup))
			{
				return false;
			}
		}
		else if (keyword == "f")
		{
			face.clear();
			std::size_t cornerCount = 0;
			for (auto token = ReadToken(line); !token.empty(); token = ReadToken(line))
			{
				Corner corner;
				if (!ParseCorner(token, positions.size(), texcoordCount, normals.size(), corner))
				{
					return false;
				}
				++cornerCount;
				if (face.empty() || face.back().vertex != corner.vertex)
				{
					face.push_back(corner);
				}
			}
			if (face.size() > 1 && face.front().vertex == face.back().vertex)
			{
				face.pop_back();
			}
			return (cornerCount == 3 && face.size() < 3) ||
				Triangulate(face, positions, smoothingGroup, triangles);
		}
		return true;
	}

	Mesh BuildModel(const ObjData& data, float& modelHeight, std::stop_token stopToken)
	{
		Point minimum = data.positions[data.triangles.front().corners.front().vertex];
		Point maximum = minimum;
		std::map<std::pair<std::size_t, std::size_t>, Point> smoothNormals;
		for (const Triangle& triangle : data.triangles)
		{
			if (stopToken.stop_requested())
			{
				return {};
			}
			for (const Corner& corner : triangle.corners)
			{
				const Point& position = data.positions[corner.vertex];
				for (int axis = 0; axis < 3; ++axis)
				{
					minimum[axis] = std::min(minimum[axis], position[axis]);
					maximum[axis] = std::max(maximum[axis], position[axis]);
				}
				if (triangle.smoothingGroup != 0 &&
					(corner.normal == NoNormal || data.normals[corner.normal] == Point{}))
				{
					smoothNormals.try_emplace({ triangle.smoothingGroup, corner.vertex }, Point{});
				}
			}
		}
		const double size = std::max({ maximum[0] - minimum[0], maximum[1] - minimum[1],
			maximum[2] - minimum[2] });
		if (!(size > 0.0) || !std::isfinite(size))
		{
			return {};
		}
		const Point origin = { std::midpoint(minimum[0], maximum[0]), minimum[1],
			std::midpoint(minimum[2], maximum[2]) };
		if (!smoothNormals.empty())
		{
			for (const Triangle& triangle : data.triangles)
			{
				if (stopToken.stop_requested())
				{
					return {};
				}
				if (triangle.smoothingGroup == 0)
				{
					continue;
				}
				for (const Corner& corner : triangle.corners)
				{
					const auto entry = smoothNormals.find({ triangle.smoothingGroup, corner.vertex });
					if (entry != smoothNormals.end())
					{
						for (int axis = 0; axis < 3; ++axis)
						{
							entry->second[axis] += triangle.normal[axis];
						}
					}
				}
			}
			for (auto& entry : smoothNormals)
			{
				entry.second = Normalize(entry.second);
			}
		}

		Mesh mesh{};
		mesh.triangleCount = static_cast<int>(data.triangles.size());
		mesh.vertexCount = mesh.triangleCount * 3;
		const auto byteCount = static_cast<unsigned int>(data.triangles.size() * 9 * sizeof(float));
		mesh.vertices = static_cast<float*>(MemAlloc(byteCount));
		mesh.normals = static_cast<float*>(MemAlloc(byteCount));
		if (!mesh.vertices || !mesh.normals)
		{
			ModelLoaderInternal::FreeMeshData(mesh);
			return {};
		}
		std::size_t index = 0;
		for (const Triangle& triangle : data.triangles)
		{
			if (stopToken.stop_requested())
			{
				ModelLoaderInternal::FreeMeshData(mesh);
				return {};
			}
			for (const Corner& corner : triangle.corners)
			{
				const Point& position = data.positions[corner.vertex];
				Point normal = corner.normal != NoNormal ? data.normals[corner.normal] : Point{};
				if (normal == Point{} && triangle.smoothingGroup != 0)
				{
					normal = smoothNormals.at({ triangle.smoothingGroup, corner.vertex });
				}
				if (normal == Point{})
				{
					normal = triangle.normal;
				}
				for (int axis = 0; axis < 3; ++axis, ++index)
				{
					mesh.vertices[index] = static_cast<float>(
						((position[axis] - origin[axis]) / size) * ModelLoaderInternal::ModelSize);
					mesh.normals[index] = static_cast<float>(normal[axis]);
				}
			}
		}
		modelHeight = static_cast<float>(((maximum[1] - minimum[1]) / size) *
			ModelLoaderInternal::ModelSize);
		return mesh;
	}
}

Mesh ModelLoaderInternal::LoadObj(const std::filesystem::path& path, float& modelHeight,
	std::stop_token stopToken)
{
	std::ifstream file(path);
	ObjData data;
	std::string line;
	std::string statement;
	std::size_t lineNumber = 0;
	while (std::getline(file, line))
	{
		if (stopToken.stop_requested())
		{
			return {};
		}
		++lineNumber;
		std::string_view text = line;
		if (lineNumber == 1 && text.starts_with("\xEF\xBB\xBF"))
		{
			text.remove_prefix(3);
		}
		const auto start = text.find_first_not_of(" \t");
		if (start != std::string_view::npos && data.positions.empty() && data.normals.empty() &&
			text.substr(start).starts_with("# Blender "))
		{
			// Blender's default OBJ export uses Y up. The header does not record axis overrides.
			data.zUp = false;
		}
		text = text.substr(0, text.find('#'));
		const auto end = text.find_last_not_of(" \t\r");
		text = end == std::string_view::npos ? std::string_view{} : text.substr(0, end + 1);
		if (text.ends_with('\\'))
		{
			statement.append(text.substr(0, text.size() - 1));
			statement += ' ';
			continue;
		}
		statement.append(text);
		if (!data.ParseLine(statement))
		{
			TraceLog(LOG_WARNING, "Invalid OBJ data at line %zu", lineNumber);
			return {};
		}
		statement.clear();
	}
	if (!file.eof() || !statement.empty() || data.triangles.empty())
	{
		TraceLog(LOG_WARNING, "Unable to read OBJ mesh geometry");
		return {};
	}
	return BuildModel(data, modelHeight, stopToken);
}
