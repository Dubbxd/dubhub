// SPDX-License-Identifier: GPL-3.0-only
// Versiones nuevas: lee un archivo corto firmado, descarga el instalador, comprueba que es el auténtico y lo abre.
// Solo se usa en copias puestas con el instalador. La clave que firma no está en el repositorio
#include "core.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <cstdio>
static const wchar_t* INFO = L"https://raw.githubusercontent.com/Dubbxd/dubhub/main/version.txt"; static const wchar_t* BASE = L"https://github.com/Dubbxd/dubhub/releases/download/";
static const char* KEY = "CA0F5414B035BFEDB52444185A4A883FBBC8888B619CCBBE83A10E735817DA8645DDD8A3958412EB0891A73EB3B8D1306C9075AB32F441AF14EEC0415D253BCE6AD8CB341F59D66FD04E8D3033BB26A09E26479453636D5649AC9F1E1CD3C12F65034817083F750B104B4353AC8A89D65030D6435F11E8304770D9B1BEAD90DBB243CD8284C6D61DC0717A19EFD80FD14633CA44525CCAD2479E0F4D2A87D7E0971A3150B654204889F3D88CC9725EAF7A2B904408D8D379CC0AE9F47B0E39A6DB04DD5A2824C36C13FB0338C2E7C8060872145527259680B0620AAFDEEDAD5CA49E626C9EE3C39A7BA78981C8974AB080FD6F087026EF93F2785E35C95E449BCFD6868A11DCF71EFC31B1127AA79A6DBE5615D8E4C4D97442DA01067DB3217019BC0D507DC8CD8BF073D7C49DB54605238A084FAE06A1FC21A1A8425B479444C0FFC026C8DBDD5E5B0AD2019EF5D8C61B7352F0DB0DE3A5A944221E0EF6580AB06D54BE2BAD963D68B2F792EF3FAFD32E1361AF7C8E5D4EA229F69443A2229B";   // clave pública RSA de 3072 bits
#ifdef PRUEBA
static wstring env(const wchar_t* n, const wchar_t* other) { auto v = _wgetenv(n); return v ? v : other; }
static std::string key() { wstring k = env(L"UPKEY", L""); return k.empty() ? KEY : std::string(k.begin(), k.end()); }
#else
static wstring env(const wchar_t*, const wchar_t* other) { return other; }
static std::string key() { return KEY; }
#endif
static wstring me() { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); return f; }
static wstring here() { wstring s = env(L"UPDIR", L""); if (!s.empty()) return s; s = me(); return s.substr(0, s.rfind(L'\\')); }
bool updatable() { return GetFileAttributesW((here() + L"\\Desinstalar.exe").c_str()) != INVALID_FILE_ATTRIBUTES; }
static ULONGLONG own() {                           // la versión que lleva este programa dentro
    HRSRC r = FindResourceW(0, MAKEINTRESOURCEW(1), (LPCWSTR)RT_VERSION); if (!r) return ~0ull; auto p = (const BYTE*)LockResource(LoadResource(0, r)); DWORD n = SizeofResource(0, r);
    for (DWORD i = 0; i + sizeof(VS_FIXEDFILEINFO) <= n; i += 4) { auto v = (const VS_FIXEDFILEINFO*)(p + i); if (v->dwSignature == 0xFEEF04BD) return (ULONGLONG)v->dwFileVersionMS << 32 | v->dwFileVersionLS; } return ~0ull;
}
static bool bytes(const std::string& h, vector<BYTE>& o) { if (h.empty() || h.size() % 2) return false; o.clear(); for (size_t i = 0; i < h.size(); i += 2) { if (!isxdigit((BYTE)h[i]) || !isxdigit((BYTE)h[i + 1])) return false; o.push_back((BYTE)strtol(h.substr(i, 2).c_str(), 0, 16)); } return true; }
// Descarga por https. Devuelve el código de la respuesta, o 0 si no hubo conexión o se pasó del límite
int fetch(const wstring& url, size_t limit, std::function<bool(const BYTE*, DWORD)> take, const std::string* post, std::atomic<size_t>* all) {
    URL_COMPONENTS u = {}; u.dwStructSize = sizeof u; wchar_t host[256], path[2048]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 2048; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return 0; bool safe = u.nScheme == INTERNET_SCHEME_HTTPS;
#ifndef PRUEBA
    if (!safe) return 0;
#endif
    struct H { HINTERNET h; H(HINTERNET x) : h(x) {} ~H() { if (h) WinHttpCloseHandle(h); } }; H s(WinHttpOpen(L"Dubhub", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0)); if (!s.h) return 0; WinHttpSetTimeouts(s.h, 10000, 10000, 15000, 20000);
    H c(WinHttpConnect(s.h, host, u.nPort, 0)); if (!c.h) return 0; H r(WinHttpOpenRequest(c.h, post ? L"POST" : L"GET", path, 0, 0, 0, safe ? WINHTTP_FLAG_SECURE : 0)); if (!r.h || !WinHttpSendRequest(r.h, post ? L"Content-Type: application/json" : 0, post ? (DWORD)-1 : 0, post ? (void*)post->data() : 0, post ? post->size() : 0, post ? post->size() : 0, 0) || !WinHttpReceiveResponse(r.h, 0)) return 0;
    DWORD code = 0, z = sizeof code; WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &z, 0); if (code != 200 && code != 201) return code; wchar_t ln[32] = L""; z = sizeof ln; bool sized = WinHttpQueryHeaders(r.h, WINHTTP_QUERY_CONTENT_LENGTH, 0, ln, &z, 0); size_t want = sized ? (size_t)_wtoi64(ln) : 0; if (want > limit) return 0; if (all) *all = want;
    vector<BYTE> b(65536); size_t sum = 0; for (;;) { DWORD n = 0; if (!WinHttpReadData(r.h, b.data(), b.size(), &n)) return 0; if (!n) break; sum += n; if (sum > limit || !take(b.data(), n)) return 0; } return sized && sum != want ? 0 : code;
}
struct Sha { BCRYPT_ALG_HANDLE a = 0; BCRYPT_HASH_HANDLE h = 0; Sha() { if (!BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0)) BCryptCreateHash(a, &h, 0, 0, 0, 0, 0); } ~Sha() { if (h) BCryptDestroyHash(h); if (a) BCryptCloseAlgorithmProvider(a, 0); } void add(const void* p, DWORD n) { if (h) BCryptHashData(h, (BYTE*)p, n, 0); } vector<BYTE> end() { vector<BYTE> r(32); if (!h || BCryptFinishHash(h, r.data(), 32, 0)) r.clear(); return r; } };
static bool signedBy(const std::string& text, const vector<BYTE>& sig) {
    vector<BYTE> m; if (!bytes(key(), m)) return false; Sha s; s.add(text.data(), text.size()); auto d = s.end(); if (d.empty()) return false; BCRYPT_RSAKEY_BLOB k = {BCRYPT_RSAPUBLIC_MAGIC, (ULONG)m.size() * 8, 3, (ULONG)m.size(), 0, 0}; vector<BYTE> b((BYTE*)&k, (BYTE*)&k + sizeof k); b.insert(b.end(), {1, 0, 1}); b.insert(b.end(), m.begin(), m.end());
    BCRYPT_ALG_HANDLE a = 0; BCRYPT_KEY_HANDLE h = 0; bool ok = false; if (!BCryptOpenAlgorithmProvider(&a, BCRYPT_RSA_ALGORITHM, 0, 0)) { if (!BCryptImportKeyPair(a, 0, BCRYPT_RSAPUBLIC_BLOB, &h, b.data(), b.size(), 0)) { BCRYPT_PKCS1_PADDING_INFO p = {BCRYPT_SHA256_ALGORITHM}; ok = !BCryptVerifySignature(h, &p, d.data(), d.size(), (BYTE*)sig.data(), sig.size(), BCRYPT_PAD_PKCS1); BCryptDestroyKey(h); } BCryptCloseAlgorithmProvider(a, 0); } return ok;
}
Check updateCheck(Update& u) {
    std::string t; int c = fetch(env(L"UPINFO", INFO), 4096, [&](const BYTE* p, DWORD n) { t.append((const char*)p, n); return true; }); if (c != 200) return Check::Offline;
    size_t f = t.find("firma="); if (f == std::string::npos) return Check::Bad; std::string body = t.substr(0, f), s = t.substr(f + 6); while (!s.empty() && (BYTE)s.back() <= ' ') s.pop_back(); vector<BYTE> sig; if (!bytes(s, sig) || !signedBy(body, sig)) return Check::Bad;
    auto get = [&](const char* k) { std::string q = std::string(k) + "="; size_t a = body.compare(0, q.size(), q) ? body.find("\n" + q) : 0; if (a == std::string::npos) return std::string(); if (a) a++; a += q.size(); return body.substr(a, body.find('\n', a) - a); };
    unsigned v[4]; auto wide = [](const std::string& x) { return wstring(x.begin(), x.end()); }; if (sscanf(get("version").c_str(), "%u.%u.%u.%u", v, v + 1, v + 2, v + 3) != 4) return Check::Bad; u.name = wide(get("nombre")); u.tag = wide(get("etiqueta")); for (wchar_t x : u.tag) if (!isalnum(x) && x != L'.' && x != L'-') return Check::Bad; if (u.tag.empty() || !bytes(get("sha256"), u.hash) || u.hash.size() != 32) return Check::Bad;
    ULONGLONG n = (ULONGLONG)(v[0] & 65535) << 48 | (ULONGLONG)(v[1] & 65535) << 32 | (ULONGLONG)(v[2] & 65535) << 16 | (v[3] & 65535); return n > own() ? Check::New : Check::Same;   // nunca se vuelve a una versión anterior
}
static wstring setup() { wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); return wstring(t) + L"Dubhub-Instalar-nuevo.exe"; }
void updateClean() { DeleteFileW(setup().c_str()); }
static std::atomic<size_t> gotN, allN; int updatePercent() { size_t a = allN; return a ? (int)std::min<size_t>(100, gotN * 100 / a) : 0; }
// Descarga y comprueba. El archivo devuelto queda abierto para que nadie lo cambie antes de usarlo
HANDLE updateGet(const Update& u) {
    wstring f = setup(); HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return 0; gotN = allN = 0; int c = fetch(env(L"UPBASE", BASE) + u.tag + L"/Dubhub-Instalar.exe", 64 << 20, [&](const BYTE* p, DWORD n) { DWORD k; gotN += n; return WriteFile(h, p, n, &k, 0) && k == n; }, nullptr, &allN); CloseHandle(h);
    if (c == 200) { h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h != INVALID_HANDLE_VALUE) { Sha s; vector<BYTE> b(65536); DWORD n; bool ok; while ((ok = ReadFile(h, b.data(), b.size(), &n, 0)) && n) s.add(b.data(), n); if (ok && s.end() == u.hash) return h; CloseHandle(h); } } DeleteFileW(f.c_str()); return 0;
}
bool updateRun(HANDLE h, bool show) {              // el instalador cierra esta copia, la cambia y la vuelve a abrir
    wstring c = L"\"" + setup() + L"\" /S /ABRIR=" + (show ? L"ventana" : L"bandeja") + L" /D=" + here(); STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p = {}; bool ok = CreateProcessW(setup().c_str(), &c[0], 0, 0, FALSE, 0, 0, here().c_str(), &s, &p); CloseHandle(h);
#ifdef PRUEBA
    if (ok) { WaitForSingleObject(p.hProcess, 60000); DWORD x = 9; GetExitCodeProcess(p.hProcess, &x); ok = !x; }
#endif
    if (ok) { CloseHandle(p.hThread); CloseHandle(p.hProcess); } return ok;
}
