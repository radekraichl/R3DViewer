#include "ViewerApplication.h"

int main(int argc, char** argv)
{
	ViewerApplication application;
	const std::filesystem::path startupPath = argc > 1 ? argv[1] : "";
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
