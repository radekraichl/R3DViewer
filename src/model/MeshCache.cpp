#include "ModelLoaderInternal.h"

#include "../app/ApplicationPaths.h"
#include "../app/Config.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI
#define NOUSER
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace ModelLoaderInternal
{
	namespace
	{
		struct SourceFingerprint
		{
			std::uint64_t size = 0;
			std::int64_t modifiedTime = 0;

			bool operator==(const SourceFingerprint&) const = default;
		};

		struct CacheSpec
		{
			const wchar_t* prefix;
			std::array<char, 8> magic;
			std::uint32_t version;
			std::uint64_t maximumTriangles;
			std::uint64_t normalFloatsPerTriangle;
		};

		constexpr std::uint64_t CacheHeaderSize =
			8 + sizeof(std::uint32_t) +
			sizeof(SourceFingerprint::size) +
			sizeof(SourceFingerprint::modifiedTime) +
			sizeof(std::uint32_t) +
			sizeof(std::uint64_t) + sizeof(float);
		constexpr std::wstring_view CacheSuffix = L".r3dviewer.cache";

		class CacheLock
		{
		public:
			explicit CacheLock(const std::filesystem::path& directory)
				: handle_(CreateFileW((directory / L"geometry-cache.lock").c_str(),
					GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr))
			{
			}

			~CacheLock()
			{
				if (IsAcquired())
				{
					CloseHandle(handle_);
				}
			}

			CacheLock(const CacheLock&) = delete;
			CacheLock& operator=(const CacheLock&) = delete;
			bool IsAcquired() const { return handle_ != INVALID_HANDLE_VALUE; }

		private:
			HANDLE handle_;
		};

		bool IsCacheFilename(std::wstring_view name)
		{
			const std::size_t prefixLength = name.starts_with(L"3mf-") ? 4 : 5;
			return (name.starts_with(L"3mf-") || name.starts_with(L"step-")) &&
				name.size() == prefixLength + 16 + CacheSuffix.size() &&
				name.ends_with(CacheSuffix) &&
				name.substr(prefixLength, 16).find_first_not_of(L"0123456789abcdef") ==
					std::wstring_view::npos;
		}

		bool MakeCacheRoom(const std::filesystem::path& directory, std::uintmax_t newSize,
			const std::filesystem::path& replacement = {})
		{
			if (newSize > GEOMETRY_CACHE_MAX_BYTES)
			{
				return false;
			}

			struct Entry
			{
				std::filesystem::path path;
				std::filesystem::file_time_type lastUsed;
				std::uintmax_t size;
			};
			std::vector<Entry> entries;
			std::uintmax_t total = 0;
			std::error_code error;
			for (std::filesystem::directory_iterator it(directory, error), end;
				!error && it != end; it.increment(error))
			{
				const auto& path = it->path();
				if (path == replacement || !IsCacheFilename(path.filename().native()))
				{
					continue;
				}
				const auto status = it->symlink_status(error);
				if (error)
				{
					return false;
				}
				if (!std::filesystem::is_regular_file(status))
				{
					continue;
				}
				const auto size = it->file_size(error);
				if (error || size > std::numeric_limits<std::uintmax_t>::max() - total)
				{
					return false;
				}
				const auto lastUsed = it->last_write_time(error);
				if (error)
				{
					return false;
				}
				entries.push_back({ path, lastUsed, size });
				total += size;
			}
			if (error)
			{
				return false;
			}

			const auto available = GEOMETRY_CACHE_MAX_BYTES - newSize;
			if (total <= available)
			{
				return true;
			}
			std::sort(entries.begin(), entries.end(), [](const Entry& lhs, const Entry& rhs)
			{
				return lhs.lastUsed == rhs.lastUsed ? lhs.path < rhs.path : lhs.lastUsed < rhs.lastUsed;
			});
			for (const auto& entry : entries)
			{
				std::filesystem::remove(entry.path, error);
				if (!error)
				{
					total -= entry.size;
					if (total <= available)
					{
						return true;
					}
				}
			}
			return false;
		}

		bool GetCacheLocation(
			const std::filesystem::path& modelPath,
			const CacheSpec& spec,
			std::wstring& sourceIdentity,
			std::filesystem::path& cachePath)
		{
			static_assert(sizeof(wchar_t) == 2);

			std::error_code error;
			const std::filesystem::path absolutePath =
				std::filesystem::absolute(modelPath, error);
			if (error)
			{
				TraceLog(LOG_WARNING, "Unable to resolve model path for geometry cache");
				return false;
			}

			sourceIdentity = absolutePath.lexically_normal().wstring();
			if (sourceIdentity.empty() || sourceIdentity.size() > 32767)
			{
				TraceLog(LOG_WARNING, "Model path is too long for geometry cache");
				return false;
			}

			constexpr std::uint64_t FnvOffsetBasis = 14695981039346656037ull;
			constexpr std::uint64_t FnvPrime = 1099511628211ull;
			std::uint64_t pathHash = FnvOffsetBasis;
			for (const wchar_t character : sourceIdentity)
			{
				const std::uint16_t codeUnit = static_cast<std::uint16_t>(character);
				pathHash = (pathHash ^ (codeUnit & 0xffu)) * FnvPrime;
				pathHash = (pathHash ^ (codeUnit >> 8u)) * FnvPrime;
			}

			constexpr wchar_t HexDigits[] = L"0123456789abcdef";
			std::wstring hashText(16, L'0');
			for (std::size_t i = 0; i < hashText.size(); ++i)
			{
				hashText[hashText.size() - i - 1] = HexDigits[pathHash & 0xfu];
				pathHash >>= 4u;
			}

			std::filesystem::path settingsDirectory;
			if (!ApplicationPaths::GetSettingsDirectory(settingsDirectory))
			{
				TraceLog(LOG_WARNING, "Unable to locate the geometry cache directory");
				return false;
			}
			std::filesystem::create_directories(settingsDirectory, error);
			if (error)
			{
				TraceLog(LOG_WARNING, "Unable to create the geometry cache directory");
				return false;
			}

			hashText += CacheSuffix;
			cachePath = settingsDirectory / (spec.prefix + hashText);
			return true;
		}

		bool GetSourceFingerprint(
			const std::filesystem::path& path,
			SourceFingerprint& fingerprint)
		{
			std::error_code error;
			const std::uintmax_t size = std::filesystem::file_size(path, error);
			if (error)
			{
				return false;
			}

			const std::filesystem::file_time_type modifiedTime =
				std::filesystem::last_write_time(path, error);
			if (error)
			{
				return false;
			}

			fingerprint.size = static_cast<std::uint64_t>(size);
			fingerprint.modifiedTime = static_cast<std::int64_t>(
				std::chrono::duration_cast<std::chrono::nanoseconds>(
					modifiedTime.time_since_epoch()).count());
			return true;
		}

		bool TryReadCache(
			const std::filesystem::path& cachePath,
			const CacheSpec& spec,
			const SourceFingerprint& source,
			const std::wstring& sourceIdentity,
			Mesh& mesh,
			float& modelHeight)
		{
			static_assert(std::endian::native == std::endian::little);
			static_assert(sizeof(float) == 4);
			static_assert(sizeof(wchar_t) == 2);

			std::error_code error;
			if (!std::filesystem::exists(cachePath, error) || error)
			{
				return false;
			}

			std::ifstream cache(cachePath, std::ios::binary | std::ios::ate);
			if (!cache)
			{
				TraceLog(LOG_WARNING, "Unable to open geometry cache");
				return false;
			}

			const std::streamoff cacheSize = cache.tellg();
			cache.seekg(0, std::ios::beg);
			std::array<char, 8> magic{};
			std::uint32_t version = 0;
			SourceFingerprint cachedSource{};
			std::uint32_t cachedPathLength = 0;
			std::uint64_t triangleCount = 0;
			float cachedHeight = 0.0f;
			cache.read(magic.data(), magic.size());
			cache.read(reinterpret_cast<char*>(&version), sizeof(version));
			cache.read(reinterpret_cast<char*>(&cachedSource.size), sizeof(cachedSource.size));
			cache.read(reinterpret_cast<char*>(&cachedSource.modifiedTime),
				sizeof(cachedSource.modifiedTime));
			cache.read(reinterpret_cast<char*>(&cachedPathLength),
				sizeof(cachedPathLength));
			cache.read(reinterpret_cast<char*>(&triangleCount), sizeof(triangleCount));
			cache.read(reinterpret_cast<char*>(&cachedHeight), sizeof(cachedHeight));
			if (!cache || magic != spec.magic ||
				version != spec.version || cachedSource != source ||
				cachedPathLength == 0 || cachedPathLength > 32767)
			{
				return false;
			}

			std::wstring cachedIdentity(cachedPathLength, L'\0');
			cache.read(reinterpret_cast<char*>(cachedIdentity.data()),
				cachedPathLength * sizeof(wchar_t));
			if (!cache || cachedIdentity != sourceIdentity)
			{
				return false;
			}

			if (triangleCount == 0 || triangleCount > spec.maximumTriangles ||
				triangleCount >
				static_cast<std::uint64_t>(std::numeric_limits<int>::max() / 3) ||
				triangleCount >
				std::numeric_limits<unsigned int>::max() / (9u * sizeof(float)) ||
				!std::isfinite(cachedHeight) || cachedHeight < 0.0f)
			{
				TraceLog(LOG_WARNING, "Invalid geometry cache header");
				return false;
			}

			const std::uint64_t vertexDataSize = triangleCount * 9u * sizeof(float);
			const auto normalDataSize = triangleCount * spec.normalFloatsPerTriangle * sizeof(float);
			const std::uint64_t expectedSize =
				CacheHeaderSize +
				static_cast<std::uint64_t>(cachedPathLength) * sizeof(wchar_t) +
				vertexDataSize + normalDataSize;
			if (cacheSize < 0 ||
				static_cast<std::uint64_t>(cacheSize) != expectedSize)
			{
				TraceLog(LOG_WARNING, "Invalid geometry cache size");
				return false;
			}

			mesh.triangleCount = static_cast<int>(triangleCount);
			mesh.vertexCount = mesh.triangleCount * 3;
			const unsigned int allocationSize =
				static_cast<unsigned int>(vertexDataSize);
			mesh.vertices = static_cast<float*>(MemAlloc(allocationSize));
			mesh.normals = static_cast<float*>(MemAlloc(allocationSize));
			if (mesh.vertices == nullptr || mesh.normals == nullptr)
			{
				TraceLog(LOG_WARNING, "Unable to allocate memory for geometry cache");
				FreeMeshData(mesh);
				return false;
			}

			cache.read(reinterpret_cast<char*>(mesh.vertices), allocationSize);
			cache.read(reinterpret_cast<char*>(mesh.normals), normalDataSize);
			if (!cache)
			{
				TraceLog(LOG_WARNING, "Unable to read geometry cache");
				FreeMeshData(mesh);
				return false;
			}

			if (spec.normalFloatsPerTriangle == 3)
			{
				// Expand in reverse so the packed normals can share the output buffer.
				for (std::size_t triangle = triangleCount; triangle-- > 0;)
				{
					const std::size_t packed = triangle * 3;
					const std::array normal{ mesh.normals[packed],
						mesh.normals[packed + 1], mesh.normals[packed + 2] };
					for (std::size_t corner = 0; corner < 3; ++corner)
					{
						std::copy(normal.begin(), normal.end(), mesh.normals + triangle * 9 + corner * 3);
					}
				}
			}

			const std::size_t floatCount =
				static_cast<std::size_t>(mesh.vertexCount) * 3u;
			for (std::size_t i = 0; i < floatCount; ++i)
			{
				if (!std::isfinite(mesh.vertices[i]) || !std::isfinite(mesh.normals[i]))
				{
					TraceLog(LOG_WARNING, "geometry cache contains non-finite data");
					FreeMeshData(mesh);
					return false;
				}
			}

			modelHeight = cachedHeight;
			return true;
		}

		void WriteCache(
			const std::filesystem::path& sourcePath,
			const std::filesystem::path& cachePath,
			const CacheSpec& spec,
			const SourceFingerprint& source,
			const std::wstring& sourceIdentity,
			const Mesh& mesh,
			float modelHeight)
		{
			static_assert(sizeof(wchar_t) == 2);

			SourceFingerprint currentSource{};
			if (!GetSourceFingerprint(sourcePath, currentSource) ||
				currentSource != source)
			{
				TraceLog(LOG_WARNING, "Model source changed while loading; cache was skipped");
				return;
			}

			const std::uint64_t triangleCount =
				static_cast<std::uint64_t>(mesh.triangleCount);
			const std::uint32_t sourcePathLength =
				static_cast<std::uint32_t>(sourceIdentity.size());
			const std::size_t allocationSize =
				static_cast<std::size_t>(mesh.vertexCount) * 3u * sizeof(float);
			const auto directory = cachePath.parent_path();
			const CacheLock lock(directory);
			const auto normalDataSize = triangleCount * spec.normalFloatsPerTriangle * sizeof(float);
			if (!lock.IsAcquired() || !MakeCacheRoom(directory,
				CacheHeaderSize + sourcePathLength * sizeof(wchar_t) + allocationSize + normalDataSize,
				cachePath))
			{
				return;
			}

			static std::atomic<unsigned int> nextTemporaryId{0};
			const std::filesystem::path temporaryPath = cachePath.wstring() + L"." +
				std::to_wstring(GetCurrentProcessId()) + L"." +
				std::to_wstring(nextTemporaryId++) + L".tmp";
			std::ofstream cache(temporaryPath, std::ios::binary | std::ios::trunc);
			if (!cache)
			{
				TraceLog(LOG_WARNING, "Unable to create geometry cache");
				return;
			}

			cache.write(spec.magic.data(), 8);
			cache.write(reinterpret_cast<const char*>(&spec.version),
				sizeof(std::uint32_t));
			cache.write(reinterpret_cast<const char*>(&source.size), sizeof(source.size));
			cache.write(reinterpret_cast<const char*>(&source.modifiedTime),
				sizeof(source.modifiedTime));
			cache.write(reinterpret_cast<const char*>(&sourcePathLength),
				sizeof(sourcePathLength));
			cache.write(reinterpret_cast<const char*>(&triangleCount), sizeof(triangleCount));
			cache.write(reinterpret_cast<const char*>(&modelHeight), sizeof(modelHeight));
			cache.write(reinterpret_cast<const char*>(sourceIdentity.data()),
				sourcePathLength * sizeof(wchar_t));
			cache.write(reinterpret_cast<const char*>(mesh.vertices), allocationSize);
			if (spec.normalFloatsPerTriangle == 3)
			{
				constexpr std::size_t batchTriangles = 1024;
				std::array<float, batchTriangles * 3> packed;
				for (std::size_t start = 0; start < triangleCount && cache; start += batchTriangles)
				{
					const auto count = std::min<std::size_t>(batchTriangles, triangleCount - start);
					for (std::size_t i = 0; i < count; ++i)
					{
						std::copy_n(mesh.normals + (start + i) * 9, 3, packed.data() + i * 3);
					}
					cache.write(reinterpret_cast<const char*>(packed.data()), count * 3 * sizeof(float));
				}
			}
			else
			{
				cache.write(reinterpret_cast<const char*>(mesh.normals), allocationSize);
			}
			cache.close();
			if (!cache)
			{
				TraceLog(LOG_WARNING, "Unable to write geometry cache");
				std::error_code cleanupError;
				std::filesystem::remove(temporaryPath, cleanupError);
				return;
			}

			if (!MoveFileExW(temporaryPath.c_str(), cachePath.c_str(), MOVEFILE_REPLACE_EXISTING))
			{
				TraceLog(LOG_WARNING, "Unable to replace geometry cache");
				std::error_code cleanupError;
				std::filesystem::remove(temporaryPath, cleanupError);
			}
		}

	}

	void TrimGeometryCache()
	{
		std::filesystem::path directory;
		if (ApplicationPaths::GetSettingsDirectory(directory))
		{
			const CacheLock lock(directory);
			if (lock.IsAcquired())
			{
				MakeCacheRoom(directory, 0);
			}
		}
	}

	std::optional<std::uintmax_t> GetGeometryCacheSize()
	{
		std::filesystem::path directory;
		if (!ApplicationPaths::GetSettingsDirectory(directory))
		{
			return std::nullopt;
		}

		std::uintmax_t total = 0;
		std::error_code error;
		std::filesystem::directory_iterator it(directory, error), end;
		if (error == std::errc::no_such_file_or_directory)
		{
			return 0;
		}
		for (; !error && it != end; it.increment(error))
		{
			if (!IsCacheFilename(it->path().filename().native()))
			{
				continue;
			}
			const auto status = it->symlink_status(error);
			if (error)
			{
				return std::nullopt;
			}
			if (std::filesystem::is_regular_file(status))
			{
				const auto size = it->file_size(error);
				if (error || size > std::numeric_limits<std::uintmax_t>::max() - total)
				{
					return std::nullopt;
				}
				total += size;
			}
		}
		return error ? std::nullopt : std::optional{ total };
	}

	bool ClearGeometryCache()
	{
		std::filesystem::path directory;
		if (!ApplicationPaths::GetSettingsDirectory(directory))
		{
			return false;
		}

		const CacheLock lock(directory);
		if (!lock.IsAcquired())
		{
			return false;
		}

		bool cleared = true;
		std::error_code iterationError;
		for (std::filesystem::directory_iterator it(directory, iterationError), end;
			!iterationError && it != end; it.increment(iterationError))
		{
			const auto& path = it->path();
			if (!IsCacheFilename(path.filename().native()))
			{
				continue;
			}

			std::error_code error;
			if (std::filesystem::is_regular_file(it->symlink_status(error)))
			{
				std::filesystem::remove(path, error);
			}
			cleared = cleared && !error;
		}
		return cleared && !iterationError;
	}

	Mesh LoadCachedMesh(const std::filesystem::path& path, float& modelHeight,
		MeshCacheFormat format, MeshDecoder decode, std::stop_token stopToken)
	{
		if (stopToken.stop_requested())
		{
			return {};
		}
		constexpr CacheSpec threeMf{ L"3mf-",
			{ 'R', '3', 'D', 'M', 'F', 'C', '2', '\0' }, 3,
			std::numeric_limits<std::uint64_t>::max(), 3 };
		constexpr CacheSpec step{ L"step-",
			{ 'R', '3', 'D', 'S', 'T', 'E', 'P', '\0' }, 3, MaximumStepTriangles, 9 };
		const CacheSpec& spec = format == MeshCacheFormat::Step ? step : threeMf;

		SourceFingerprint source{};
		std::wstring identity;
		std::filesystem::path cachePath;
		bool canCache = GetSourceFingerprint(path, source) &&
			GetCacheLocation(path, spec, identity, cachePath);
		if (canCache)
		{
			const CacheLock lock(cachePath.parent_path());
			canCache = lock.IsAcquired();
			Mesh cachedMesh{};
			if (canCache && TryReadCache(cachePath, spec, source, identity, cachedMesh, modelHeight))
			{
				std::error_code error;
				std::filesystem::last_write_time(cachePath, std::filesystem::file_time_type::clock::now(), error);
				TraceLog(LOG_INFO, "%s geometry cache hit", format == MeshCacheFormat::Step ? "STEP" : "3MF");
				return cachedMesh;
			}
		}

		if (stopToken.stop_requested())
		{
			return {};
		}
		Mesh mesh = decode(path, modelHeight, stopToken);
		if (canCache && mesh.vertexCount > 0 && !stopToken.stop_requested())
		{
			WriteCache(path, cachePath, spec, source, identity, mesh, modelHeight);
		}
		return mesh;
	}
}
