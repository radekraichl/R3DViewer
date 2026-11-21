#include "ViewerApplication.h"

int main(int argc, char** argv)
{
    ViewerApplication application;
    if (!application.Initialize())
    {
        return 1;
    }
    if (argc > 1)
    {
        application.OpenModel(std::filesystem::path(argv[1]));
    }

    while (!application.ShouldClose())
    {
        application.Update();
        application.Draw();
    }

    return 0;
}
