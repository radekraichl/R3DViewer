#pragma once

namespace ToolbarDialogs
{
	bool IsErrorDialogDismissed();
	void DrawErrorDialog(const char* message);
	bool IsAboutDialogDismissed();
	void DrawAboutDialog();
}
