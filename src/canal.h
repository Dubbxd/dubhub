// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "core.h"
#include <hidsdi.h>
static const wchar_t* const UNTESTED = L"Órdenes documentadas para este modelo, que Dubhub aún no ha probado con uno real. ";
struct Hid {                                       // un canal abierto, con espera limitada
    HANDLE h, ev = CreateEventW(0, 1, 0, 0); HIDP_CAPS c = {}; explicit Hid(HANDLE x) : h(x) {} ~Hid() { CloseHandle(h); CloseHandle(ev); } Hid(const Hid&) = delete;
    bool io(bool wr, vector<BYTE>& b, DWORD ms) { OVERLAPPED o = {}; o.hEvent = ev; DWORD n = 0; ResetEvent(ev); BOOL ok = wr ? WriteFile(h, b.data(), b.size(), 0, &o) : ReadFile(h, b.data(), b.size(), 0, &o); if (!ok && GetLastError() != ERROR_IO_PENDING) return false; if (WaitForSingleObject(ev, ms)) { CancelIoEx(h, &o); return GetOverlappedResult(h, &o, &n, 1); } return GetOverlappedResult(h, &o, &n, 0); }
};
shared_ptr<Hid> openHid(const vector<wstring>& ps, const wchar_t* id, USHORT page, USHORT usage, DWORD mode = GENERIC_READ | GENERIC_WRITE);
void headsets(const vector<wstring>& ps, vector<ItemP>& r);   // auriculares.cpp
void batteries(const vector<wstring>& ps, vector<ItemP>& r);  // pilas.cpp
#ifdef PRUEBA
void checkBatteries(std::function<void(const char*, bool)> t);
#endif
bool centurion(const wstring& id);                 // audífonos Logitech con el protocolo nuevo
