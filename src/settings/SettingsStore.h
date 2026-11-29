#pragma once

#include "Settings.h"

class SettingsStore
{
public:
	Settings Load() const;
	bool Save(const Settings& settings) const;
};
