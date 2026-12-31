// Fake game window: uses DirectInput 5 through the dinput.dll proxy and prints what arrives.
#define DIRECTINPUT_VERSION 0x0500
#define INITGUID
#include <windows.h>
#include <dinput.h>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "--check")) {
        const bool stuck = GetAsyncKeyState('C') & 0x8000;
        printf("C stuck after exit: %s\n", stuck ? "YES" : "no");
        return stuck;
    }
    HWND w = CreateWindowA("STATIC", "host", WS_VISIBLE | WS_POPUP, 0, 0, 320, 240, 0, 0, GetModuleHandle(0), 0);
    SetForegroundWindow(w);
    HMODULE dll = LoadLibraryA("dinput.dll");
    char path[MAX_PATH];
    GetModuleFileNameA(dll, path, MAX_PATH);
    printf("dll: %s\n", path);
    if (argc > 1) printf("asi: %p\n", (void*)LoadLibraryA(argv[1]));
    using Create = HRESULT(WINAPI*)(HINSTANCE, DWORD, LPDIRECTINPUTA*, LPUNKNOWN);
    auto create = (Create)(void*)GetProcAddress(dll, "DirectInputCreateA");
    LPDIRECTINPUTA di = nullptr;
    if (!create || FAILED(create(GetModuleHandle(0), 0x0500, &di, nullptr))) { puts("create FAILED"); return 1; }
    LPDIRECTINPUTDEVICEA kb = nullptr, ms = nullptr;
    di->CreateDevice(GUID_SysKeyboard, &kb, nullptr);
    di->CreateDevice(GUID_SysMouse, &ms, nullptr);
    kb->SetDataFormat(&c_dfDIKeyboard);
    ms->SetDataFormat(&c_dfDIMouse);
    kb->SetCooperativeLevel(w, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
    ms->SetCooperativeLevel(w, DISCL_FOREGROUND | DISCL_EXCLUSIVE);
    BYTE prev[256] = {}, cur[256];
    DIMOUSESTATE m{};
    BYTE pb = 0;
    long sumX = 0;
    const DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 6000) {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        kb->Acquire(); ms->Acquire();
        if (SUCCEEDED(kb->GetDeviceState(256, cur))) {
            for (int i = 0; i < 256; ++i)
                if ((cur[i] ^ prev[i]) & 0x80) printf("DIK %02X %s\n", i, cur[i] & 0x80 ? "down" : "up");
            memcpy(prev, cur, 256);
        }
        if (SUCCEEDED(ms->GetDeviceState(sizeof m, &m))) {
            sumX += m.lX;
            if (m.rgbButtons[0] != pb) printf("MOUSE1 %s\n", (pb = m.rgbButtons[0]) ? "down" : "up");
        }
        Sleep(5);
    }
    printf("mouse dx total: %ld\n", sumX);
    fflush(stdout);
    return 0;
}
