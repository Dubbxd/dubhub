// SPDX-License-Identifier: GPL-3.0-only
// Catálogo de los modelos más usados: reconoce un aparato por su número USB o por el nombre que da a Windows
#include "core.h"
static wstring small(wstring s) { CharLowerBuffW(&s[0], s.size()); return s; }
static vector<wstring> cut(const wstring& s, wchar_t c) { vector<wstring> r; size_t a = 0, b; do { b = s.find(c, a); wstring p = s.substr(a, b == wstring::npos ? b : b - a); if (!p.empty()) r.push_back(p); a = b + 1; } while (b != wstring::npos); return r; }
static bool word(const wstring& n, const wstring& w) {   // «model o» no debe encajar en «model one»
    for (size_t p = n.find(w); p != wstring::npos; p = n.find(w, p + 1)) { size_t e = p + w.size(); if ((!p || !IsCharAlphaNumericW(n[p - 1])) && !(e < n.size() && IsCharAlphaW(w.back()) && IsCharAlphaW(n[e]))) return true; } return false;
}
const vector<Model>& models() {
    static const vector<Model> all = [] { vector<Model> r; HMODULE m = GetModuleHandleW(0); HRSRC h = FindResourceW(m, MAKEINTRESOURCEW(40), (LPCWSTR)RT_RCDATA); if (!h) return r; auto d = (const char*)LockResource(LoadResource(m, h)); int z = SizeofResource(m, h), k = MultiByteToWideChar(CP_UTF8, 0, d, z, 0, 0); wstring t(k, 0); MultiByteToWideChar(CP_UTF8, 0, d, z, &t[0], k);
        for (auto& l : cut(t, L'\n')) { if (l[0] == L'#') continue; vector<wstring> f(1); for (wchar_t c : l) if (c == L'|') f.push_back(L""); else if (c != L'\r') f.back() += c; if (f.size() == 5) f.push_back(L""); if (f.size() == 6) r.push_back({f[0][0], f[1], f[2], f[3], f[4], f[5]}); } return r; }(); return all;
}
const Model* model(const wchar_t* kinds, const wstring& name, const wstring& usb) {
    if (!usb.empty()) for (auto& m : models()) if (wcschr(kinds, m.kind) && m.usb.find(usb) != wstring::npos) return &m; wstring n = small(name); if (n.empty()) return nullptr;
    for (auto& m : models()) if (wcschr(kinds, m.kind)) for (auto& alt : cut(m.words, L';')) { auto p = cut(alt, L'!'); bool ok = true; for (auto& w : cut(p[0], L'&')) ok &= word(n, w); for (size_t i = 1; i < p.size(); i++) ok &= !word(n, p[i]); if (ok) return &m; } return nullptr;
}
wstring usbId(const wstring& path) {               // «vid_046d&pid_c08b» o, por Bluetooth, «vid&02046d_pid&b034» o «vid&0001004c_pid&2013»
    wstring p = small(path); size_t v = p.find(L"vid_"), q = p.find(L"pid_"); if (v != wstring::npos && q != wstring::npos) return p.substr(v + 4, 4) + L":" + p.substr(q + 4, 4); v = p.find(L"vid&"); q = p.find(L"pid&"); return v != wstring::npos && q != wstring::npos && q > v + 10 ? p.substr(q - 5, 4) + L":" + p.substr(q + 4, 4) : L"";
}
