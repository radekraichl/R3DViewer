#pragma once

#include "../scene/CameraController.h"
#include "../scene/Lighting.h"
#include "../settings/SettingsStore.h"
#include "../window/ModelFileDialog.h"
#include "../model/ModelLoader.h"
#include "../toolbar/Toolbar.h"
#include "../window/Window.h"
#include "../window/WindowsTitleBarTheme.h"

#include <filesystem>
#include <chrono>
#include <future>
#include <stop_token>
#include <string>
#include <vector>

class Application
{
public:
	~Application();

	bool Initialize(const std::filesystem::path& startupPath = {});
	bool ShouldClose() const;
	void OpenModel(const std::filesystem::path& path);
	void Update();
	void Draw() const;

private:
	void RememberWindowGeometry();
	enum class LoadSource { Open, StartupArgument, LastModel, DefaultModel };
	enum class OpenError { None, Model, FileNotFound, FileDialog };
	void StartInitialModelLoad();
	void StartDefaultModelLoad();
	void StartModelLoad(const std::filesystem::path& path, LoadSource source);
	void CancelModelLoad();
	void ClearModel();
	void FinishModelLoad(bool loaded);
	void RefreshModelFiles();
	void RefreshRecentFiles();
	void RemoveRecentModel(const std::filesystem::path& path);
	void RememberCurrentModel();

	Window window_;
	SettingsStore settingsStore_;
	Settings settings_;
	ModelFileDialog modelFileDialog_;
	std::filesystem::path modelPath_;
	ModelLoader model_;
	Lighting lighting_;
	CameraController camera_;
	Toolbar toolbar_;
	WindowsTitleBarTheme titleBarTheme_;
	Font guiFont_{};
	std::vector<std::filesystem::path> modelFiles_;
	std::size_t currentModelIndex_ = 0;
	bool modelLoaded_ = false;
	bool hasPreviousModel_ = false;
	bool hasNextModel_ = false;
	bool settingsDirty_ = false;
	bool guiFontLoaded_ = false;
	std::future<ModelLoader::DecodedModel> pendingModel_;
	std::stop_source pendingModelStop_;
	std::vector<std::future<ModelLoader::DecodedModel>> canceledModels_;
	std::filesystem::path pendingPath_;
	std::chrono::steady_clock::time_point loadStarted_;
	LoadSource loadSource_ = LoadSource::Open;
	OpenError openError_ = OpenError::None;
};
