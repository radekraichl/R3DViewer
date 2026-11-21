#pragma once

class WindowsTitleBarTheme
{
public:
    void Initialize();
    void Update();

private:
    void* window_ = nullptr;
    bool hasAppliedTheme_ = false;
    bool appliedDarkTheme_ = false;
    bool warningLogged_ = false;
    double nextThemeCheck_ = 0.0;
};
