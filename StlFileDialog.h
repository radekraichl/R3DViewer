#pragma once

#include <filesystem>

enum class StlFileDialogResult
{
    Selected,
    Cancelled,
    Failed
};

class StlFileDialog
{
public:
    StlFileDialogResult Open(
        void* ownerWindow,
        const std::filesystem::path& initialDirectory,
        std::filesystem::path& selectedFile) const;
};
