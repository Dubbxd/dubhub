// SPDX-License-Identifier: GPL-3.0-only
// Edición de Microsoft Store: dónde se guardan los ajustes y cómo se abre al iniciar Windows. En la copia normal casi todo esto no hace nada
#include "core.h"
#include <shlobj.h>
#include <appmodel.h>
#include <inspectable.h>

static wstring local() { wchar_t b[MAX_PATH] = L""; SHGetFolderPathW(0, CSIDL_LOCAL_APPDATA, 0, 0, b); return b; }
static wstring exeDir() { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring s = f; return s.substr(0, s.rfind(L'\\') + 1); }
static wstring family() {                          // vacío si no viene en un paquete
#ifdef PRUEBA
    if (auto p = _wgetenv(L"TIENDA")) return p;
#endif
    wchar_t b[80]; UINT32 n = 80;   // Windows usa 64 como mucho
    return GetCurrentPackageFamilyName(&n, b) ? L"" : b;
}
bool storeApp() { static const bool r = !family().empty(); return r; }
const wstring& dataDir() {                         // la carpeta del paquete no admite cambios, así que la Store tiene la suya. Termina en barra
    static const wstring r = [] {
        if (!storeApp()) return exeDir();
#ifdef PRUEBA
        if (_wgetenv(L"TIENDA")) return family() + L"\\";
#endif
        return local() + L"\\Packages\\" + family() + L"\\LocalState\\"; }();
    return r;
}
static bool bring(const wstring& from, const wstring& to) {   // copia una carpeta sin pisar nada
    CreateDirectoryW(to.c_str(), 0); WIN32_FIND_DATAW q; HANDLE h = FindFirstFileW((from + L"*").c_str(), &q); if (h == INVALID_HANDLE_VALUE) return true; bool ok = true;
    do { wstring n = q.cFileName; if (n == L"." || n == L".." || q.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue; if (q.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok &= bring(from + n + L"\\", to + n + L"\\"); else ok &= CopyFileW((from + n).c_str(), (to + n).c_str(), TRUE) || GetLastError() == ERROR_FILE_EXISTS; } while (FindNextFileW(h, &q));
    FindClose(h); return ok;
}
void storeImport() {                               // la primera vez trae los ajustes de la copia instalada, que se queda como está
    if (!storeApp() || GetFileAttributesW((dataDir() + L"config.txt").c_str()) != INVALID_FILE_ATTRIBUTES) return; wstring old = local() + L"\\Programs\\Dubhub\\";
#ifdef PRUEBA
    if (auto p = _wgetenv(L"TIENDA_VIEJA")) old = wstring(p) + L"\\";
#endif
    CreateDirectoryW(dataDir().c_str(), 0); if (GetFileAttributesW((old + L"config.txt").c_str()) == INVALID_FILE_ATTRIBUTES) return;
    bool ok = true; for (auto d : {L"mis-imagenes\\", L"mis-dispositivos\\"}) if (GetFileAttributesW((old + d).c_str()) != INVALID_FILE_ATTRIBUTES) ok &= bring(old + d, dataDir() + d);
    const wchar_t* k = L"teclado-original.txt"; if (GetFileAttributesW((old + k).c_str()) != INVALID_FILE_ATTRIBUTES) ok &= CopyFileW((old + k).c_str(), (dataDir() + k).c_str(), TRUE) || GetLastError() == ERROR_FILE_EXISTS;
    if (ok) CopyFileW((old + L"config.txt").c_str(), (dataDir() + L"config.txt").c_str(), TRUE);   // al final: si algo falla, se intenta la próxima vez
}

// ---------- Abrir al iniciar Windows ----------
// En un paquete no sirve la clave Run: Windows tiene su propia lista. Se usa StartupTask, sin bibliotecas extra
struct Op : IInspectable { virtual HRESULT WINAPI putDone(IUnknown*) = 0; virtual HRESULT WINAPI getDone(IUnknown**) = 0; virtual HRESULT WINAPI result(void*) = 0; };
struct Info : IInspectable { virtual HRESULT WINAPI id(UINT32*) = 0; virtual HRESULT WINAPI status(int*) = 0; virtual HRESULT WINAPI error(HRESULT*) = 0; virtual HRESULT WINAPI cancel() = 0; virtual HRESULT WINAPI close() = 0; };
struct Task : IInspectable { virtual HRESULT WINAPI enable(Op**) = 0; virtual HRESULT WINAPI disable() = 0; virtual HRESULT WINAPI state(int*) = 0; virtual HRESULT WINAPI taskId(HSTRING*) = 0; };
struct Tasks : IInspectable { virtual HRESULT WINAPI all(Op**) = 0; virtual HRESULT WINAPI get(HSTRING, Op**) = 0; };
static const GUID ID_TASKS = {0xEE5B60BD, 0xA148, 0x41A7, {0xB2, 0x6E, 0xE8, 0xB8, 0x8A, 0x1E, 0x62, 0xF8}}, ID_INFO = {0x00000036, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static bool finish(Op* o, void* out) {
    Com<Info> i; if (FAILED(o->QueryInterface(ID_INFO, (void**)&i))) return false; int s = 0; for (int n = 0; n < 500; n++) { if (FAILED(i->status(&s)) || s) break; Sleep(10); } return s == 1 && SUCCEEDED(o->result(out));
}
int storeStart(int want) {                         // want: -1 consultar, 0 quitar, 1 poner. Devuelve 0 apagado, 1 apagado desde Windows, 2 puesto, 3 y 4 lo decide la organización, -1 no se pudo. Espera, así que va en otro hilo
    HMODULE m = LoadLibraryExW(L"combase.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return -1; auto fn = [m](const char* n) { return (void*)GetProcAddress(m, n); };
    auto make = (HRESULT(WINAPI*)(PCWSTR, UINT32, HSTRING*))fn("WindowsCreateString"); auto drop = (HRESULT(WINAPI*)(HSTRING))fn("WindowsDeleteString"); auto factory = (HRESULT(WINAPI*)(HSTRING, REFIID, void**))fn("RoGetActivationFactory"); if (!make || !drop || !factory) return -1;
    bool in = SUCCEEDED(CoInitializeEx(0, COINIT_MULTITHREADED)); int r = -1; { HSTRING c = 0, id = 0; const wchar_t *C = L"Windows.ApplicationModel.StartupTask", *I = L"DubhubInicio"; make(C, wcslen(C), &c); make(I, wcslen(I), &id); Com<Tasks> f; Com<Op> o; Com<Task> t;
        if (SUCCEEDED(factory(c, ID_TASKS, (void**)&f)) && SUCCEEDED(f->get(id, &o)) && finish(o.p, &t.p) && t) { if (want == 0) t->disable(); if (want == 1) { Com<Op> e; int s; if (SUCCEEDED(t->enable(&e))) finish(e.p, &s); } if (FAILED(t->state(&r))) r = -1; } drop(c); drop(id); }
    if (in) CoUninitialize(); return r;
}
