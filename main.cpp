#include "ViewerApplication.h"

int main()
{
    ViewerApplication application;
    if (!application.Initialize())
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
