#pragma once

#include "raylib.h"

#include <string>

struct ViewerSettings
{
    bool showFloor = true;
    Color modelColor = {220, 220, 220, 255};
    Color floorColor = {48, 52, 60, 255};
    std::string lastModelPath;
};
