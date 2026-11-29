#pragma once

#include "ToolbarPopup.h"

#include <cstdint>
#include <optional>
#include <string>

class CachePopup final : public ToolbarPopup
{
public:
	Rectangle GetBounds() const override;
	PopupClick HandleClick(Vector2 mousePosition, ToolbarSettings settings, ToolbarUpdate& update) override;
	void Draw(Vector2 mousePosition, ToolbarDrawSettings settings) const override;
	void SetCacheInfo(std::optional<std::uintmax_t> bytes, bool clearFailed);

private:
	Rectangle GetClearCacheButtonBounds() const;
	Rectangle GetAboutButtonBounds() const;

	std::string cacheSizeLabel_ = "Cache size unavailable";
	bool cacheClearFailed_ = false;
	bool cacheCanClear_ = false;
};
