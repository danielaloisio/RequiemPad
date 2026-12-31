#include <windows.h>

#include "pad.h"

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        // Pin the DLL in memory: the thread must not outlive its own code.
        HMODULE pinned;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           reinterpret_cast<LPCWSTR>(self), &pinned);
        // The thread only starts running after the loader lock is released.
        if (HANDLE t = CreateThread(nullptr, 0, padThread, self, 0, nullptr)) CloseHandle(t);
    } else if (reason == DLL_PROCESS_DETACH && reserved) {
        padReleaseAll(); // avoids keys stuck in Windows if the game closes with a button held
    }
    return TRUE;
}
