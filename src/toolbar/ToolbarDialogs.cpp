#include "ToolbarDialogs.h"
#include "ToolbarDrawing.h"
#include "../app/Config.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace
{
	constexpr char ErrorDialogTitle[] = "Unable to open file";
	constexpr char DialogButtonLabel[] = "OK";
	constexpr float DialogPadding = 20.0f;
	constexpr float DialogLineHeight = GUI_FONT_SIZE + 8.0f;
	constexpr float DialogButtonMinWidth = 100.0f;
	constexpr std::initializer_list<const char*> AboutLines{
		"R3DViewer",
		"2026 - Radek Raichl",
		"Codex CLI, Copilot CLI, ChatGPT, Claude",
		"\n",
		"radekraichl@gmail.com",
		"github.com/radekraichl",
		"\n",
		"PolyForm Noncommercial License 1.0.0",
		"Noncommercial use, modification and sharing",
		"\n"
	};

	float GetDialogHeight(std::size_t lineCount)
	{
		return 2.0f * DialogPadding + lineCount * DialogLineHeight + TOOLBAR_BUTTON_HEIGHT;
	}

	Rectangle GetDialogButtonBounds(float height)
	{
		const float width = std::max(DialogButtonMinWidth, GetButtonWidth(DialogButtonLabel));
		return { std::round((GetScreenWidth() - width) * 0.5f),
			std::round((GetScreenHeight() + height) * 0.5f) -
				DialogPadding - TOOLBAR_BUTTON_HEIGHT,
			width, TOOLBAR_BUTTON_HEIGHT };
	}

	bool IsDialogDismissed(std::size_t lineCount)
	{
		return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) ||
			IsKeyPressed(KEY_KP_ENTER) ||
			(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
				CheckCollisionPointRec(GetMousePosition(), GetDialogButtonBounds(GetDialogHeight(lineCount))));
	}

	void DrawDialog(std::initializer_list<const char*> lines, Color titleColor)
	{
		float contentWidth = DialogButtonMinWidth;
		for (const char* line : lines)
		{
			contentWidth = std::max(contentWidth, MeasureGuiText(line));
		}
		const float width = std::ceil(contentWidth) + 2.0f * DialogPadding;
		const float height = GetDialogHeight(lines.size());
		const Rectangle bounds{ std::round((GetScreenWidth() - width) * 0.5f),
			std::round((GetScreenHeight() - height) * 0.5f), width, height };
		DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), { 0, 0, 0, 140 });
		DrawPopupRectangle(bounds, { 34, 37, 44, 255 });
		float y = bounds.y + DialogPadding;
		Color lineColor = titleColor;
		for (const char* line : lines)
		{
			DrawGuiText(line, { bounds.x + (bounds.width - MeasureGuiText(line)) * 0.5f, y }, lineColor);
			y += DialogLineHeight;
			lineColor = RAYWHITE;
		}
		const Rectangle buttonBounds = GetDialogButtonBounds(height);
		DrawButton(buttonBounds, DialogButtonLabel,
			CheckCollisionPointRec(GetMousePosition(), buttonBounds), true);
	}
}

bool ToolbarDialogs::IsErrorDialogDismissed()
{
	return IsDialogDismissed(2);
}

void ToolbarDialogs::DrawErrorDialog(const char* message)
{
	DrawDialog({ ErrorDialogTitle, message }, { 255, 130, 130, 255 });
}

bool ToolbarDialogs::IsAboutDialogDismissed()
{
	return IsDialogDismissed(AboutLines.size());
}

void ToolbarDialogs::DrawAboutDialog()
{
	DrawDialog(AboutLines, RAYWHITE);
}
