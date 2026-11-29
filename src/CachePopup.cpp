#include "CachePopup.h"
#include "ToolbarDrawing.h"
#include "ToolbarLayout.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace
{
	constexpr float CachePopupPadding = 12.0f;
	constexpr char ClearCacheButtonLabel[] = "Clear cache";
	constexpr char AboutButtonLabel[] = "About";
	constexpr char ClearCacheErrorLabel[] = "Could not clear cache";
}

void CachePopup::SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed)
{
	cacheClearFailed_ = clearFailed;
	cacheCanClear_ = !bytes || *bytes > 0;
	if (!bytes)
	{
		cacheSizeLabel_ = "Cache size unavailable";
	}
	else if (*bytes >= 1024 * 1024)
	{
		cacheSizeLabel_ = std::format("Cache {:.2f} MiB", *bytes / (1024.0 * 1024.0));
	}
	else if (*bytes >= 1024)
	{
		cacheSizeLabel_ = std::format("Cache {:.2f} KiB", *bytes / 1024.0);
	}
	else
	{
		cacheSizeLabel_ = std::format("Cache {} B", *bytes);
	}
}

Rectangle CachePopup::GetBounds() const
{
	const float height = 2.0f * CachePopupPadding + GUI_FONT_SIZE +
		8.0f + 2.0f * TOOLBAR_BUTTON_HEIGHT + ToolbarLayout::ButtonGap;
	const float contentWidth = std::max({ GetButtonWidth(ClearCacheButtonLabel),
		std::ceil(MeasureGuiText(cacheSizeLabel_.c_str())),
		cacheClearFailed_ ? std::ceil(MeasureGuiText(ClearCacheErrorLabel)) : 0.0f });
	return { ToolbarLayout::SideMargin, ToolbarLayout::ToolbarHeight + 8.0f, contentWidth + 2.0f * CachePopupPadding,
		height + (cacheClearFailed_ ? GUI_FONT_SIZE + 8.0f : 0.0f) };
}

Rectangle CachePopup::GetClearCacheButtonBounds() const
{
	const Rectangle popup = GetBounds();
	return { popup.x + CachePopupPadding, popup.y + CachePopupPadding + GUI_FONT_SIZE + 8.0f,
		popup.width - 2.0f * CachePopupPadding, TOOLBAR_BUTTON_HEIGHT };
}

Rectangle CachePopup::GetAboutButtonBounds() const
{
	Rectangle bounds = GetClearCacheButtonBounds();
	bounds.y += bounds.height + ToolbarLayout::ButtonGap;
	return bounds;
}

PopupClick CachePopup::HandleClick(Vector2 mousePosition, ToolbarSettings, ToolbarUpdate& update)
{
	if (CheckCollisionPointRec(mousePosition, GetAboutButtonBounds()))
	{
		update.pointerOverToolbar = true;
		return PopupClick::OpenAbout;
	}
	if (!CheckCollisionPointRec(mousePosition, GetBounds()))
	{
		return PopupClick::Close;
	}
	update.clearCacheRequested = cacheCanClear_ &&
		CheckCollisionPointRec(mousePosition, GetClearCacheButtonBounds());
	return PopupClick::KeepOpen;
}

void CachePopup::Draw(Vector2 mousePosition, ToolbarDrawSettings) const
{
	const Rectangle popup = GetBounds();
	DrawPopupRectangle(popup, { 34, 37, 44, 255 });
	const float sizeLabelX = popup.x + (popup.width - MeasureGuiText(cacheSizeLabel_.c_str())) * 0.5f;
	DrawGuiText(cacheSizeLabel_.c_str(),
		{ sizeLabelX, popup.y + CachePopupPadding }, RAYWHITE);
	const Rectangle clearButton = GetClearCacheButtonBounds();
	DrawButton(clearButton, ClearCacheButtonLabel,
		CheckCollisionPointRec(mousePosition, clearButton), cacheCanClear_);
	const Rectangle aboutButton = GetAboutButtonBounds();
	DrawButton(aboutButton, AboutButtonLabel,
		CheckCollisionPointRec(mousePosition, aboutButton), true);
	if (cacheClearFailed_)
	{
		DrawGuiText(ClearCacheErrorLabel,
			{ aboutButton.x, aboutButton.y + aboutButton.height + 8.0f },
			{ 255, 130, 130, 255 });
	}
}
