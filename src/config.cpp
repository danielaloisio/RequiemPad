#include "config.h"

#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace {

FILE* g_log = nullptr;

struct SourceInfo {
    int source;
    const wchar_t* name;
    const wchar_t* normal;   // default in [Buttons]
    const wchar_t* modified; // default in [ModifierButtons]; nullptr = same as normal
};

// Defaults follow "Default Controls" in the manual (pages 16-17).
constexpr SourceInfo kSources[] = {
    {SRC_MOVE_UP,    L"MoveUp",    L"E", nullptr},
    {SRC_MOVE_DOWN,  L"MoveDown",  L"D", nullptr},
    {SRC_MOVE_LEFT,  L"MoveLeft",  L"S", nullptr},
    {SRC_MOVE_RIGHT, L"MoveRight", L"F", nullptr},
    {SRC_RT, L"RT", L"Mouse1", L"T"},
    {SRC_LT, L"LT", L"Mouse2", L"R"},
    {SDL_CONTROLLER_BUTTON_A, L"A", L"Space", L"Enter"},
    {SDL_CONTROLLER_BUTTON_B, L"B", L"C", nullptr},
    {SDL_CONTROLLER_BUTTON_X, L"X", L"Tab", nullptr},
    {SDL_CONTROLLER_BUTTON_Y, L"Y", L"A", nullptr},
    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  L"LB", L"Modifier", nullptr},
    {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, L"RB", L"W", L"Q"},
    {SDL_CONTROLLER_BUTTON_LEFTSTICK,  L"L3", L"LeftShift", nullptr},
    {SDL_CONTROLLER_BUTTON_RIGHTSTICK, L"R3", L"G", nullptr},
    {SDL_CONTROLLER_BUTTON_DPAD_UP,    L"DPadUp",    L"V", L"Insert"},
    {SDL_CONTROLLER_BUTTON_DPAD_LEFT,  L"DPadLeft",  L"Z", L"Home"},
    {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, L"DPadRight", L"X", L"PageUp"},
    {SDL_CONTROLLER_BUTTON_DPAD_DOWN,  L"DPadDown",  L"RightBracket", L"LeftBracket"},
    {SDL_CONTROLLER_BUTTON_START, L"Start", L"Escape", L"F6"},
    {SDL_CONTROLLER_BUTTON_BACK,  L"Back",  L"F1", L"F5"},
    {SDL_CONTROLLER_BUTTON_TOUCHPAD, L"Touchpad", L"A", nullptr},
    {SDL_CONTROLLER_BUTTON_MISC1,    L"Misc1",    L"None", nullptr},
    {SDL_CONTROLLER_BUTTON_PADDLE1, L"Paddle1", L"None", nullptr},
    {SDL_CONTROLLER_BUTTON_PADDLE2, L"Paddle2", L"None", nullptr},
    {SDL_CONTROLLER_BUTTON_PADDLE3, L"Paddle3", L"None", nullptr},
    {SDL_CONTROLLER_BUTTON_PADDLE4, L"Paddle4", L"None", nullptr},
};

// Reads a value without its comment (;) or trailing spaces. "" if it does not exist.
std::string readValue(const std::wstring& ini, const wchar_t* section, const wchar_t* key) {
    wchar_t buf[128];
    GetPrivateProfileStringW(section, key, L"", buf, 128, ini.c_str());
    std::string s;
    for (const wchar_t* p = buf; *p && *p != L';'; ++p) s += *p < 128 ? static_cast<char>(*p) : '?';
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    return s;
}

std::string narrow(const wchar_t* w) {
    std::string s;
    for (; *w; ++w) s += static_cast<char>(*w);
    return s;
}

void readFloat(const std::wstring& ini, const wchar_t* section, const wchar_t* key, float& v, float lo, float hi) {
    const std::string s = readValue(ini, section, key);
    if (s.empty()) return;
    char* end = nullptr;
    const float f = std::strtof(s.c_str(), &end);
    if (end == s.c_str() || *end || !(f >= lo && f <= hi)) {
        logLine("INI: %s=%s is invalid (accepts %g to %g, with a decimal point)", narrow(key).c_str(), s.c_str(), lo, hi);
        return;
    }
    v = f;
}

} // namespace

void logOpen(const std::wstring& path) { g_log = _wfopen(path.c_str(), L"w"); }

void logLine(const char* fmt, ...) {
    if (!g_log) return;
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(g_log, fmt, ap);
    va_end(ap);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

void Config::load(const std::wstring& ini) {
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES)
        logLine("RequiemPad.ini not found; using defaults");

    readFloat(ini, L"Sticks", L"MoveDeadzone", moveDeadzone, 0, 0.9f);
    readFloat(ini, L"Sticks", L"LookDeadzone", lookDeadzone, 0, 0.9f);
    readFloat(ini, L"Sticks", L"TriggerThreshold", triggerThreshold, 0.01f, 0.95f);
    readFloat(ini, L"Sticks", L"LookSpeedX", lookSpeedX, 0, 20000);
    readFloat(ini, L"Sticks", L"LookSpeedY", lookSpeedY, 0, 20000);
    readFloat(ini, L"Sticks", L"LookCurve", lookCurve, 1, 5);
    float inv = invertY;
    readFloat(ini, L"Sticks", L"InvertY", inv, 0, 1);
    invertY = inv != 0;

    for (const auto& s : kSources) {
        parseAction(narrow(s.normal).c_str(), map[0][s.source]);
        std::string v = readValue(ini, L"Buttons", s.name);
        if (!v.empty() && !parseAction(v.c_str(), map[0][s.source])) {
            logLine("INI: [Buttons] %s=%s is unknown", narrow(s.name).c_str(), v.c_str());
            parseAction(narrow(s.normal).c_str(), map[0][s.source]);
        }
        // Without its own entry, the second layer repeats the first.
        map[1][s.source] = map[0][s.source];
        if (s.modified) parseAction(narrow(s.modified).c_str(), map[1][s.source]);
        const Action fallback = map[1][s.source];
        v = readValue(ini, L"ModifierButtons", s.name);
        if (!v.empty() && !parseAction(v.c_str(), map[1][s.source])) {
            logLine("INI: [ModifierButtons] %s=%s is unknown", narrow(s.name).c_str(), v.c_str());
            map[1][s.source] = fallback;
        }
    }
    logLine("Configuration loaded");
}
