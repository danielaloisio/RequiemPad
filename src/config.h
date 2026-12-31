#pragma once
#include <SDL.h>
#include <string>

#include "output.h"

// Input sources: SDL buttons followed by the triggers and the left stick directions.
enum Source {
    SRC_LT = SDL_CONTROLLER_BUTTON_MAX,
    SRC_RT,
    SRC_MOVE_UP,
    SRC_MOVE_DOWN,
    SRC_MOVE_LEFT,
    SRC_MOVE_RIGHT,
    SRC_COUNT
};

struct Config {
    float moveDeadzone = 0.25f;
    float lookDeadzone = 0.12f;
    float triggerThreshold = 0.25f;
    float lookSpeedX = 1400.0f; // mouse counts per second with the stick fully tilted
    float lookSpeedY = 1000.0f;
    float lookCurve = 1.8f;     // 1 = linear; higher = more precision near the center
    bool invertY = false;
    Action map[2][SRC_COUNT];   // [0] normal, [1] with Modifier held

    void load(const std::wstring& iniPath);
};

void logLine(const char* fmt, ...);
void logOpen(const std::wstring& path);
