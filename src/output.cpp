#include "output.h"

#include <windows.h>
#include <cstdlib>
#include <cstring>

namespace {

struct KeyName { const char* name; int code; };

// Scancodes (physical position, US layout names). DirectInput reads scancodes,
// so sending only virtual keys would not work in the game.
constexpr KeyName kKeys[] = {
    {"Escape", 0x01}, {"1", 0x02}, {"2", 0x03}, {"3", 0x04}, {"4", 0x05}, {"5", 0x06},
    {"6", 0x07}, {"7", 0x08}, {"8", 0x09}, {"9", 0x0A}, {"0", 0x0B}, {"Minus", 0x0C},
    {"Equals", 0x0D}, {"Backspace", 0x0E}, {"Tab", 0x0F},
    {"Q", 0x10}, {"W", 0x11}, {"E", 0x12}, {"R", 0x13}, {"T", 0x14}, {"Y", 0x15},
    {"U", 0x16}, {"I", 0x17}, {"O", 0x18}, {"P", 0x19}, {"LeftBracket", 0x1A},
    {"RightBracket", 0x1B}, {"Enter", 0x1C}, {"LeftCtrl", 0x1D},
    {"A", 0x1E}, {"S", 0x1F}, {"D", 0x20}, {"F", 0x21}, {"G", 0x22}, {"H", 0x23},
    {"J", 0x24}, {"K", 0x25}, {"L", 0x26}, {"Semicolon", 0x27}, {"Apostrophe", 0x28},
    {"Grave", 0x29}, {"LeftShift", 0x2A}, {"Backslash", 0x2B},
    {"Z", 0x2C}, {"X", 0x2D}, {"C", 0x2E}, {"V", 0x2F}, {"B", 0x30}, {"N", 0x31},
    {"M", 0x32}, {"Comma", 0x33}, {"Period", 0x34}, {"Slash", 0x35}, {"RightShift", 0x36},
    {"NumMultiply", 0x37}, {"LeftAlt", 0x38}, {"Space", 0x39}, {"CapsLock", 0x3A},
    {"F1", 0x3B}, {"F2", 0x3C}, {"F3", 0x3D}, {"F4", 0x3E}, {"F5", 0x3F}, {"F6", 0x40},
    {"F7", 0x41}, {"F8", 0x42}, {"F9", 0x43}, {"F10", 0x44}, {"F11", 0x57}, {"F12", 0x58},
    {"Num7", 0x47}, {"Num8", 0x48}, {"Num9", 0x49}, {"NumMinus", 0x4A}, {"Num4", 0x4B},
    {"Num5", 0x4C}, {"Num6", 0x4D}, {"NumPlus", 0x4E}, {"Num1", 0x4F}, {"Num2", 0x50},
    {"Num3", 0x51}, {"Num0", 0x52}, {"NumPeriod", 0x53},
    {"NumEnter", 0x11C}, {"RightCtrl", 0x11D}, {"NumDivide", 0x135}, {"RightAlt", 0x138},
    {"Home", 0x147}, {"Up", 0x148}, {"PageUp", 0x149}, {"Left", 0x14B}, {"Right", 0x14D},
    {"End", 0x14F}, {"Down", 0x150}, {"PageDown", 0x151}, {"Insert", 0x152}, {"Delete", 0x153},
};

} // namespace

bool parseAction(const char* name, Action& out) {
    using K = Action::Kind;
    out = {};
    if (!*name || !_stricmp(name, "None")) return true;
    if (!_stricmp(name, "Modifier")) { out = {K::Modifier, 0}; return true; }
    if (!_stricmp(name, "WheelUp")) { out = {K::Wheel, 1}; return true; }
    if (!_stricmp(name, "WheelDown")) { out = {K::Wheel, -1}; return true; }
    if (!_strnicmp(name, "Mouse", 5) && name[5] >= '1' && name[5] <= '5' && !name[6]) {
        out = {K::MouseButton, name[5] - '1'};
        return true;
    }
    for (const auto& k : kKeys)
        if (!_stricmp(name, k.name)) { out = {K::Key, k.code}; return true; }
    return false;
}

void Output::beginFrame() { want_.fill(false); }

void Output::want(const Action& a) {
    if (a.kind == Action::Kind::Key) want_[a.code] = true;
    else if (a.kind == Action::Kind::MouseButton) want_[kMouseBase + a.code] = true;
}

void Output::commit() {
    for (int id = 0; id < kCount; ++id)
        if (want_[id] != held_[id]) send(id, want_[id]);
}

void Output::releaseAll() {
    beginFrame();
    commit();
}

void Output::send(int id, bool down) {
    INPUT in{};
    if (id < kMouseBase) {
        in.type = INPUT_KEYBOARD;
        in.ki.wScan = static_cast<WORD>(id & 0xFF);
        in.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP)
                      | ((id & 0x100) ? KEYEVENTF_EXTENDEDKEY : 0);
    } else {
        static constexpr DWORD kDown[] = {MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN,
            MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_XDOWN, MOUSEEVENTF_XDOWN};
        static constexpr DWORD kUp[] = {MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP,
            MOUSEEVENTF_MIDDLEUP, MOUSEEVENTF_XUP, MOUSEEVENTF_XUP};
        const int b = id - kMouseBase;
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = down ? kDown[b] : kUp[b];
        if (b >= 3) in.mi.mouseData = b == 3 ? XBUTTON1 : XBUTTON2;
    }
    // If sending fails, held_ does not change and the next frame tries again.
    if (SendInput(1, &in, sizeof in) == 1) held_[id] = down;
}

void Output::pulse(const Action& a) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_WHEEL;
    in.mi.mouseData = static_cast<DWORD>(a.code * WHEEL_DELTA);
    SendInput(1, &in, sizeof in);
}

void Output::moveMouse(int dx, int dy) {
    if (!dx && !dy) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    SendInput(1, &in, sizeof in);
}
