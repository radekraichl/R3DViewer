#include "ViewerApplication.h"
#include "ModelLoaderInternal.h"
#include "config.h"

#include "raylib.h"
#include "raygui.h"

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace
{
	void DrawDuringWindowResize(void* context)
	{
		static_cast<ViewerApplication*>(context)->Draw();
	}

	std::filesystem::path PathFromUtf8(std::string_view utf8Path)
	{
		std::u8string path;
		for (const char character : utf8Path)
		{
			path.push_back(static_cast<char8_t>(static_cast<unsigned char>(character)));
		}
		return path;
	}

	std::string PathToUtf8(const std::filesystem::path& path)
	{
		const std::u8string utf8Path = path.u8string();
		return { reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size() };
	}

	std::wstring Lowercase(std::wstring value)
	{
		std::transform(value.begin(), value.end(), value.begin(),
			[](wchar_t character)
			{
				return static_cast<wchar_t>(std::towlower(character));
			});
		return value;
	}

	std::wstring PathComparisonKey(const std::filesystem::path& path)
	{
		std::error_code error;
		const std::filesystem::path absolutePath =
			std::filesystem::absolute(path, error);
		return Lowercase((error ? path : absolutePath).lexically_normal().wstring());
	}

	bool IsSupportedModelFile(const std::filesystem::path& path)
	{
		const std::wstring extension = Lowercase(path.extension().wstring());
		return extension == L".stl" || extension == L".3mf" ||
			extension == L".step" || extension == L".stp" || extension == L".obj";
	}

	std::vector<int> BuildFontCodepoints()
	{
		std::vector<int> codepoints;
		codepoints.reserve(95 + 0x0100);
		for (int c = 32; c < 127; ++c)
		{
			codepoints.push_back(c);          // základní ASCII
		}
		for (int c = 0x00A0; c <= 0x017F; ++c)
		{
			codepoints.push_back(c);          // Latin-1 + Latin Extended-A (české znaky)
		}
		return codepoints;
	}

	void DrawFloorGrid(const Color& color)
	{
		constexpr int GridSlices = 10;
		constexpr float GridSpacing = 0.25f;
		constexpr int HalfSlices = GridSlices / 2;
		constexpr float GridExtent = HalfSlices * GridSpacing;

		for (int slice = -HalfSlices; slice <= HalfSlices; ++slice)
		{
			const float offset = slice * GridSpacing;
			DrawLine3D({ offset, 0.0f, -GridExtent },
				{ offset, 0.0f, GridExtent }, color);
			DrawLine3D({ -GridExtent, 0.0f, offset },
				{ GridExtent, 0.0f, offset }, color);
		}
	}
}

ViewerApplication::~ViewerApplication()
{
	pendingModelStop_.request_stop();
	RememberWindowGeometry();
	if (settingsDirty_)
	{
		settingsStore_.Save(settings_);
	}
	if (guiFontLoaded_)
	{
		UnloadFont(guiFont_);
	}
}

bool ViewerApplication::Initialize(const std::filesystem::path& startupPath)
{
	settings_ = settingsStore_.Load();
	if (!window_.Initialize(std::max(settings_.windowWidth, 1),
		std::max(settings_.windowHeight, MIN_WINDOW_HEIGHT), settings_.windowX, settings_.windowY))
	{
		return false;
	}

	const std::filesystem::path fontPath =
		PathFromUtf8(GetApplicationDirectory()) / "font" /
		"JetBrainsMono-Regular.ttf";
	const std::string fontPathUtf8 = PathToUtf8(fontPath);

	const std::vector<int> codepoints = BuildFontCodepoints();
	guiFont_ = LoadFontEx(fontPathUtf8.c_str(), GUI_FONT_SIZE,
		const_cast<int*>(codepoints.data()),
		static_cast<int>(codepoints.size()));
	if (IsFontValid(guiFont_))
	{
		SetTextureFilter(guiFont_.texture, TEXTURE_FILTER_POINT);
		GuiSetFont(guiFont_);
		guiFontLoaded_ = true;
	}
	else
	{
		TraceLog(LOG_WARNING, "Unable to load font");
	}
	GuiSetStyle(DEFAULT, TEXT_SIZE, GUI_FONT_SIZE);
	GuiSetStyle(DEFAULT, TEXT_SPACING, 0);

	const int minimumWidth = ViewerToolbar::GetMinimumWidth();
	SetWindowMinSize(minimumWidth, MIN_WINDOW_HEIGHT);
	if (GetScreenWidth() < minimumWidth)
	{
		SetWindowSize(minimumWidth, GetScreenHeight());
	}

	titleBarTheme_.Initialize();
	ModelLoaderInternal::TrimGeometryCache();
	RefreshRecentFiles();
	toolbar_.SetShowFloor(true);
	toolbar_.SetFloorControlEnabled(false);
	if (!lighting_.Initialize())
	{
		return false;
	}
	window_.SetResizeRenderCallback(DrawDuringWindowResize, this);
	if (startupPath.empty())
	{
		StartInitialModelLoad();
	}
	else
	{
		StartModelLoad(startupPath, LoadSource::StartupArgument);
	}
	return true;
}

