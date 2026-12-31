#include "pad.h"

#include <SDL.h>
#include <algorithm>
#include <cmath>

#include "config.h"
#include "output.h"

namespace {

Output g_out;

struct Stick { float x, y; };

// Radial dead zone, rescaled to start at 0 just past the edge.
Stick readStick(SDL_GameController* pad, SDL_GameControllerAxis ax, SDL_GameControllerAxis ay, float dead) {
    const float x = SDL_GameControllerGetAxis(pad, ax) / 32767.0f;
    const float y = SDL_GameControllerGetAxis(pad, ay) / 32767.0f;
    const float mag = std::sqrt(x * x + y * y);
    if (mag <= dead) return {0, 0};
    const float scaled = std::min(1.0f, (mag - dead) / (1.0f - dead));
    return {x / mag * scaled, y / mag * scaled};
}

bool gameHasFocus() {
    DWORD pid = 0;
    const HWND w = GetForegroundWindow();
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

FILETIME modifiedTime(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d);
    return d.ftLastWriteTime;
}

class Mapper {
public:
    void update(SDL_GameController* pad, const Config& cfg, float dt) {
        bool now[SRC_COUNT] = {};
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b)
            now[b] = SDL_GameControllerGetButton(pad, static_cast<SDL_GameControllerButton>(b)) != 0;
        now[SRC_LT] = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > cfg.triggerThreshold * 32767;
        now[SRC_RT] = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > cfg.triggerThreshold * 32767;

        const Stick mv = readStick(pad, SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, cfg.moveDeadzone);
        // 0.38 ~ sin(22.5 degrees): splits the circle into 8 equal directions.
        const float edge = 0.38f * std::sqrt(mv.x * mv.x + mv.y * mv.y);
        now[SRC_MOVE_UP] = mv.y < -edge;
        now[SRC_MOVE_DOWN] = mv.y > edge;
        now[SRC_MOVE_LEFT] = mv.x < -edge;
        now[SRC_MOVE_RIGHT] = mv.x > edge;

        int layer = 0;
        for (int s = 0; s < SRC_COUNT; ++s)
            if (now[s] && cfg.map[0][s].kind == Action::Kind::Modifier) layer = 1;

        g_out.beginFrame();
        for (int s = 0; s < SRC_COUNT; ++s) {
            if (now[s] && !prev_[s]) {
                // The action stays latched until release, even if Modifier changes midway.
                active_[s] = cfg.map[layer][s];
                if (active_[s].kind == Action::Kind::Wheel) g_out.pulse(active_[s]);
            }
            if (now[s]) g_out.want(active_[s]);
            prev_[s] = now[s];
        }
        g_out.commit();

        const Stick look = readStick(pad, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY, cfg.lookDeadzone);
        const float mag = std::sqrt(look.x * look.x + look.y * look.y);
        const float gain = mag > 0 ? std::pow(mag, cfg.lookCurve - 1.0f) * dt : 0;
        remX_ += look.x * gain * cfg.lookSpeedX;
        remY_ += look.y * gain * cfg.lookSpeedY * (cfg.invertY ? -1.0f : 1.0f);
        // Keep the fraction so slow movements are not lost to rounding.
        const int dx = static_cast<int>(remX_), dy = static_cast<int>(remY_);
        remX_ -= dx;
        remY_ -= dy;
        g_out.moveMouse(dx, dy);
    }

    void reset() {
        g_out.releaseAll();
        // Buttons still held only count again after being released.
        for (int s = 0; s < SRC_COUNT; ++s) { prev_[s] = true; active_[s] = {}; }
        remX_ = remY_ = 0;
    }

private:
    bool prev_[SRC_COUNT] = {};
    Action active_[SRC_COUNT];
    float remX_ = 0, remY_ = 0;
};

SDL_GameController* openFirst() {
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!SDL_IsGameController(i)) continue;
        if (SDL_GameController* pad = SDL_GameControllerOpen(i)) {
            logLine("Controller connected: %s (SDL type %d)", SDL_GameControllerName(pad),
                    static_cast<int>(SDL_GameControllerGetType(pad)));
            return pad;
        }
    }
    return nullptr;
}

#ifdef REQUIEMPAD_SELFTEST
void selfTestStep(SDL_GameController* pad, float t) {
    SDL_Joystick* j = SDL_GameControllerGetJoystick(pad);
    const auto during = [t](float a, float b) { return t >= a && t < b; };
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_A, during(1.0f, 1.3f));
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_LEFTY, during(1.5f, 1.8f) ? -32767 : 0);
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, during(2.0f, 2.3f) ? 32767 : -32768);
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_RIGHTX, during(2.5f, 2.8f) ? 32767 : 0);
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, during(3.0f, 3.6f));
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_DPAD_UP, during(3.2f, 3.8f));
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, during(4.0f, 4.2f));
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_B, t >= 4.5f); // still held on exit
}
#endif

} // namespace

void padReleaseAll() { g_out.releaseAll(); }

DWORD WINAPI padThread(LPVOID module) {
    // Avoid running twice if dinput.dll and RequiemPad.asi are loaded together.
    wchar_t name[64];
    wsprintfW(name, L"Local\\RequiemPad-%lu", GetCurrentProcessId());
    CreateMutexW(nullptr, TRUE, name);
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(static_cast<HMODULE>(module), buf, MAX_PATH - 1);
    std::wstring dir(buf);
    dir.erase(dir.find_last_of(L"\\/") + 1);
    const std::wstring ini = dir + L"RequiemPad.ini";
    logOpen(dir + L"RequiemPad.log");

    Config cfg;
    cfg.load(ini);
    FILETIME stamp = modifiedTime(ini);

    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // SDL has no window of its own: without this it would discard input. Focus is checked below.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4, "1");
    if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0) {
        logLine("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    SDL_version v;
    SDL_GetVersion(&v);
    logLine("SDL %d.%d.%d started; waiting for controller", v.major, v.minor, v.patch);

#ifdef REQUIEMPAD_SELFTEST
    SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    const Uint64 t0 = SDL_GetPerformanceCounter();
#endif

    Mapper mapper;
    SDL_GameController* pad = nullptr;
    bool active = false;
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    Uint64 last = SDL_GetPerformanceCounter();
    Uint32 nextIniCheck = 0;

    for (;;) {
        SDL_Delay(4); // ~250 Hz
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
                ev.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                logLine("Controller disconnected");
                SDL_GameControllerClose(pad);
                pad = nullptr;
            }
        }
        if (!pad) pad = openFirst();

        const Uint64 now = SDL_GetPerformanceCounter();
        const float dt = std::min(0.05f, static_cast<float>((now - last) / freq));
        last = now;

#ifdef REQUIEMPAD_SELFTEST
        if (pad) selfTestStep(pad, static_cast<float>((now - t0) / freq));
#endif

        if (SDL_TICKS_PASSED(SDL_GetTicks(), nextIniCheck)) {
            nextIniCheck = SDL_GetTicks() + 1000;
            const FILETIME m = modifiedTime(ini);
            if (CompareFileTime(&m, &stamp) != 0) {
                stamp = m;
                cfg = Config{};
                cfg.load(ini);
                mapper.reset();
            }
        }

        const bool nowActive = pad && gameHasFocus();
        if (active && !nowActive) mapper.reset();
        active = nowActive;
        if (active) mapper.update(pad, cfg, dt);
    }
}
