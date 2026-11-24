#pragma once

#include <memory>
#include <optional>
#include <string>

struct WindowResizeHook;

class ViewerWindow
{
public:
	using ResizeRenderCallback = void (*)(void*);

	ViewerWindow();
	~ViewerWindow();

	ViewerWindow(const ViewerWindow&) = delete;
	ViewerWindow& operator=(const ViewerWindow&) = delete;

	bool Initialize(int width, int height, std::optional<int> x, std::optional<int> y);
	bool ShouldClose() const;
	void ShowErrorMessage(const std::wstring& message);
	void* GetNativeHandle() const;
	void SetResizeRenderCallback(ResizeRenderCallback callback, void* context);

private:
	bool initialized_ = false;
	std::unique_ptr<WindowResizeHook> resizeHook_;
};
