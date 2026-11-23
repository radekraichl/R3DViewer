#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>

#include "ModelFileDialog.h"

#include <vector>

#pragma comment(lib, "Comdlg32.lib")

ModelFileDialogResult ModelFileDialog::Open(
    void* ownerWindow,
    const std::filesystem::path& initialDirectory,
    std::filesystem::path& selectedFile) const
{
    std::vector<wchar_t> fileName(32768, L'\0');
    const std::wstring startingDirectory = initialDirectory.wstring();
    constexpr wchar_t fileFilter[] =
        L"Supported 3D models (*.stl;*.3mf;*.step;*.stp;*.obj)\0*.stl;*.3mf;*.step;*.stp;*.obj\0"
        L"STL files (*.stl)\0*.stl\0"
        L"3MF files (*.3mf)\0*.3mf\0"
        L"STEP files (*.step;*.stp)\0*.step;*.stp\0"
        L"OBJ files (*.obj)\0*.obj\0\0";

    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = static_cast<HWND>(ownerWindow);
    dialog.lpstrFilter = fileFilter;
    dialog.lpstrFile = fileName.data();
    dialog.nMaxFile = static_cast<DWORD>(fileName.size());
    dialog.lpstrInitialDir = startingDirectory.empty() ? nullptr : startingDirectory.c_str();
    dialog.lpstrDefExt = nullptr;
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                   OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&dialog))
    {
        selectedFile = fileName.data();
        return ModelFileDialogResult::Selected;
    }

    return CommDlgExtendedError() == 0
        ? ModelFileDialogResult::Cancelled
        : ModelFileDialogResult::Failed;
}
