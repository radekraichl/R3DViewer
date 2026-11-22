#pragma once

#include <filesystem>

enum class ModelFileDialogResult
{
    Selected,
    Cancelled,
    Failed
};

class ModelFileDialog
{
public:
    ModelFileDialogResult Open(
        void* ownerWindow,
        const std::filesystem::path& initialDirectory,
        std::filesystem::path& selectedFile) const;
};
