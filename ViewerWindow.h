#pragma once

#include <memory>

struct WindowResizeHook;

class ViewerWindow
{
public:
    using ResizeRenderCallback = void (*)(void*);

    ViewerWindow();
    ~ViewerWindow();

    ViewerWindow(const ViewerWindow&) = delete;
    ViewerWindow& operator=(const ViewerWindow&) = delete;

    bool Initialize();
    bool ShouldClose() const;
    void SetResizeRenderCallback(ResizeRenderCallback callback, void* context);

private:
    bool initialized_ = false;
    std::unique_ptr<WindowResizeHook> resizeHook_;
};
