#include "Application.h"

int wmain(int argc, wchar_t** argv)
{
	Application application;
	const std::filesystem::path startupPath = argc > 1 ? argv[1] : L"";
	if (!application.Initialize(startupPath))
	{
		return 1;
	}
	while (!application.ShouldClose())
	{
		application.Update();
		application.Draw();
	}

	return 0;
}
