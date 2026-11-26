#pragma once

#include "CameraController.h"
#include "Lighting.h"
#include "SettingsStore.h"
#include "ModelFileDialog.h"
#include "ModelLoader.h"
#include "ViewerToolbar.h"
#include "ViewerWindow.h"
#include "WindowsTitleBarTheme.h"

#include <filesystem>
#include <chrono>
#include <future>
#include <stop_token>
#include <string>
#include <vector>

class ViewerApplication
{
public:
	~ViewerApplication();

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

	ViewerWindow window_;
	SettingsStore settingsStore_;
	ViewerSettings settings_;
	ModelFileDialog modelFileDialog_;
	std::filesystem::path modelPath_;
	ModelLoader model_;
	Lighting lighting_;
	CameraController camera_;
	ViewerToolbar toolbar_;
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
