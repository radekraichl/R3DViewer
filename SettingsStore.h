#pragma once

#include "ViewerSettings.h"

class SettingsStore
{
public:
    ViewerSettings Load() const;
    bool Save(const ViewerSettings& settings) const;
};