void ViewerApplication::StartInitialModelLoad()
{
	if (!settings_.lastModelPath.empty())
	{
		const std::filesystem::path lastModelPath =
			PathFromUtf8(settings_.lastModelPath);
		const auto defaultPath = PathFromUtf8(GetApplicationDirectory()) / "3d_benchy.stl";
		if (lastModelPath.lexically_normal() != defaultPath.lexically_normal())
		{
			std::error_code error;
			if (std::filesystem::is_regular_file(lastModelPath, error))
			{
				StartModelLoad(lastModelPath, LoadSource::LastModel);
				return;
			}
			else if (error)
			{
				TraceLog(LOG_WARNING, "Unable to check the last opened model path");
			}
		}
	}
	StartDefaultModelLoad();
}

void ViewerApplication::StartDefaultModelLoad()
{
	const auto path = PathFromUtf8(GetApplicationDirectory()) / "3d_benchy.stl";
	std::error_code error;
	if (std::filesystem::is_regular_file(path, error))
	{
		StartModelLoad(path, LoadSource::DefaultModel);
	}
	else
	{
		ClearModel();
	}
}

bool ViewerApplication::ShouldClose() const
{
	return window_.ShouldClose() || (!pendingModel_.valid() && IsKeyPressed(KEY_ESCAPE));
}

void ViewerApplication::OpenModel(const std::filesystem::path& path)
{
	StartModelLoad(path, LoadSource::Open);
}

void ViewerApplication::StartModelLoad(const std::filesystem::path& path, LoadSource source)
{
	if (pendingModel_.valid())
	{
		return;
	}
	pendingPath_ = path;
	loadSource_ = source;
	loadStarted_ = std::chrono::steady_clock::now();
	pendingModelStop_ = std::stop_source{};
	try
	{
		pendingModel_ = std::async(std::launch::async, &ModelLoader::Decode,
			pendingPath_, pendingModelStop_.get_token());
	}
	catch (const std::system_error&)
	{
		TraceLog(LOG_ERROR, "Unable to start model loading thread");
		FinishModelLoad(false);
	}
}

void ViewerApplication::CancelModelLoad()
{
	pendingModelStop_.request_stop();
	canceledModels_.push_back(std::move(pendingModel_));
	ClearModel();
	if (loadSource_ != LoadSource::DefaultModel)
	{
		StartDefaultModelLoad();
	}
}

void ViewerApplication::ClearModel()
{
	model_.Clear();
	modelLoaded_ = false;
	modelPath_.clear();
	modelFiles_.clear();
	currentModelIndex_ = 0;
	hasPreviousModel_ = false;
	hasNextModel_ = false;
	toolbar_.SetFloorControlEnabled(false);
	toolbar_.SetModelNavigationState(false, false);
	toolbar_.CloseRecentMenu();
	camera_.Initialize({ 0.0f, 0.0f, 0.0f }, 1.0f);
}

void ViewerApplication::FinishModelLoad(bool loaded)
{
	if (loaded)
	{
		modelPath_ = pendingPath_;
		modelLoaded_ = true;
		lighting_.ApplyTo(model_.GetModel());
		camera_.SetTarget(model_.GetCenter(), model_.GetSize());
		toolbar_.SetFloorControlEnabled(true);
		toolbar_.SetShowFloor(settings_.showFloor);
		RefreshModelFiles();
		RememberCurrentModel();
		toolbar_.CloseRecentMenu();
	}
	else if (loadSource_ == LoadSource::LastModel)
	{
		TraceLog(LOG_WARNING, "Unable to load the last opened model");
		StartDefaultModelLoad();
	}
	else if (loadSource_ == LoadSource::DefaultModel)
	{
		TraceLog(LOG_WARNING, "No model found; starting with the floor only");
		ClearModel();
	}
	else
	{
		window_.ShowErrorMessage(
			L"Unable to load this file as a valid STL, 3MF, STEP or OBJ model.");
		RemoveRecentModel(pendingPath_);
		if (loadSource_ == LoadSource::StartupArgument)
		{
			StartInitialModelLoad();
		}
	}
}

