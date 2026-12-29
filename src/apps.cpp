// SPDX-License-Identifier: GPL-3.0-only
#include "core.h"
#include <map>
// Qué apps hay abiertas. Windows avisa al cambiar de ventana y al cerrarse cada app: no se revisa nada cada cierto tiempo.
static wstring low(wstring s) { CharLowerBuffW(&s[0], s.size()); return s; }
static wstring pathOf(HANDLE h) { wchar_t b[1024]; DWORD n = 1024; return QueryFullProcessImageNameW(h, 0, b, &n) ? wstring(b, n) : L""; }
wstring pathOf(DWORD pid) { HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return L""; wstring p = pathOf(h); CloseHandle(h); return p; }
wstring exeOf(const wstring& path) { return low(path.substr(path.rfind(L'\\') + 1)); }
wstring appName(const wstring& path) {             // el nombre que la app se da a sí misma
    DWORD z, n = GetFileVersionInfoSizeW(path.c_str(), &z); vector<BYTE> b(n + 1); struct { WORD lang, cp; } *t; UINT k; wchar_t* s; if (n && GetFileVersionInfoW(path.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &k) && k >= 4)
        if (VerQueryValueW(b.data(), fmt(L"\\StringFileInfo\\%04x%04x\\FileDescription", t->lang, t->cp).c_str(), (void**)&s, &k) && k > 1 && wcslen(s) < 40) return s;
    wstring e = path.substr(path.rfind(L'\\') + 1); return e.substr(0, e.rfind(L'.'));
}
bool isGame(const wstring& path) {
    wstring p = low(path); static const wchar_t* NO[] = {L"launcher", L"riot client", L"wallpaper_engine", L"steamworks shared", L"steamvr", L"crash", L"\\easyanticheat", L"\\battleye", L"\\temp\\"}; for (auto n : NO) if (p.find(n) != wstring::npos) return false;
    static const wchar_t* YES[] = {L"\\steamapps\\common\\", L"\\epic games\\", L"\\riot games\\", L"\\xboxgames\\", L"\\gog games\\", L"\\gog galaxy\\games\\", L"\\ea games\\", L"\\ubisoft game launcher\\games\\", L"\\robloxplayer", L"minecraft.windows.exe", L"\\.minecraft\\"}; for (auto y : YES) if (p.find(y) != wstring::npos) return true;
    HKEY k; bool r = false; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"System\\GameConfigStore\\Children", 0, KEY_READ, &k)) return false; wchar_t n[128], v[1024];   // la lista de juegos de la Barra de juegos de Windows
    for (DWORD i = 0, z = 128; !r && !RegEnumKeyExW(k, i, n, &z, 0, 0, 0, 0); i++, z = 128) { DWORD b = sizeof v; if (!RegGetValueW(k, n, L"MatchedExeFullPath", RRF_RT_REG_SZ, 0, v, &b)) r = p == low(v); } RegCloseKey(k); return r;
}
struct Run { wstring rule; HANDLE h, wait; }; static std::map<DWORD, Run> runs; static std::function<wstring(const wstring&)> match; static std::function<void()> changed;
static void drop(DWORD pid) { auto i = runs.find(pid); if (i == runs.end()) return; if (i->second.wait) UnregisterWaitEx(i->second.wait, 0); CloseHandle(i->second.h); runs.erase(i); }
static void CALLBACK ended(void* p, BOOLEAN) { DWORD pid = (DWORD)(UINT_PTR)p; ui([pid] { drop(pid); changed(); }); }
static bool look(HWND w) {                         // ¿la app de esta ventana tiene una regla?
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (!pid || pid == GetCurrentProcessId() || runs.count(pid)) return false; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, 0, pid); bool wait = h; if (!h) h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return false;
    wstring p = pathOf(h), r = p.empty() ? L"" : match(p); if (r.empty()) { CloseHandle(h); return false; }
    Run n = {r, h, 0}; if (wait) RegisterWaitForSingleObject(&n.wait, h, ended, (void*)(UINT_PTR)pid, INFINITE, WT_EXECUTEONLYONCE); runs[pid] = n; return true;
}
static bool sweep() { bool r = false; for (auto i = runs.begin(); i != runs.end();) { DWORD c = STILL_ACTIVE, pid = i->first; bool gone = !i->second.wait && GetExitCodeProcess(i->second.h, &c) && c != STILL_ACTIVE; ++i; if (gone) { drop(pid); r = true; } } return r; }
static void CALLBACK front(HWINEVENTHOOK, DWORD, HWND w, LONG, LONG, DWORD, DWORD) { bool a = sweep(), b = look(w); if (a || b) changed(); }
static bool real(HWND w) { return IsWindowVisible(w) && !GetWindow(w, GW_OWNER) && GetWindowTextLengthW(w) && !(GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW); }
void refreshApps() { while (!runs.empty()) drop(runs.begin()->first); EnumWindows([](HWND w, LPARAM) -> BOOL { if (real(w)) look(w); return 1; }, 0); changed(); }
void watchApps(std::function<wstring(const wstring&)> m, std::function<void()> c) {
    static HWINEVENTHOOK hook; match = m; changed = c; if (hook) { UnhookWinEvent(hook); hook = 0; } if (!m) { while (!runs.empty()) drop(runs.begin()->first); return; }
    hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, front, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS); refreshApps();
}
bool ruleActive(const wstring& r) { for (auto& x : runs) if (x.second.rule == r) return true; return false; }
vector<wstring> openApps() {
    vector<wstring> r; EnumWindows([](HWND w, LPARAM l) -> BOOL {
        auto& r = *(vector<wstring>*)l; DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (!real(w) || pid == GetCurrentProcessId()) return 1; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return 1; wstring p = pathOf(h); CloseHandle(h);
        static const wchar_t* NO[] = {L"explorer.exe", L"applicationframehost.exe", L"textinputhost.exe", L"systemsettings.exe", L"nvidia overlay.exe", L"shellexperiencehost.exe"}; wstring e = exeOf(p); if (p.empty()) return 1; for (auto n : NO) if (e == n) return 1; for (auto& x : r) if (exeOf(x) == e) return 1; r.push_back(p); return 1; }, (LPARAM)&r);
    return r;
}
