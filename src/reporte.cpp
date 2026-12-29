// SPDX-License-Identifier: GPL-3.0-only
// Reportar un problema sin salir de Dubhub. Se envía solo lo que la persona escribe, las versiones y, si no lo desmarca, el informe de su equipo
#include "core.h"
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
static const wchar_t* SERVIDOR = L"https://dubhub.easypage.mx/";   // dirección del servicio, terminada en «/». Vacía: los reportes van a GitHub y no se ofrece descargar fotos
wstring server() {
#ifdef PRUEBA
    if (auto v = _wgetenv(L"SERVIDOR")) return v;
#endif
    return SERVIDOR;
}
static std::string json(const wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), 0, 0, 0, 0); std::string u(n, 0), r = "\""; WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), &u[0], n, 0, 0); char h[8]; for (char c : u) if (c == '"' || c == '\\') r += '\\', r += c; else if (c == '\n') r += "\\n"; else if ((BYTE)c < 32) { if (c == '\r') continue; sprintf(h, "\\u%04x", (BYTE)c); r += h; } else r += c; return r + "\"";
}
int sendReport(const wchar_t* kind, const wstring& text, const wstring& info) {   // devuelve el número del reporte; 0 sin conexión, -1 demasiados, -2 no aceptado
    std::string b = "{\"tipo\":" + json(kind) + ",\"texto\":" + json(text) + ",\"version\":" + json(versions()) + ",\"informe\":" + json(info.substr(0, 29000)) + "}", a; int c = fetch(server() + L"reportes", 4096, [&](const BYTE* p, DWORD n) { a.append((const char*)p, n); return true; }, &b); if (c == 429) return -1; if (c != 201) return c ? -2 : 0;
    size_t p = a.find("\"numero\""); int n = p == std::string::npos ? 0 : atoi(a.c_str() + a.find(':', p) + 1); return n > 0 ? n : -2;
}
struct Form { HWND w, text, with, see, law, ok, no, note; HFONT f, b; const wchar_t* kind; wstring info; bool busy = false; shared_ptr<bool> alive = std::make_shared<bool>(true); std::function<void(const wstring&)> say; };
static wstring typed(HWND h) { int n = GetWindowTextLengthW(h); wstring s(n + 1, 0); GetWindowTextW(h, &s[0], n + 1); s.resize(n); return s; }
static void sendForm(Form* f) {
    wstring t = typed(f->text); size_t k = 0; for (wchar_t c : t) k += c > L' '; if (k < 5) { SetWindowTextW(f->note, L"Cuéntanos un poco más para poder ayudarte."); SetFocus(f->text); return; } if (f->busy) return; f->busy = true; EnableWindow(f->ok, 0); SetWindowTextW(f->ok, L"Enviando…"); wstring i = Button_GetCheck(f->with) == BST_CHECKED ? f->info : L""; auto alive = f->alive; auto kind = f->kind;
    std::thread([f, t, i, alive, kind] { int r = sendReport(kind, t, i); ui([f, r, alive] {
        if (!*alive) return; f->busy = false; if (r > 0) { auto s = f->say; DestroyWindow(f->w); s(fmt(L"Gracias. Tu reporte es el número %d", r)); return; } EnableWindow(f->ok, 1); SetWindowTextW(f->ok, L"Enviar");
        SetWindowTextW(f->note, r == -1 ? L"Hoy llegaron muchos reportes desde tu conexión. Prueba más tarde." : r ? L"El servidor no aceptó el reporte. Prueba más tarde." : L"No pude enviarlo. Revisa tu conexión; tu texto sigue aquí."); }); }).detach();
}
static LRESULT CALLBACK formProc(HWND w, UINT m, WPARAM a, LPARAM l) {
    auto f = (Form*)GetWindowLongPtrW(w, GWLP_USERDATA);
    if (m == WM_COMMAND && f) { HWND c = (HWND)l; if (LOWORD(a) == IDCANCEL || c == f->no) DestroyWindow(w); else if (c == f->ok) sendForm(f); else if (c == f->law) ShellExecuteW(0, L"open", L"https://github.com/Dubbxd/dubhub/blob/main/PRIVACIDAD.md", 0, 0, SW_SHOWNORMAL); else if (c == f->see) { saveText(reportPath(), f->info); ShellExecuteW(0, L"open", reportPath().c_str(), 0, 0, SW_SHOWNORMAL); } return 0; }
    if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLOREDIT || m == WM_CTLCOLORBTN) { SetBkColor((HDC)a, 0xFFFFFF); SetTextColor((HDC)a, f && (HWND)l == f->note ? RGB(0xC0, 0x18, 0x40) : RGB(0x22, 0x22, 0x22)); return (LRESULT)GetStockObject(WHITE_BRUSH); }
    if (m == WM_DESTROY && f) { SetWindowLongPtrW(w, GWLP_USERDATA, 0); *f->alive = false; HWND o = GetWindow(w, GW_OWNER); if (o) { EnableWindow(o, 1); if (IsWindowVisible(o)) SetForegroundWindow(o); } HFONT x = f->f, y = f->b; delete f; DeleteObject(x); DeleteObject(y); return 0; }
    return DefWindowProcW(w, m, a, l);
}
HWND reportForm(HWND owner, bool device, const wstring& info, float S, std::function<void(const wstring&)> say) {
    HINSTANCE n = GetModuleHandleW(0); static bool reg; if (!reg) { reg = true; WNDCLASSW c = {}; c.lpfnWndProc = formProc; c.hInstance = n; c.lpszClassName = L"DubhubReporte"; c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW); c.hIcon = LoadIconW(n, MAKEINTRESOURCEW(1)); RegisterClassW(&c); }
    auto P = [S](int v) { return (int)lroundf(v * S); }; RECT r = {0, 0, P(520), P(440)}, o; AdjustWindowRectEx(&r, WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0); if (!owner || !GetWindowRect(owner, &o)) o = {0, 0, 1200, 900}; int ww = r.right - r.left, wh = r.bottom - r.top;
    auto f = new Form; f->say = say; f->info = info; f->kind = device ? L"equipo" : L"problema"; f->w = CreateWindowExW(WS_EX_CONTROLPARENT, L"DubhubReporte", device ? L"Pedir compatibilidad" : L"Reportar un problema", WS_POPUP | WS_CAPTION | WS_SYSMENU, (o.left + o.right - ww) / 2, (o.top + o.bottom - wh) / 2, ww, wh, owner, 0, n, 0); if (!f->w) { delete f; return 0; }
    f->f = CreateFontW(-P(15), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Figtree"); f->b = CreateFontW(-P(17), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Figtree SemiBold");
    auto add = [&](const wchar_t* c, const wchar_t* t, DWORD st, int x, int y, int w, int h, HFONT q = 0) { HWND k = CreateWindowExW(0, c, t, WS_CHILD | WS_VISIBLE | st, P(x), P(y), P(w), P(h), f->w, 0, n, 0); SendMessageW(k, WM_SETFONT, (WPARAM)(q ? q : f->f), 0); return k; };
    add(L"STATIC", device ? L"¿Qué te gustaría ajustar de tu equipo?" : L"¿Qué pasó y qué esperabas que pasara?", 0, 24, 20, 472, 26, f->b); f->text = add(L"EDIT", L"", WS_BORDER | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL, 24, 54, 472, 150); SendMessageW(f->text, EM_SETLIMITTEXT, 3900, 0); SendMessageW(f->text, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(P(8), P(8)));
    f->with = add(L"BUTTON", L"Incluir mis equipos, para hacerlos compatibles", WS_TABSTOP | BS_AUTOCHECKBOX, 24, 218, 340, 26); f->see = add(L"BUTTON", L"Ver qué lleva", WS_TABSTOP, 384, 215, 112, 32); Button_SetCheck(f->with, BST_CHECKED);
    add(L"STATIC", (L"Se envía al servidor de Dubhub lo que escribas, los modelos de tus equipos si lo dejas marcado y tu versión: " + versions() + L". No escribas contraseñas ni datos personales. Solo se usa para mejorar Dubhub.").c_str(), SS_NOPREFIX, 24, 256, 472, 84); f->note = add(L"STATIC", L"", SS_NOPREFIX, 24, 340, 472, 40);
    f->law = add(L"BUTTON", L"Política de datos", WS_TABSTOP, 24, 388, 150, 36); f->no = add(L"BUTTON", L"Cancelar", WS_TABSTOP, 270, 388, 106, 36); f->ok = add(L"BUTTON", L"Enviar", WS_TABSTOP | BS_DEFPUSHBUTTON, 386, 388, 110, 36); SetWindowLongPtrW(f->w, GWLP_USERDATA, (LONG_PTR)f); if (owner) { EnableWindow(owner, 0); ShowWindow(f->w, SW_SHOW); SetFocus(f->text); } return f->w;
}
bool formKey(MSG& m) { HWND r = GetAncestor(m.hwnd, GA_ROOT); wchar_t c[32]; if (!r || !GetClassNameW(r, c, 32) || wcscmp(c, L"DubhubReporte")) return false; return IsDialogMessageW(r, &m); }
