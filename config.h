
#pragma once

#include <cstddef>
#include <cstdint>

// window
inline constexpr int DEFAULT_WINDOW_WIDTH = 1000;
inline constexpr int DEFAULT_WINDOW_HEIGHT = 700;
inline constexpr int MIN_WINDOW_HEIGHT = 300;

// GUI
inline constexpr int GUI_FONT_SIZE = 18;
inline constexpr float TOOLBAR_BUTTON_HEIGHT = 22.0f;
inline constexpr float TOOLBAR_BUTTON_HORIZONTAL_PADDING = 6.0f; // per side, in pixels
inline constexpr float TOOLBAR_POPUP_CORNER_RADIUS = 6.0f; // pixels
inline constexpr float VIEWPORT_NAVIGATION_ARROW_RADIUS = 14.0f; // pixels

// camera
inline constexpr float MIN_CAMERA_ZOOM_DISTANCE = 0.1f;

// floor
inline constexpr float DEFAULT_FLOOR_OPACITY = 1.0f;

// lighting
inline constexpr float DEFAULT_LIGHTING_AMBIENT = 0.35f;
inline constexpr float DEFAULT_LIGHTING_BRIGHTNESS = 1.0f;
inline constexpr float MIN_LIGHTING_AMBIENT = 0.20f;
inline constexpr float MAX_LIGHTING_AMBIENT = 0.50f;
inline constexpr float MIN_LIGHTING_BRIGHTNESS = 0.5f;
inline constexpr float MAX_LIGHTING_BRIGHTNESS = 1.5f;
inline constexpr float LIGHTING_SPECULAR_STRENGTH = 0.30f; // 0 disables highlights

inline constexpr float DEFAULT_LIGHTING_ANGLE_OFFSET = 0.0f;
inline constexpr float MIN_LIGHTING_ANGLE_OFFSET = -30.0f;
inline constexpr float MAX_LIGHTING_ANGLE_OFFSET = 30.0f;
inline constexpr float DEFAULT_LIGHTING_ELEVATION_OFFSET = 0.0f;
inline constexpr float MIN_LIGHTING_ELEVATION_OFFSET = -30.0f;
inline constexpr float MAX_LIGHTING_ELEVATION_OFFSET = 30.0f;

// files
inline constexpr bool ENABLE_STEP_MESH_CACHE = true;
inline constexpr bool ENABLE_3MF_MESH_CACHE = true;
inline constexpr bool SHOW_MODEL_LOADING_TIMER = false;
inline constexpr double MODEL_LOADING_MESSAGE_DELAY_SECONDS = 1.0;
inline constexpr std::size_t DEFAULT_RECENT_FILES_COUNT = 15;
inline constexpr std::size_t MAX_RECENT_FILES_COUNT = 20;
inline constexpr std::uint64_t GEOMETRY_CACHE_MAX_BYTES = 1024ull * 1024 * 1024;
