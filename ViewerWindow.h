#pragma once

#include <filesystem>
#include <memory>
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

    bool Initialize();
    bool ShouldClose() const;
    void SetModelTitle(const std::filesystem::path& modelPath);
    void ShowErrorMessage(const std::wstring& message);
    void* GetNativeHandle() const;
    void SetResizeRenderCallback(ResizeRenderCallback callback, void* context);

private:
    bool initialized_ = false;
    std::unique_ptr<WindowResizeHook> resizeHook_;
};
