// SPDX-License-Identifier: GPL-3.0-only
// Pone y quita el filtro de voz dentro del micrófono. Lo que cambia queda apuntado en HKLM\SOFTWARE\Dubhuv para dejarlo todo como estaba.
#include "core.h"
#include <winsvc.h>
#include <shellapi.h>
#include <shlobj.h>
static const wchar_t *CLS = L"{7C0E5B1A-3D64-4F0B-9A52-D61B8E47F320}", *FXCLS = L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},6", *FXMODE = L"{d3993a3f-99c2-4402-b5ec-a92a0367664b},6";   // efecto de modo: no toca la señal directa que usa Dubhuv
static const wchar_t *CAP = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Capture", *AUD = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Audio", *PROT = L"DisableProtectedAudioDG", *OURS = L"SOFTWARE\\Dubhuv";
static HKEY root = HKEY_LOCAL_MACHINE; static wstring base, dirP, dirD; static bool dry;
static wstring K(const wstring& k) { return base + k; }
static void places() {
    wchar_t b[MAX_PATH]; SHGetFolderPathW(0, CSIDL_PROGRAM_FILES, 0, 0, b); dirP = wstring(b) + L"\\Dubhuv"; SHGetFolderPathW(0, CSIDL_COMMON_APPDATA, 0, 0, b); dirD = wstring(b) + L"\\Dubhuv";
#ifdef PRUEBA
    if (const wchar_t* p = _wgetenv(L"DUBHUV_ENSAYO")) { dry = true; root = HKEY_CURRENT_USER; base = L"Software\\DubhuvEnsayo\\"; dirP = wstring(p) + L"\\programa"; dirD = wstring(p) + L"\\datos"; }
#endif
}
static bool put(const wstring& k, const wchar_t* n, DWORD type, const void* d, DWORD z) { HKEY h; if (RegCreateKeyExW(root, K(k).c_str(), 0, 0, 0, KEY_SET_VALUE, 0, &h, 0)) return false; LONG e = RegSetValueExW(h, n, 0, type, (const BYTE*)d, z); RegCloseKey(h); return !e; }
static bool puts(const wstring& k, const wchar_t* n, const wstring& v) { return put(k, n, REG_SZ, v.c_str(), (v.size() + 1) * 2); }
static bool putd(const wstring& k, const wchar_t* n, DWORD v) { return put(k, n, REG_DWORD, &v, 4); }
static bool take(const wstring& k, const wchar_t* n, vector<BYTE>& d, DWORD& type) { HKEY h; if (RegOpenKeyExW(root, K(k).c_str(), 0, KEY_QUERY_VALUE, &h)) return false; DWORD z = 0; LONG e = RegQueryValueExW(h, n, 0, &type, 0, &z); if (!e) { d.resize(z + 2); e = RegQueryValueExW(h, n, 0, &type, d.data(), &z); d.resize(z); } RegCloseKey(h); return !e; }
static bool wipe(const wstring& k, const wchar_t* n) { HKEY h; if (RegOpenKeyExW(root, K(k).c_str(), 0, KEY_SET_VALUE, &h)) return true; LONG e = RegDeleteValueW(h, n); RegCloseKey(h); return !e || e == ERROR_FILE_NOT_FOUND; }
static bool isOurs(const wstring& k) { vector<BYTE> d; DWORD t; return take(k, FXCLS, d, t) && t == REG_SZ && d.size() >= 76 && !_wcsnicmp((wchar_t*)d.data(), CLS, 38); }
static wstring fxOf(const wstring& id) { size_t p = id.rfind(L".{"); return p == wstring::npos ? L"" : wstring(CAP) + L"\\" + id.substr(p + 1) + L"\\FxProperties"; }
bool filterOn(const wstring& id) { places(); wstring k = fxOf(id); return !k.empty() && isOurs(k) && GetFileAttributesW((dirP + L"\\DubhuvFiltro.dll").c_str()) != INVALID_FILE_ATTRIBUTES; }
void filterSheet(const std::string& s) {           // el filtro lee esto al momento; la carpeta solo existe si está instalado
    if (dirD.empty()) places(); static std::string last; if (s == last || GetFileAttributesW(dirD.c_str()) == INVALID_FILE_ATTRIBUTES) return; if (FILE* f = _wfopen((dirD + L"\\filtro.txt").c_str(), L"wb")) { fwrite(s.data(), 1, s.size(), f); fclose(f); last = s; }
}
static bool service(SC_HANDLE m, const wchar_t* n, bool on) {
    SC_HANDLE s = OpenServiceW(m, n, SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS); if (!s) return false; SERVICE_STATUS st = {}; DWORD want = on ? SERVICE_RUNNING : SERVICE_STOPPED; QueryServiceStatus(s, &st);
    if (st.dwCurrentState != want) { if (on) StartServiceW(s, 0, 0); else ControlService(s, SERVICE_CONTROL_STOP, &st); for (int i = 0; i < 100 && QueryServiceStatus(s, &st) && st.dwCurrentState != want; i++) Sleep(100); } CloseServiceHandle(s); return st.dwCurrentState == want;
}
static bool restartAudio() {                       // corta el sonido un par de segundos
    if (dry) return true; SC_HANDLE m = OpenSCManagerW(0, 0, SC_MANAGER_CONNECT); if (!m) return false; vector<wstring> deps;
    if (SC_HANDLE s = OpenServiceW(m, L"AudioSrv", SERVICE_ENUMERATE_DEPENDENTS)) { DWORD z = 0, n = 0; EnumDependentServicesW(s, SERVICE_ACTIVE, 0, 0, &z, &n); vector<BYTE> b(z + 1); auto e = (ENUM_SERVICE_STATUSW*)b.data(); if (EnumDependentServicesW(s, SERVICE_ACTIVE, e, z, &z, &n)) for (DWORD i = 0; i < n; i++) deps.push_back(e[i].lpServiceName); CloseServiceHandle(s); }
    for (auto& d : deps) service(m, d.c_str(), false); service(m, L"AudioSrv", false); bool ok = service(m, L"AudioSrv", true); if (!ok) { Sleep(1000); ok = service(m, L"AudioSrv", true); } for (auto& d : deps) service(m, d.c_str(), true); CloseServiceHandle(m); return ok;
}
static vector<wstring> endpoints() { vector<wstring> r; HKEY h; if (RegOpenKeyExW(root, K(CAP).c_str(), 0, KEY_READ, &h)) return r; wchar_t n[256]; DWORD z = 256; for (DWORD i = 0; !RegEnumKeyExW(h, i, n, &z, 0, 0, 0, 0); i++, z = 256) r.push_back(n); RegCloseKey(h); return r; }
static void swapIn(const wstring& fx, const wstring& tag, const wchar_t* n) { vector<BYTE> d; DWORD t; if (take(fx, n, d, t)) put(wstring(OURS) + L"\\Antes\\" + tag, n, t, d.data(), d.size()); }   // guarda el valor anterior
static bool remove(wstring& why) {
    bool ok = true; for (auto& g : endpoints()) { wstring fx = wstring(CAP) + L"\\" + g + L"\\FxProperties"; if (!isOurs(fx)) continue; for (auto n : {FXCLS, FXMODE}) { vector<BYTE> d; DWORD t; if (take(wstring(OURS) + L"\\Antes\\" + g, n, d, t)) ok &= put(fx, n, t, d.data(), d.size()); else ok &= wipe(fx, n); } }
    vector<BYTE> d; DWORD t; if (take(OURS, L"ProteccionAntes", d, t)) ok &= put(AUD, PROT, t, d.data(), d.size()); else if (take(OURS, L"ProteccionPuesta", d, t)) ok &= wipe(AUD, PROT);
    RegDeleteTreeW(root, K(wstring(L"SOFTWARE\\Classes\\CLSID\\") + CLS).c_str()); RegDeleteTreeW(root, K(wstring(L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\") + CLS).c_str());
    if (!ok) { why = L"No pude restaurar algún valor del registro"; return false; } RegDeleteTreeW(root, K(OURS).c_str()); ok = restartAudio();
    wstring dll = dirP + L"\\DubhuvFiltro.dll"; for (int i = 0; i < 30 && !DeleteFileW(dll.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND; i++) Sleep(100); if (GetFileAttributesW(dll.c_str()) != INVALID_FILE_ATTRIBUTES) MoveFileExW(dll.c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT);
    RemoveDirectoryW(dirP.c_str()); DeleteFileW((dirD + L"\\filtro.txt").c_str()); RemoveDirectoryW(dirD.c_str()); if (!ok) why = L"El servicio de audio no arrancó. Reinicia el PC"; return ok;
}
static bool install(const wstring& id, wstring& why) {
    wstring fx = fxOf(id), g = id.substr(id.rfind(L".{") + 1); if (fx.empty()) { why = L"Aparato desconocido"; return false; } wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); wstring src = me; src = src.substr(0, src.rfind(L'\\')) + L"\\filtro\\DubhuvFiltro.dll"; wstring dll = dirP + L"\\DubhuvFiltro.dll";
    HKEY h; if (RegOpenKeyExW(root, K(wstring(CAP) + L"\\" + g).c_str(), 0, KEY_READ, &h)) { why = L"Tu micrófono no aparece en Windows"; return false; } RegCloseKey(h);
    CreateDirectoryW(dirP.c_str(), 0); if (!CopyFileW(src.c_str(), dll.c_str(), FALSE)) { MoveFileExW(dll.c_str(), (dll + L".viejo").c_str(), MOVEFILE_REPLACE_EXISTING); if (!CopyFileW(src.c_str(), dll.c_str(), FALSE)) { why = fmt(L"No pude copiar el filtro (%lu)", GetLastError()); return false; } MoveFileExW((dll + L".viejo").c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT); }
    CreateDirectoryW(dirD.c_str(), 0);
    if (!dry) { wchar_t c[600]; swprintf(c, 600, L"icacls.exe \"%ls\" /grant *S-1-5-32-545:(OI)(CI)M", dirD.c_str()); wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); STARTUPINFOW si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi; if (CreateProcessW((wstring(sys) + L"\\icacls.exe").c_str(), c, 0, 0, 0, CREATE_NO_WINDOW, 0, 0, &si, &pi)) { WaitForSingleObject(pi.hProcess, 8000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } }   // Dubhuv funciona sin permisos y necesita escribir ahí los ajustes
    wstring c = wstring(L"SOFTWARE\\Classes\\CLSID\\") + CLS, a = wstring(L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\") + CLS; bool ok = puts(c, 0, L"Dubhuv") && puts(c + L"\\InprocServer32", 0, dll) && puts(c + L"\\InprocServer32", L"ThreadingModel", L"Both") && puts(a, L"FriendlyName", L"Dubhuv") && puts(a, L"Copyright", L"Dubhuv") && puts(a, L"APOInterface0", L"{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}");
    for (auto n : {L"MajorVersion", L"MinInputConnections", L"MaxInputConnections", L"MinOutputConnections", L"MaxOutputConnections", L"NumAPOInterfaces"}) ok = ok && putd(a, n, 1); ok = ok && putd(a, L"MinorVersion", 0) && putd(a, L"Flags", 15) && putd(a, L"MaxInstances", 0xFFFFFFFF);
    vector<BYTE> d; DWORD t; if (!take(OURS, L"ProteccionPuesta", d, t)) { if (take(AUD, PROT, d, t)) ok = ok && put(OURS, L"ProteccionAntes", t, d.data(), d.size()); ok = ok && putd(OURS, L"ProteccionPuesta", 1); } ok = ok && putd(AUD, PROT, 1);
    if (!isOurs(fx)) { swapIn(fx, g, FXCLS); swapIn(fx, g, FXMODE); }
    static const wchar_t M[] = L"{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}\0{98951333-B9CD-48B1-A0A3-FF40682D73F7}\0{FC1CFC9B-B9D6-4CFA-B5E0-4BB2166878B2}\0{4780004E-7133-41D8-8C74-660DADD2C0EE}\0";   // normal, llamadas, voz y grabación
    ok = ok && put(fx, FXMODE, REG_MULTI_SZ, M, sizeof M) && puts(fx, FXCLS, CLS); if (!ok) { why = L"Windows no dejó escribir en el registro"; wstring w; remove(w); return false; }
    if (!restartAudio()) { why = L"El servicio de audio no arrancó con el filtro. Lo quité"; wstring w; remove(w); return false; } return true;
}
int filterSetup(const wstring& what, const wstring& id, const wchar_t* log) {   // con permiso de administrador
    places(); wstring why; bool ok = what == L"poner" ? install(id, why) : remove(why); if (log) if (FILE* f = _wfopen(log, L"w")) { fprintf(f, "%s: %ls\n", ok ? "bien" : "mal", why.c_str()); fclose(f); } return ok ? 0 : 1;
}
int filterAsk(bool on, const wstring& id) {        // 0 bien, 1 mal, 2 la persona no dio permiso
    wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); wstring p = (on ? L"--filtro poner \"" : L"--filtro quitar \"") + id + L"\""; SHELLEXECUTEINFOW s = {}; s.cbSize = sizeof s; s.fMask = SEE_MASK_NOCLOSEPROCESS; s.lpVerb = L"runas"; s.lpFile = me; s.lpParameters = p.c_str(); if (!ShellExecuteExW(&s)) return GetLastError() == ERROR_CANCELLED ? 2 : 1; DWORD c = 1; WaitForSingleObject(s.hProcess, 90000); GetExitCodeProcess(s.hProcess, &c); CloseHandle(s.hProcess); return c ? 1 : 0;
}
