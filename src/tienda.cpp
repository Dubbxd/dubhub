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

// ---------- ¿Hay una versión nueva en la Store? ----------
// Vía oficial: StoreContext. Solo pregunta; descargar e instalar lo hace la Store. Microsoft admite una consulta cada 30 minutos y diez al día
struct Shop : IInspectable { virtual HRESULT WINAPI skip0() = 0; virtual HRESULT WINAPI skip1() = 0; virtual HRESULT WINAPI skip2() = 0; virtual HRESULT WINAPI skip3() = 0; virtual HRESULT WINAPI skip4() = 0; virtual HRESULT WINAPI skip5() = 0; virtual HRESULT WINAPI skip6() = 0; virtual HRESULT WINAPI skip7() = 0; virtual HRESULT WINAPI skip8() = 0;
    virtual HRESULT WINAPI skip9() = 0; virtual HRESULT WINAPI skip10() = 0; virtual HRESULT WINAPI skip11() = 0; virtual HRESULT WINAPI skip12() = 0; virtual HRESULT WINAPI skip13() = 0; virtual HRESULT WINAPI skip14() = 0; virtual HRESULT WINAPI skip15() = 0; virtual HRESULT WINAPI skip16() = 0; virtual HRESULT WINAPI updates(Op**) = 0; };   // la 18.ª función es la única que se usa
struct Shops : IInspectable { virtual HRESULT WINAPI main(Shop**) = 0; };
struct List : IInspectable { virtual HRESULT WINAPI at(UINT32, void**) = 0; virtual HRESULT WINAPI size(UINT32*) = 0; };
struct Owner : IUnknown { virtual HRESULT WINAPI set(HWND) = 0; };
static const GUID ID_SHOPS = {0x9C06EE5F, 0x15C0, 0x4E72, {0x93, 0x30, 0xD6, 0x19, 0x1C, 0xEB, 0xD1, 0x9C}}, ID_OWNER = {0x3E68D4BD, 0x7135, 0x4D10, {0x80, 0x18, 0x9F, 0xB6, 0xD9, 0xF3, 0x3F, 0xA1}};
static Op* asked;                                  // solo la toca el hilo de la ventana
bool storeAsk(HWND w) {
#ifdef PRUEBA
    if (_wgetenv(L"TIENDA_HAY")) return true;
#endif
    if (asked) { asked->Release(); asked = 0; } HMODULE m = LoadLibraryExW(L"combase.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return false; auto fn = [m](const char* n) { return (void*)GetProcAddress(m, n); };
    auto make = (HRESULT(WINAPI*)(PCWSTR, UINT32, HSTRING*))fn("WindowsCreateString"); auto drop = (HRESULT(WINAPI*)(HSTRING))fn("WindowsDeleteString"); auto factory = (HRESULT(WINAPI*)(HSTRING, REFIID, void**))fn("RoGetActivationFactory"); if (!make || !drop || !factory) return false;
    HSTRING c = 0; const wchar_t* C = L"Windows.Services.Store.StoreContext"; if (FAILED(make(C, wcslen(C), &c))) return false; Com<Shops> f; Com<Shop> s; Com<Owner> o;
    if (SUCCEEDED(factory(c, ID_SHOPS, (void**)&f)) && SUCCEEDED(f->main(&s)) && s) { if (SUCCEEDED(s->QueryInterface(ID_OWNER, (void**)&o))) o->set(w); if (FAILED(s->updates(&asked))) asked = 0; } drop(c); return asked;
}
int storeAnswer() {
#ifdef PRUEBA
    if (auto p = _wgetenv(L"TIENDA_HAY")) return _wtoi(p);
#endif
    if (!asked) return -1; Com<Info> i; int s = 3, r = -1; if (SUCCEEDED(asked->QueryInterface(ID_INFO, (void**)&i))) i->status(&s); if (!s) return -2;
    if (s == 1) { Com<List> l; UINT32 n = 0; if (SUCCEEDED(asked->result(&l.p)) && l && SUCCEEDED(l->size(&n))) r = n > 0; } asked->Release(); asked = 0; return r;
}
