#pragma once

#include "ToolbarPopup.h"

#include <filesystem>
#include <string>
#include <vector>

class RecentFilesPopup final : public ToolbarPopup
{
public:
	Rectangle GetBounds() const override;
	PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;
	void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const override;
	void SetRecentFiles(const std::vector<std::filesystem::path>& recentFiles);
	bool Empty() const;

private:
	Rectangle GetRecentFileBounds(std::size_t index) const;

	std::vector<std::string> recentFilenames_;
	float recentFilenameWidth_ = 0.0f;
};
