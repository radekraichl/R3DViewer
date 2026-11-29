#include "RecentFilesPopup.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float RecentMenuMinWidth = 300.0f;
	constexpr float RecentMenuPadding = 10.0f;
	constexpr float RecentItemHeight = 28.0f;
	constexpr float RecentRemoveWidth = RecentItemHeight;

	Rectangle GetRecentRemoveBounds(Rectangle itemBounds)
	{
		itemBounds.width = std::min(itemBounds.width, RecentRemoveWidth);
		return itemBounds;
	}
}

void RecentFilesPopup::SetRecentFiles(
	const std::vector<std::filesystem::path>& recentFiles)
{
	recentFilenames_.clear();
	recentFilenames_.reserve(recentFiles.size());
	recentFilenameWidth_ = 0.0f;
	for (const auto& path : recentFiles)
	{
		const std::u8string name = path.filename().u8string();
		const std::string& filename = recentFilenames_.emplace_back(
			reinterpret_cast<const char*>(name.data()), name.size());
		recentFilenameWidth_ = std::max(recentFilenameWidth_, MeasureGuiText(filename.c_str()));
	}
}

bool RecentFilesPopup::Empty() const
{
	return recentFilenames_.empty();
}

Rectangle RecentFilesPopup::GetBounds() const
{
	const Rectangle buttonBounds = ToolbarLayout::GetRecentButtonBounds();
	const float height = static_cast<float>(
		std::max<std::size_t>(recentFilenames_.size(), 1)) *
		RecentItemHeight;
	const float right = GetScreenWidth() - ToolbarLayout::SideMargin;
	const float availableWidth = std::max(0.0f, right - ToolbarLayout::SideMargin);
	const float desiredWidth = std::max(RecentMenuMinWidth,
		std::ceil(recentFilenameWidth_) + RecentRemoveWidth + 2.0f * RecentMenuPadding);
	const float width = std::min(desiredWidth, availableWidth);
	return { std::min(buttonBounds.x, right - width), ToolbarLayout::ToolbarHeight + 8.0f, width, height };
}

Rectangle RecentFilesPopup::GetRecentFileBounds(std::size_t index) const
{
	const Rectangle menuBounds = GetBounds();
	return { menuBounds.x, menuBounds.y + static_cast<float>(index) *
				RecentItemHeight,
			menuBounds.width, RecentItemHeight };
}

PopupClick RecentFilesPopup::HandleClick(Vector2 mousePosition, ToolbarSettings, ToolbarUpdate& update)
{
	update.pointerOverToolbar = true;
	for (std::size_t index = 0; index < recentFilenames_.size(); ++index)
	{
		const Rectangle itemBounds = GetRecentFileBounds(index);
		if (CheckCollisionPointRec(mousePosition, GetRecentRemoveBounds(itemBounds)))
		{
			update.removeRecentFileIndex = static_cast<int>(index);
			break;
		}
		if (CheckCollisionPointRec(mousePosition, itemBounds))
		{
			update.recentFileIndex = static_cast<int>(index);
			break;
		}
	}
	return PopupClick::KeepOpen;
}

void RecentFilesPopup::Draw(Vector2 mousePosition, ToolbarDrawSettings) const
{
	const Rectangle menuBounds = GetBounds();
	DrawPopupRectangle(menuBounds, { 34, 37, 44, 255 });
	if (recentFilenames_.empty())
	{
		DrawGuiText("No recent files.",
			{ menuBounds.x + RecentMenuPadding,
			 menuBounds.y + (menuBounds.height - GUI_FONT_SIZE) * 0.5f },
			RAYWHITE);
	}
	for (std::size_t index = 0; index < recentFilenames_.size(); ++index)
	{
		const Rectangle itemBounds = GetRecentFileBounds(index);
		const Rectangle removeBounds = GetRecentRemoveBounds(itemBounds);
		const bool removeHovered = CheckCollisionPointRec(mousePosition, removeBounds);
		const bool hovered = !removeHovered && CheckCollisionPointRec(mousePosition, itemBounds);
		if (hovered)
		{
			const Color hoverColor{ 47, 111, 190, 255 };
			if (index == 0 || index + 1 == recentFilenames_.size())
			{
				DrawPopupRectangle(itemBounds, hoverColor);
			}
			else
			{
				DrawRectangleRec(itemBounds, hoverColor);
			}
		}

		const int crossX = static_cast<int>(std::round(removeBounds.x + removeBounds.width * 0.5f - 0.5f));
		const int crossY = static_cast<int>(std::round(removeBounds.y + removeBounds.height * 0.5f - 0.5f));
		const int crossRadius = static_cast<int>(std::min(4.0f, removeBounds.width * 0.25f));
		const Color crossColor = removeHovered ? Color{ 255, 130, 130, 255 } : RAYWHITE;
		for (int row = -crossRadius; row <= crossRadius; ++row)
		{
			const int left = std::max(-crossRadius, row - 1);
			const int right = std::min(crossRadius, row + 1);
			const int width = right - left + 1;
			DrawRectangle(crossX + left, crossY + row, width, 1, crossColor);
			DrawRectangle(crossX - right, crossY + row, width, 1, crossColor);
		}

		const float textX = itemBounds.x + RecentRemoveWidth + RecentMenuPadding;
		const float textWidth = itemBounds.width - RecentRemoveWidth - 2.0f * RecentMenuPadding;
		if (textWidth <= 0.0f)
		{
			continue;
		}
		const bool clipText = recentFilenameWidth_ > textWidth;
		if (clipText)
		{
			BeginScissorMode(static_cast<int>(textX),
				static_cast<int>(itemBounds.y), static_cast<int>(textWidth),
				static_cast<int>(itemBounds.height));
		}
		DrawGuiText(recentFilenames_[index].c_str(),
			{ textX,
			 itemBounds.y + (itemBounds.height - GUI_FONT_SIZE) * 0.5f },
			RAYWHITE);
		if (clipText)
		{
			EndScissorMode();
		}
	}
}