void ViewerApplication::RememberCurrentModel()
{
	std::error_code error;
	const std::filesystem::path absolutePath =
		std::filesystem::absolute(modelPath_, error);
	if (error)
	{
		TraceLog(LOG_WARNING, "Unable to resolve the current model path");
	}
	const std::string lastModelPath = PathToUtf8(
		error ? modelPath_ : absolutePath.lexically_normal());

	bool changed = false;
	if (settings_.lastModelPath != lastModelPath)
	{
		settings_.lastModelPath = lastModelPath;
		changed = true;
	}

	auto& recentPaths = settings_.recentModelPaths;
	const std::vector<std::string> previousRecentPaths = recentPaths;
	recentPaths.erase(
		std::remove(recentPaths.begin(), recentPaths.end(), lastModelPath),
		recentPaths.end());
	recentPaths.insert(recentPaths.begin(), lastModelPath);
	if (recentPaths.size() > settings_.recentFilesCount)
	{
		recentPaths.resize(settings_.recentFilesCount);
	}
	changed = changed || recentPaths != previousRecentPaths;
	RefreshRecentFiles();

	settingsDirty_ = settingsDirty_ || changed;
	if (settingsDirty_ && settingsStore_.Save(settings_))
	{
		settingsDirty_ = false;
	}
}

void ViewerApplication::RefreshRecentFiles()
{
	std::vector<std::filesystem::path> paths;
	std::vector<std::string> validPaths;
	paths.reserve(settings_.recentModelPaths.size());
	validPaths.reserve(settings_.recentModelPaths.size());
	bool changed = false;

	for (const std::string& recentPath : settings_.recentModelPaths)
	{
		if (validPaths.size() >= settings_.recentFilesCount)
		{
			changed = true;
			break;
		}

		const std::filesystem::path path = PathFromUtf8(recentPath);
		std::error_code error;
		if (!std::filesystem::is_regular_file(path, error))
		{
			if (error)
			{
				TraceLog(LOG_WARNING, "Unable to check a recent model path");
			}
			changed = true;
			continue;
		}

		paths.push_back(path);
		validPaths.push_back(recentPath);
	}

	if (validPaths.size() != settings_.recentModelPaths.size())
	{
		changed = true;
	}
	if (changed)
	{
		settings_.recentModelPaths = std::move(validPaths);
		settingsDirty_ = true;
	}
	toolbar_.SetRecentFiles(paths);
}

void ViewerApplication::RemoveRecentModel(
	const std::filesystem::path& path)
{
	const std::wstring failedPathKey = PathComparisonKey(path);
	auto& recentPaths = settings_.recentModelPaths;
	const std::size_t previousSize = recentPaths.size();
	recentPaths.erase(
		std::remove_if(
			recentPaths.begin(), recentPaths.end(),
			[&failedPathKey](const std::string& recentPath)
			{
				return PathComparisonKey(PathFromUtf8(recentPath)) ==
					failedPathKey;
			}),
		recentPaths.end());

	if (recentPaths.size() == previousSize)
	{
		return;
	}

	settingsDirty_ = true;
	RefreshRecentFiles();
	if (settingsStore_.Save(settings_))
	{
		settingsDirty_ = false;
	}
}

