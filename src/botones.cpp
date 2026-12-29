// SPDX-License-Identifier: GPL-3.0-only
// Botones con otra función. Reglas: una pulsación hace una sola acción, sin secuencias, repeticiones ni tiempos, y dentro de un juego cada botón vuelve a ser el de siempre.
// Las teclas usan los atajos de Windows (RegisterHotKey): Dubhub solo se entera de las elegidas, nunca de lo que escribes. El hilo existe solo si hay algo asignado.
#include "core.h"
std::atomic<bool> btnLearn{false};
static const UINT WM_BTN = WM_APP + 10, WM_NEW = WM_APP + 11; static std::thread th; static DWORD tid; static std::mutex mx; static vector<Btn> next_; static std::function<void(int, bool)> tell; static std::atomic<unsigned> wantMouse{0}; static HWINEVENTHOOK fore; static unsigned eaten;
static int bit(int vk) { return vk == VK_MBUTTON ? 1 : vk == VK_XBUTTON1 ? 2 : vk == VK_XBUTTON2 ? 4 : 0; }
bool btnTrigger(int k) { return bit(k) || (k >= VK_F1 && k <= VK_F24 && k != VK_F12) || (k >= VK_NUMPAD0 && k <= VK_DIVIDE) || k == VK_PAUSE || k == VK_SCROLL || k == VK_INSERT || k == VK_APPS || (k >= VK_BROWSER_BACK && k <= VK_LAUNCH_APP2); }   // F12 está reservada por Windows
bool btnTarget(int k) { return k > 7 && k < 255 && k != VK_LWIN && k != VK_RWIN && k != VK_ESCAPE && k != VK_PACKET && k != VK_PROCESSKEY; }
vector<int> btnKeys(const Btn& b) {                // las teclas de una acción: una sola, con sus modificadores delante
    switch (b.act) { case B_Play: return {VK_MEDIA_PLAY_PAUSE}; case B_Next: return {VK_MEDIA_NEXT_TRACK}; case B_Prev: return {VK_MEDIA_PREV_TRACK}; case B_Up: return {VK_VOLUME_UP}; case B_Down: return {VK_VOLUME_DOWN}; case B_Copy: return {VK_CONTROL, 'C'}; case B_Paste: return {VK_CONTROL, 'V'}; case B_Shot: return {VK_LWIN, VK_SHIFT, 'S'}; case B_Key: if (btnTarget(b.key)) return {b.key}; } return {};
}
static void send(const vector<int>& k, bool down) {
    vector<INPUT> v; for (size_t i = 0; i < k.size(); i++) { int c = k[down ? i : k.size() - 1 - i]; UINT s = MapVirtualKeyW(c, MAPVK_VK_TO_VSC_EX); INPUT q = {}; q.type = INPUT_KEYBOARD; q.ki.wVk = c; q.ki.wScan = s & 0xFF; q.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | (s & 0xFF00 ? KEYEVENTF_EXTENDEDKEY : 0); v.push_back(q); } if (!v.empty()) SendInput(v.size(), v.data(), sizeof(INPUT));
}
bool btnGame(HWND w) {                             // ¿lo que tienes delante es un juego? Si no se puede saber y ocupa toda la pantalla, se trata como si lo fuera
    if (!w) return false; DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (pid == GetCurrentProcessId()) return false; static DWORD lastPid; static bool last, video; static ULONGLONG at; ULONGLONG now = GetTickCount64();
    if (pid != lastPid || now - at > 30000) { wstring p = pathOf(pid), e = exeOf(p); last = !p.empty() && isGame(p); video = false; for (auto n : {L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"vivaldi.exe", L"vlc.exe", L"mpc-hc64.exe", L"spotify.exe", L"powerpnt.exe", L"explorer.exe"}) video |= e == n; lastPid = pid; at = now; }
    if (last) return true; if (video || (GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false; RECT r; MONITORINFO m = {sizeof m}; return GetWindowRect(w, &r) && GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m) && r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right && r.bottom >= m.rcMonitor.bottom;
}
static LRESULT CALLBACK mouseHook(int n, WPARAM w, LPARAM l) {
    if (n == HC_ACTION && w != WM_MOUSEMOVE && (w == WM_MBUTTONDOWN || w == WM_MBUTTONUP || w == WM_XBUTTONDOWN || w == WM_XBUTTONUP)) {
        auto& m = *(MSLLHOOKSTRUCT*)l; bool ours = !(m.flags & LLMHF_INJECTED);
#ifdef PRUEBA
        ours |= m.dwExtraInfo == 0xD0B;
#endif
        int vk = w == WM_MBUTTONDOWN || w == WM_MBUTTONUP ? VK_MBUTTON : HIWORD(m.mouseData) == 1 ? VK_XBUTTON1 : VK_XBUTTON2, b = bit(vk); bool down = w == WM_MBUTTONDOWN || w == WM_XBUTTONDOWN;
        if (ours && (down ? wantMouse & b : eaten & b)) { if (down) eaten |= b; else eaten &= ~b; PostThreadMessageW(tid, WM_BTN, vk, down); return 1; }   // solo se retiene la subida de lo que se retuvo al bajar
    } return CallNextHookEx(0, n, w, l);
}
static void CALLBACK front(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { PostThreadMessageW(tid, WM_TIMER, 0, 0); }
static void loop(HANDLE ready) {
    MSG m; PeekMessageW(&m, 0, 0, 0, PM_NOREMOVE); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); SetEvent(ready); vector<Btn> l; vector<int> keys; HHOOK hook = 0; vector<std::pair<int, vector<int>>> held; bool on = false;
    auto drop = [&] { for (auto& h : held) send(h.second, false); held.clear(); };
    auto off = [&] { wantMouse = 0; drop(); if (hook) UnhookWindowsHookEx(hook); hook = 0; eaten = 0; for (int k : keys) UnregisterHotKey(0, k); keys.clear(); on = false; };
    auto start = [&] { unsigned mb = 0; for (auto& b : l) if (int z = bit(b.vk)) mb |= z; else if (RegisterHotKey(0, b.vk, MOD_NOREPEAT, b.vk)) keys.push_back(b.vk); if (mb) hook = SetWindowsHookExW(WH_MOUSE_LL, mouseHook, GetModuleHandleW(0), 0); wantMouse = mb; on = true; };
    auto tap = [&](const vector<int>& k, bool down, bool up) { bool mine = !k.empty() && std::find(keys.begin(), keys.end(), k.back()) != keys.end(); if (mine) UnregisterHotKey(0, k.back()); if (down) send(k, true); if (up) send(k, false); if (mine) { Sleep(15); RegisterHotKey(0, k.back(), MOD_NOREPEAT, k.back()); } };   // una acción nunca dispara otra
    fore = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, front, 0, 0, WINEVENT_OUTOFCONTEXT); UINT_PTR t = SetTimer(0, 0, 2000, 0); PostThreadMessageW(tid, WM_NEW, 0, 0);
    while (GetMessageW(&m, 0, 0, 0) > 0) {
        if (m.message == WM_NEW) { off(); std::lock_guard<std::mutex> g(mx); l = next_; if (l.empty()) break; }
        if (m.message == WM_NEW || m.message == WM_TIMER) { bool go = !btnGame(GetForegroundWindow()); if (go != on) { if (go) start(); else off(); } if (m.hwnd) DispatchMessageW(&m); continue; }
        int vk = 0; bool down = true, key = false; if (m.message == WM_BTN) vk = m.wParam, down = m.lParam; else if (m.message == WM_HOTKEY) vk = m.wParam, key = true; else { DispatchMessageW(&m); continue; }
        for (auto& b : l) if (b.vk == vk) { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); if (btnLearn && pid == GetCurrentProcessId()) { if (down) tell(vk, true); break; }   // con su pestaña abierta, pulsar un botón lo elige
            auto k = btnKeys(b); if (k.empty()) { if (down) tell(vk, false); } else if (key) tap(k, true, true); else if (b.act != B_Key) { if (down) tap(k, true, true); } else if (down) tap(k, true, false), held.push_back({vk, k}); break; }
        if (!down) for (size_t i = 0; i < held.size(); i++) if (held[i].first == vk) { send(held[i].second, false); held.erase(held.begin() + i); break; }
    }
    off(); KillTimer(0, t); if (fore) UnhookWinEvent(fore); fore = 0;
}
void buttons(const vector<Btn>& l, std::function<void(int vk, bool learn)> f) {
    if (l.empty() && !th.joinable()) return; { std::lock_guard<std::mutex> g(mx); next_ = l; }
    if (!th.joinable()) { tell = f; HANDLE e = CreateEventW(0, 1, 0, 0); th = std::thread([e] { tid = GetCurrentThreadId(); loop(e); }); WaitForSingleObject(e, 2000); CloseHandle(e); return; }
    PostThreadMessageW(tid, WM_NEW, 0, 0); if (l.empty()) th.join();
}
#ifdef PRUEBA
#include <cstdio>
int checkButtons(const wchar_t* out, bool live) {
    FILE* f = _wfopen(out, L"w"); if (!f) return 1; int bad = 0; auto t = [&](const char* n, bool ok) { fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); bad += !ok; };
    bool one = true; for (int a = B_Normal; a <= B_Key; a++) { auto k = btnKeys({VK_XBUTTON1, a, VK_F24, L""}); int real = 0; for (int x : k) real += x != VK_CONTROL && x != VK_SHIFT && x != VK_LWIN; one &= real <= 1; } t("cada accion pulsa una sola tecla", one);
    t("no se tocan los clics ni las letras", !btnTrigger(VK_LBUTTON) && !btnTrigger(VK_RBUTTON) && !btnTrigger('A') && !btnTrigger(VK_SPACE) && !btnTrigger(VK_RETURN) && !btnTrigger(VK_F12)); t("botones y teclas validos", btnTrigger(VK_XBUTTON1) && btnTrigger(VK_F13) && btnTrigger(VK_MEDIA_PLAY_PAUSE)); t("una tecla no puede ser un clic ni Windows", !btnTarget(VK_LBUTTON) && !btnTarget(VK_XBUTTON2) && !btnTarget(VK_LWIN) && btnTarget('M'));
    t("reconoce un juego", isGame(L"C:\\Steam\\steamapps\\common\\x\\x.exe")); t("Dubhub y el escritorio no son juegos", !btnGame(0) && !btnGame(GetShellWindow()));
    if (live) {
        if (btnGame(GetForegroundWindow())) { fprintf(f, "SALTO hay un juego delante\n"); fclose(f); return 2; }
        static std::atomic<int> n[256], learnt; for (auto& x : n) x = 0; auto cb = [](int vk, bool l) { if (l) learnt++; else n[vk]++; }; auto mouse = [](int b, bool d) { INPUT q = {}; q.type = INPUT_MOUSE; q.mi.mouseData = b; q.mi.dwFlags = d ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP; q.mi.dwExtraInfo = 0xD0B; SendInput(1, &q, sizeof q); };
        buttons({{VK_XBUTTON2, B_Mute, 0, L""}, {VK_XBUTTON1, B_Key, VK_F24, L""}, {VK_F23, B_Mode, 0, L""}, {VK_F22, B_Key, VK_F23, L""}}, cb); Sleep(300); mouse(2, true); mouse(2, false); Sleep(120); t("un clic, una accion", n[VK_XBUTTON2] == 1);
        mouse(1, true); Sleep(80); bool d = GetAsyncKeyState(VK_F24) & 0x8000; mouse(1, false); Sleep(80); t("la tecla dura lo que el boton", d && !(GetAsyncKeyState(VK_F24) & 0x8000)); send({VK_F23}, true); send({VK_F23}, false); Sleep(120); t("una tecla elegida responde", n[VK_F23] == 1); send({VK_F22}, true); send({VK_F22}, false); Sleep(150); t("una accion no dispara otra", n[VK_F23] == 1);
        mouse(1, true); Sleep(60); buttons({}, nullptr); t("al apagar suelta la tecla", !(GetAsyncKeyState(VK_F24) & 0x8000)); t("sin asignar no queda hilo", !th.joinable());
    }
    fprintf(f, "%d fallos\n", bad); fclose(f); return bad ? 1 : 0;
}
#endif
