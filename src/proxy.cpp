// dinput.dll proxy: forwards each export to the original Windows DLL.
#include <windows.h>
#include <cwchar>

namespace {

FARPROC real(const char* name) {
    // Lazy loading: LoadLibrary inside DllMain can deadlock the process.
    static HMODULE dll = [] {
        wchar_t path[MAX_PATH + 16];
        const UINT n = GetSystemDirectoryW(path, MAX_PATH); // SysWOW64 on 64-bit Windows
        if (n == 0 || n >= MAX_PATH) return HMODULE(nullptr);
        wcscat(path, L"\\dinput.dll");
        return LoadLibraryW(path);
    }();
    return dll ? GetProcAddress(dll, name) : nullptr;
}

template <class Fn>
Fn realAs(const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(real(name)));
}

} // namespace

// Interfaces declared as void*: we only forward pointers.
extern "C" {

HRESULT WINAPI DirectInputCreateA(HINSTANCE inst, DWORD ver, void** out, void* outer) {
    auto fn = realAs<HRESULT(WINAPI*)(HINSTANCE, DWORD, void**, void*)>("DirectInputCreateA");
    return fn ? fn(inst, ver, out, outer) : E_FAIL;
}

HRESULT WINAPI DirectInputCreateW(HINSTANCE inst, DWORD ver, void** out, void* outer) {
    auto fn = realAs<HRESULT(WINAPI*)(HINSTANCE, DWORD, void**, void*)>("DirectInputCreateW");
    return fn ? fn(inst, ver, out, outer) : E_FAIL;
}

HRESULT WINAPI DirectInputCreateEx(HINSTANCE inst, DWORD ver, const void* iid, void** out, void* outer) {
    auto fn = realAs<HRESULT(WINAPI*)(HINSTANCE, DWORD, const void*, void**, void*)>("DirectInputCreateEx");
    return fn ? fn(inst, ver, iid, out, outer) : E_FAIL;
}

HRESULT WINAPI DllGetClassObject(const void* clsid, const void* iid, void** out) {
    auto fn = realAs<HRESULT(WINAPI*)(const void*, const void*, void**)>("DllGetClassObject");
    return fn ? fn(clsid, iid, out) : E_FAIL;
}

HRESULT WINAPI DllCanUnloadNow() { return S_FALSE; }

} // extern "C"
