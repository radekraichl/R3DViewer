#pragma once

struct ToolbarUpdate
{
	bool pointerOverToolbar = false;
	bool floorChanged = false;
	bool resetViewRequested = false;
	bool openModelRequested = false;
	bool cacheMenuOpened = false;
	bool clearCacheRequested = false;
	bool previousModelRequested = false;
	bool nextModelRequested = false;
	int recentFileIndex = -1;
	int removeRecentFileIndex = -1;
	bool modelColorChanged = false;
	bool floorColorChanged = false;
	bool floorOpacityChanged = false;
	bool lightingChanged = false;
};