void ViewerApplication::RefreshModelFiles()
{
	modelFiles_.clear();
	currentModelIndex_ = 0;
	hasPreviousModel_ = false;
	hasNextModel_ = false;

	std::error_code error;
	std::filesystem::directory_iterator iterator(modelPath_.parent_path(), error);
	const std::filesystem::directory_iterator end;
	if (error)
	{
		TraceLog(LOG_WARNING, "Unable to enumerate model files in the current folder");
		toolbar_.SetModelNavigationState(false, false);
		return;
	}

	while (iterator != end)
	{
		std::error_code entryError;
		if (iterator->is_regular_file(entryError) &&
			!entryError && IsSupportedModelFile(iterator->path()))
		{
			modelFiles_.push_back(iterator->path());
		}

		iterator.increment(error);
		if (error)
		{
			TraceLog(LOG_WARNING, "Unable to enumerate model files in the current folder");
			modelFiles_.clear();
			toolbar_.SetModelNavigationState(false, false);
			return;
		}
	}

	std::sort(modelFiles_.begin(), modelFiles_.end(),
		[](const std::filesystem::path& left, const std::filesystem::path& right)
		{
			const std::wstring leftName = Lowercase(left.filename().wstring());
			const std::wstring rightName = Lowercase(right.filename().wstring());
			return leftName == rightName
				? left.filename().wstring() < right.filename().wstring()
				: leftName < rightName;
		});

	const std::wstring currentName = Lowercase(modelPath_.filename().wstring());
	const auto currentFile = std::find_if(
		modelFiles_.begin(), modelFiles_.end(),
		[&currentName](const std::filesystem::path& path)
		{
			return Lowercase(path.filename().wstring()) == currentName;
		});
	if (currentFile != modelFiles_.end())
	{
		currentModelIndex_ = static_cast<std::size_t>(
			std::distance(modelFiles_.begin(), currentFile));
		hasPreviousModel_ = currentModelIndex_ > 0;
		hasNextModel_ = currentModelIndex_ + 1 < modelFiles_.size();
	}
	toolbar_.SetModelNavigationState(hasPreviousModel_, hasNextModel_);
}

void ViewerApplication::RememberWindowGeometry()
{
	if (!IsWindowReady() || IsWindowMinimized() || IsWindowMaximized())
	{
		return;
	}

	const int width = GetScreenWidth();
	const int height = GetScreenHeight();
	if (width >= ViewerToolbar::GetMinimumWidth() && height >= MIN_WINDOW_HEIGHT &&
		(width != settings_.windowWidth || height != settings_.windowHeight))
	{
		settings_.windowWidth = width;
		settings_.windowHeight = height;
		settingsDirty_ = true;
	}

	const Vector2 position = GetWindowPosition();
	const int x = static_cast<int>(position.x);
	const int y = static_cast<int>(position.y);
	if (settings_.windowX != x || settings_.windowY != y)
	{
		settings_.windowX = x;
		settings_.windowY = y;
		settingsDirty_ = true;
	}
}

