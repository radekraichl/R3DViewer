#pragma once

#include <memory>
#include <optional>

struct WindowResizeHook;

class Window
{
public:
	using ResizeRenderCallback = void (*)(void*);

	Window();
	~Window();

	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	bool Initialize(int width, int height, std::optional<int> x, std::optional<int> y);
	bool ShouldClose() const;
	void* GetNativeHandle() const;
	void SetResizeRenderCallback(ResizeRenderCallback callback, void* context);

private:
	bool initialized_ = false;
	std::unique_ptr<WindowResizeHook> resizeHook_;
};