void ViewerApplication::Update()
{
	RememberWindowGeometry();
	titleBarTheme_.Update();
	std::erase_if(canceledModels_, [](const auto& load)
	{
		return load.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
	});
	if (pendingModel_.valid())
	{
		if (IsKeyPressed(KEY_ESCAPE))
		{
			CancelModelLoad();
			return;
		}
		if (pendingModel_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		{
			bool loaded = false;
			try
			{
				loaded = model_.Install(pendingModel_.get());
			}
			catch (...)
			{
				TraceLog(LOG_ERROR, "Unexpected error while loading the model");
			}
			FinishModelLoad(loaded);
		}
		return;
	}
	if (IsFileDropped())
	{
		const FilePathList droppedFiles = LoadDroppedFiles();
		if (droppedFiles.count > 0 && droppedFiles.paths != nullptr)
		{
			OpenModel(PathFromUtf8(droppedFiles.paths[0]));
		}
		UnloadDroppedFiles(droppedFiles);
		if (pendingModel_.valid())
		{
			return;
		}
	}

	const ToolbarUpdate toolbarUpdate =
		toolbar_.Update(settings_.modelColor, settings_.floorColor, settings_.floorOpacity,
			settings_.lightingBrightness, settings_.lightingAmbient, settings_.lightingAngleOffset, settings_.lightingElevationOffset);
	if (toolbarUpdate.recentFileIndex >= 0 &&
		static_cast<std::size_t>(toolbarUpdate.recentFileIndex) <
		settings_.recentModelPaths.size())
	{
		OpenModel(PathFromUtf8(
			settings_.recentModelPaths[toolbarUpdate.recentFileIndex]));
	}
	else if (toolbarUpdate.previousModelRequested && hasPreviousModel_)
	{
		OpenModel(modelFiles_[currentModelIndex_ - 1]);
	}
	else if (toolbarUpdate.nextModelRequested && hasNextModel_)
	{
		OpenModel(modelFiles_[currentModelIndex_ + 1]);
	}
	else if (toolbarUpdate.openModelRequested)
	{
		std::filesystem::path selectedPath;
		const ModelFileDialogResult dialogResult = modelFileDialog_.Open(
			window_.GetNativeHandle(), modelPath_.parent_path(), selectedPath);
		if (dialogResult == ModelFileDialogResult::Failed)
		{
			window_.ShowErrorMessage(L"Unable to open the model file dialog.");
		}
		else if (dialogResult == ModelFileDialogResult::Selected)
		{
			OpenModel(selectedPath);
		}
	}

	if (toolbarUpdate.floorChanged)
	{
		settings_.showFloor = toolbar_.ShouldDrawFloor();
	}
	const bool settingsChanged = toolbarUpdate.floorChanged ||
		toolbarUpdate.modelColorChanged || toolbarUpdate.floorColorChanged || toolbarUpdate.floorOpacityChanged ||
		toolbarUpdate.lightingChanged;
	settingsDirty_ = settingsDirty_ || settingsChanged;
	if (toolbarUpdate.resetViewRequested || IsKeyPressed(KEY_R))
	{
		camera_.ResetView();
	}
	if (settingsChanged)
	{
		if (settingsStore_.Save(settings_))
		{
			settingsDirty_ = false;
		}
	}
	camera_.Update(toolbarUpdate.pointerOverToolbar);
}

void ViewerApplication::Draw() const
{
	BeginDrawing();
	ClearBackground({ 28, 30, 36, 255 });

	const auto elapsed = std::chrono::steady_clock::now() - loadStarted_;
	if (pendingModel_.valid() &&
		std::chrono::duration<double>(elapsed).count() >= MODEL_LOADING_MESSAGE_DELAY_SECONDS)
	{
		const char* message = "Loading model";
		const Font font = GuiGetFont();
		const float spacing = static_cast<float>(GuiGetStyle(DEFAULT, TEXT_SPACING));
		const auto drawCentered = [&](const char* text, float y)
		{
			const float width = MeasureTextEx(font, text, GUI_FONT_SIZE, spacing).x;
			DrawTextEx(font, text, { std::round((GetScreenWidth() - width) * 0.5f), std::round(y) },
				GUI_FONT_SIZE, spacing, RAYWHITE);
		};
		const float lineHeight = GUI_FONT_SIZE + 6.0f;
		constexpr int lineCount = SHOW_MODEL_LOADING_TIMER ? 3 : 2;
		const float messageY = (GetScreenHeight() - GUI_FONT_SIZE -
			(lineCount - 1) * lineHeight) * 0.5f;
		drawCentered(message, messageY);
		if constexpr (SHOW_MODEL_LOADING_TIMER)
		{
			const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();
			const auto minutes = seconds / 60;
			const std::string timer = (minutes > 0 ? std::to_string(minutes) + "m " : "") +
				std::to_string(seconds % 60) + "s";
			drawCentered(timer.c_str(), messageY + lineHeight);
		}
		drawCentered("Press Esc to cancel", messageY + (lineCount - 1) * lineHeight);
		EndDrawing();
		return;
	}

	if (pendingModel_.valid() && !modelLoaded_)
	{
		EndDrawing();
		return;
	}

	const Camera3D camera = camera_.GetCamera();
	lighting_.SetCamera(camera, settings_.lightingAngleOffset, settings_.lightingElevationOffset);
	lighting_.SetLevels(settings_.lightingBrightness, settings_.lightingAmbient);
	BeginMode3D(camera);
	if (settings_.floorOpacity > 0.0f && (!modelLoaded_ || toolbar_.ShouldDrawFloor()))
	{
		Color floorColor = settings_.floorColor;
		floorColor.a = static_cast<unsigned char>(std::lround(floorColor.a * settings_.floorOpacity));
		DrawFloorGrid(floorColor);
	}
	if (modelLoaded_)
	{
		DrawModel(model_.GetModel(), { 0.0f, 0.0f, 0.0f }, 1.0f, settings_.modelColor);
	}
	EndMode3D();

	const std::string filename = modelLoaded_ ? PathToUtf8(modelPath_.filename()) : std::string{};
	toolbar_.DrawFilenameBar(filename.c_str());
	toolbar_.Draw(settings_.modelColor, settings_.floorColor, settings_.floorOpacity,
		settings_.lightingBrightness, settings_.lightingAmbient, settings_.lightingAngleOffset, settings_.lightingElevationOffset);
	EndDrawing();
}
