// SPDX-License-Identifier: GPL-3.0-only
// Dubhub: ventana de tarjetas dibujada con GDI, icono de bandeja y atajo de teclado
#include "core.h"
#include <sstream>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dbt.h>
#include <commdlg.h>
#include <ctime>
#include <map>
#include <cstdio>
#include "res.h"
#include "colores.h"
using std::max; using std::min; namespace gx = Gdiplus;

// ---------- Estado ----------
struct Prod { wstring key, name, icon, file, shot, orig; int photo = 0, iw = 0, ih = 0; bool own = false, solo = false, gen = false; float h = .7f; vector<ItemP> items; bool pic() const { return photo || !file.empty(); } ItemP get(G g) const { for (auto& i : items) if (i->group == g) return i; return nullptr; } };
static Pal pal = LIGHT; static Tema tema; static HWND win; static HINSTANCE inst; static float S = 1; static vector<ItemP> items, apps; static vector<Prod> prods; static wstring page, cat = L"Todos"; static wchar_t pop = 0;
static bool scanning, ready, quitting, told, hotkey, monOn, shot, useCable; static wstring keyName; static int prof, skin, theme, scrollY, contentH, W, H; static ULONGLONG scanned;
static ItemP micItem; static wstring micKey = L"yeti", micLast; static bool isYeti;   // el micrófono principal: el de mesa o, si no hay, el de Windows
static Engine eng; static wstring micId, cableId, problem; static HFONT fonts[64]; static UINT showMsg, taskMsg;
static const UINT WM_UI = WM_APP + 1, WM_TRAY = WM_APP + 2; enum { T_METER = 1, T_BEAT, T_SCAN, T_TRIM, T_DAY, T_RAMP, T_LUZ, T_TECLA, T_TRAZO, T_UPD, T_ANIM };
static int P(float v) { return (int)lroundf(v * S); }
static COLORREF cr(COLORREF rgb) { return RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255); }
static gx::Color gc(COLORREF rgb, int a = 255) { return gx::Color(a, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255); }
void ui(std::function<void()> f) { auto p = new std::function<void()>(std::move(f)); if (!win || !PostMessageW(win, WM_UI, 0, (LPARAM)p)) delete p; }
static void inv() { if (win) InvalidateRect(win, 0, 0); }
static void part(const RECT& r) { InvalidateRect(win, &r, 0); UpdateWindow(win); }   // se pinta ya: dos zonas pendientes a la vez harían redibujar la ventana entera
static void askForm(bool device); static wstring appDir(); static std::string u8(const wstring& s); static void picMenu(const wstring& key); static int upCard(int x, int yy, int ww); static void save(); static void route(); static void sync(); static void go(const wstring& p); static void rescan(bool audioOnly);

static CtlP ctl(const ItemP& i, const wchar_t* n) { return i ? i->get(n) : nullptr; }
static ItemP mainMic() { return micItem; }
static wstring micName() { for (auto& p : prods) if (p.key == micKey) return p.name; return L"Tu micrófono"; }
static ItemP current(G g) { for (auto& i : items) if (i->group == g) { auto c = i->get(L"Principal"); if (c && c->val) return i; } return nullptr; }
static ItemP screen() { for (auto& i : items) if (i->group == G::Screen) return i; return nullptr; }
static bool muted() { auto c = ctl(mainMic(), L"Silenciado"); return c && c->val; }

// ---------- Pulsar para hablar ----------
static bool pttOn, pttTalk, pttPick; static int pttKey = VK_RCONTROL; static vector<wstring> pttOpen;   // pttOpen: micrófonos que hay que dejar abiertos al apagarlo
static bool micMute(const CtlP& c) { for (auto& i : items) if (i->group == G::Mic) for (auto& k : i->ctls) if (k == c) return c->name == L"Silenciado"; return false; }
static bool hwMute;                                // callado con su propio botón: Windows no se entera, pero deja de llegar señal
static bool hushed() { return (pttOn ? pttBlock.load() : muted()) || hwMute; }
static void say(const wstring& t, std::function<void()> undo);
static bool byButton() { if (!hwMute || muted()) return false; say(L"Está en silencio con su propio botón. Púlsalo en el micrófono", nullptr); return true; }
static wstring vkName(int k) {
    switch (k) { case VK_RCONTROL: return L"Ctrl derecho"; case VK_LCONTROL: return L"Ctrl izquierdo"; case VK_RSHIFT: return L"Mayús derecha"; case VK_LSHIFT: return L"Mayús izquierda"; case VK_RMENU: return L"Alt Gr"; case VK_LMENU: return L"Alt"; case VK_SPACE: return L"Espacio"; case VK_MBUTTON: return L"Rueda del ratón"; case VK_XBUTTON1: return L"Lateral atrás"; case VK_XBUTTON2: return L"Lateral adelante"; }
    static const wchar_t* MED[] = {L"Silenciar", L"Bajar volumen", L"Subir volumen", L"Siguiente", L"Anterior", L"Detener", L"Reproducir o pausar"}; if (k >= VK_VOLUME_MUTE && k <= VK_MEDIA_PLAY_PAUSE) return MED[k - VK_VOLUME_MUTE]; if (k == VK_PAUSE) return L"Pausa"; if (k == VK_SCROLL) return L"Bloq Despl"; if (k == VK_APPS) return L"Menú"; if (k >= VK_BROWSER_BACK && k <= VK_LAUNCH_APP2) return fmt(L"Tecla especial %d", k - VK_BROWSER_BACK + 1);
    if (k >= VK_F1 && k <= VK_F24) return fmt(L"F%d", k - VK_F1 + 1);
    wchar_t b[64] = L""; UINT sc = MapVirtualKeyW(k, MAPVK_VK_TO_VSC_EX); GetKeyNameTextW((sc & 0xFF) << 16 | (sc & 0xFF00 ? 1 << 24 : 0), b, 64); return b[0] ? wstring(b) : fmt(L"Tecla %d", k);
}
static void setPtt(bool on); static void pttRun();
static vector<Btn> btns; static int btnOpen, btnPick; static void btnApply();   // btnOpen: el botón que se está eligiendo. btnPick: 1 espera una tecla nueva, 2 la tecla que pulsará btnOpen

// ---------- Cambios, deshacer y confirmación ----------
static bool autoHush = true; static void barWatch();
struct Toast { wstring text; std::function<void()> undo, keep; ULONGLONG end = 0; bool revert = false; } static toast;
struct Ch { CtlP c; int v; };
static void say(const wstring& t, std::function<void()> undo = nullptr) { toast = Toast(); toast.text = t; toast.undo = undo; toast.end = GetTickCount64() + 7000; inv(); }
static void keySave() { for (auto& i : items) if (i->save) post([i] { try { i->save(); } catch (Err& e) { ui([e] { say(e.msg); }); } }); }   // el teclado aplica cada cambio al momento, pero solo lo graba cuando terminas
static void keyLater(const CtlP& c) { if (win) for (auto& i : items) if (i->save && std::find(i->ctls.begin(), i->ctls.end(), c) != i->ctls.end()) SetTimer(win, T_TECLA, 900, 0); }
static void put(const CtlP& c, int v) {
    if (pttOn && micMute(c)) return;               // con pulsar para hablar, solo la tecla abre y cierra
    if (c->name == L"Principal" && v) for (auto& i : items) if (i->get(L"Principal") == c) for (auto& o : items) if (o->group == i->group) if (auto k = o->get(L"Principal")) k->val = 0;
    c->val = v; c->err.clear(); c->at = GetTickCount64(); c->want = v; keyLater(c); if (c->pend.exchange(true)) return;
    post([c] { c->pend = false; try { c->write(c->want); } catch (Err& e) { Val r; bool ok = false; try { r = c->read(); ok = true; } catch (Err&) {} ui([=] { if (ok) c->val = r.v; c->err = e.msg; say(e.msg); sync(); }); } });
}
static void settle(bool keep) { Toast t = toast; toast = Toast(); if (keep ? !!t.keep : !!t.undo) (keep ? t.keep : t.undo)(); inv(); }
static void change(const vector<Ch>& l, const wstring& msg, std::function<void()> extra = nullptr) {
    if (pttOn && l.size() == 1 && micMute(l[0].c)) { say(L"El micrófono se abre al mantener " + vkName(pttKey)); return; }
    if (toast.revert) settle(true); auto old = std::make_shared<vector<Ch>>(); CtlP conf;
    for (auto& x : l) if (x.c && x.c->val != x.v) { CtlP was; if (x.c->name == L"Principal") for (auto& i : items) if (i->get(L"Principal") == x.c) was = ctl(current(i->group), L"Principal");   // deshacer = volver al aparato anterior
        if (was) old->push_back({was, 1}); else old->push_back({x.c, x.c->val}); if (x.c->confirm) conf = x.c; put(x.c, x.v); }
    say(msg, [=] { for (auto& x : *old) put(x.c, x.v); if (extra) extra(); say(L"Deshecho"); sync(); });
    if (conf) { toast.revert = true; toast.text = msg + L". ¿La pantalla se ve bien?"; toast.end = GetTickCount64() + 15000; toast.keep = [conf] { post([conf] { try { conf->keep(); } catch (Err&) {} }); say(L"Guardado"); }; }
    sync();
}
struct Fix { wstring key, label, done; Ch c; };
static vector<Fix> fixes() {
    vector<Fix> r; auto y = mainMic(); auto c = ctl(y, L"Principal"); if (c && !c->val) r.push_back({micKey, L"Usar como micrófono", L"Ahora hablas por " + micName(), {c, 1}});
    if (auto o = current(G::Out)) if (auto m = o->get(L"Silenciado")) if (m->val) for (auto& p : prods) for (auto& i : p.items) if (i == o) r.push_back({p.key, L"Activar sonido", L"Sonido activado", {m, 0}});
    for (auto& p : prods) for (auto& i : p.items) if (i->group == G::Screen) if (auto h = i->get(L"Frecuencia")) if (!h->opts.empty() && h->val < h->opts.back() - 1) r.push_back({p.key, fmt(L"Subir a %d Hz", h->opts.back()), fmt(L"Pantalla a %d Hz", h->opts.back()), {h, h->opts.back()}});
    return r;
}
static void optimize() { vector<Ch> l; for (auto& f : fixes()) l.push_back(f.c); if (l.empty()) say(L"Todo está al día"); else change(l, l.size() == 1 ? fixes()[0].done : fmt(L"%d mejoras aplicadas", (int)l.size())); }
// ---------- Ecualizador ----------
static int eqv[3][5]; static bool eqOn = true, eqAfter, filt, filtBusy; static int noiseCut = 1; static void eqEdit();
static CtlP eqCtl(int i) { static CtlP c[5]; if (!c[i]) { c[i] = std::make_shared<Ctl>(); c[i]->name = EQ[i].name; c[i]->unit = L" dB"; c[i]->kind = Kind::Range; c[i]->min = -12; c[i]->max = 12; c[i]->write = [](int) { ui([] { eqEdit(); }); }; c[i]->read = [i] { return Val{eqCtl(i)->val, L""}; }; } return c[i]; }
static void setFilter(bool on);
static void sheet() { if (shot) return; std::string s = "activo=1\n"; char b[120]; snprintf(b, 120, "perfil=%d\necualizador=%d\nruido=%d\n", prof, eqOn, noiseCut); s += b; for (int i = 0; i < 3; i++) { snprintf(b, 120, "eq%d=%d,%d,%d,%d,%d\n", i, eqv[i][0], eqv[i][1], eqv[i][2], eqv[i][3], eqv[i][4]); s += b; } filterSheet(s + "fin\n"); }   // lo mismo que oyes aquí, para Discord y OBS
static void eqSend() { static const int Z[5] = {}; eng.tune(eqOn ? eqv[prof] : Z); }
static void eqEdit() { for (int i = 0; i < 5; i++) eqv[prof][i] = eqCtl(i)->val; eqSend(); save(); inv(); }
static void eqLoad() { for (int i = 0; i < 5; i++) eqCtl(i)->val = eqv[prof][i]; eqSend(); }
static void eqSet(const int g[5], const wchar_t* msg) { vector<int> old(eqv[prof], eqv[prof] + 5); int k = prof; for (int i = 0; i < 5; i++) eqv[prof][i] = g[i]; eqLoad(); save(); say(msg, [old, k] { for (int i = 0; i < 5; i++) eqv[k][i] = old[i]; eqLoad(); save(); }); }
static void setNoise(int i) { noiseCut = i; eng.clean = i; save(); inv(); }
static void setProf(int i) { prof = i; eng.prof = i; eqLoad(); save(); sync(); inv(); }
static const wchar_t* MODES[4][3] = {{L"Discord", L"Hablar y jugar con amigos", L"\uE8BD"}, {L"Stream", L"Voz limpia y cámara en directo", L"\uE714"}, {L"Podcast", L"Voz natural para grabar", L"\uE720"}, {L"Descanso", L"Micrófono cerrado y luz baja", L"\uE708"}};
static vector<Ch> modeSet(int m) {
    vector<Ch> l; auto add = [&](CtlP c, int v) { if (c) l.push_back({c, max(c->min, min(c->max, v))}); }; auto y = mainMic(); auto s = screen(); auto b = ctl(s, L"Brillo");
    if (m == 3) { add(ctl(y, L"Silenciado"), 1); add(b, 30); return l; }
    add(ctl(y, L"Principal"), 1); add(ctl(y, L"Silenciado"), 0); add(ctl(current(G::Out), L"Silenciado"), 0); if (m == 1) { add(b, 70); for (auto& i : items) if (i->group == G::Cam) if (auto c = i->get(L"Brillo")) add(c, c->def); }
    if (m < 2) if (auto h = ctl(s, L"Frecuencia")) if (!h->opts.empty()) l.push_back({h, h->opts.back()});
    return l;
}
static int modeNow() { for (int m = 0; m < 4; m++) { auto l = modeSet(m); bool ok = !l.empty() && (m == 3 || prof == m); for (auto& x : l) ok &= x.c->val == x.v || (pttOn && m != 3 && micMute(x.c)); if (ok && !(pttOn && m == 3)) return m; } return -1; }
// ---------- Modos automáticos ----------
struct Rule { wstring key, exes, label; int mode; bool custom; };   // exes: nombres separados por ;
static vector<Rule> rules = {{L"obs", L"obs64.exe;obs32.exe;streamlabs desktop.exe;streamlabs obs.exe;xsplit.core.exe;twitchstudio.exe;tiktok live studio.exe;", L"OBS y apps de directo", 1, false}, {L"grabar", L"audacity.exe;reaper.exe;adobe audition.exe;adobe audition cc.exe;", L"Audacity y grabadoras", 2, false}, {L"juegos", L"", L"Juegos", 0, false}, {L"discord", L"discord.exe;discordptb.exe;discordcanary.exe;", L"Discord", 0, false}};
struct Snap { wstring item, name, was; int set, old; };                // qué cambió el modo automático y cómo estaba
static vector<Snap> snaps; static bool autoUse = true, adding, fullScan; static int autoMode = -1, baseProf = -1, seq; static wstring autoKey, autoWhy, openRule;
static wstring keyOf(const ItemP& i) { return !i ? L"" : i->id.empty() ? i->name : i->id; }
static CtlP find(const wstring& k, const wstring& n) { for (auto& i : items) if (keyOf(i) == k) if (auto c = i->get(n.c_str())) return c; return nullptr; }
static void notify(const wstring& t, const wstring& m) { NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = win; n.uID = 1; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME; wcsncpy(n.szInfoTitle, t.c_str(), 63); wcsncpy(n.szInfo, m.c_str(), 255); Shell_NotifyIconW(NIM_MODIFY, &n); }
static void autoApply(int m) {                     // -1 = dejar todo como estaba
    auto prev = snaps; snaps.clear(); vector<Ch> todo; vector<bool> used(prev.size());
    if (m >= 0) for (auto& x : modeSet(m)) {
        if (!x.c || x.c->confirm || (x.c->name == L"Silenciado" && m != 3)) continue;   // solo nunca abre un micrófono, activa el sonido ni cambia los Hz
        ItemP it; for (auto& i : items) for (auto& c : i->ctls) if (c == x.c) it = i; Snap s = {keyOf(it), x.c->name, keyOf(it), x.v, x.c->val}; if (s.name == L"Principal") { s.was = keyOf(current(it->group)); s.old = 1; } bool old = false;
        for (size_t k = 0; k < prev.size(); k++) if (prev[k].item == s.item && prev[k].name == s.name && x.c->val == prev[k].set) { s.was = prev[k].was; s.old = prev[k].old; used[k] = old = true; }
        if (!old && x.c->val == x.v) continue; snaps.push_back(s); if (x.c->val != x.v) todo.push_back(x);
    }
    for (size_t k = 0; k < prev.size(); k++) if (!used[k]) { auto c = find(prev[k].item, prev[k].name), w = find(prev[k].was, prev[k].name); if (c && w && c->val == prev[k].set) todo.push_back({w, prev[k].old}); }   // lo que tocaste a mano se respeta
    if (m >= 0 && m < 3) { if (baseProf < 0) baseProf = prof; autoMode = m; if (prof != m) setProf(m); } else if (baseProf >= 0) { int b = baseProf; bool mine = prof == autoMode; baseProf = -1; if (mine) setProf(b); }
    autoMode = m; for (auto& x : todo) put(x.c, x.v); sync(); inv();
}
static void autoOff() { snaps.clear(); autoMode = baseProf = -1; seq++; }   // elegiste un modo a mano: manda el tuyo
static void autoEval() {
    const Rule* a = nullptr; if (autoUse) for (auto& r : rules) if (r.mode >= 0 && ruleActive(r.key)) { a = &r; break; }
    wstring k = a ? a->key + fmt(L"%d", a->mode) : L""; if (k == autoKey) return; int m = a ? a->mode : -1; if (m >= 0 && !fullScan) { rescan(false); return; }   // hay que conocer la pantalla y la cámara antes de tocarlas
    autoKey = k; autoWhy = a ? a->label : L""; int me = ++seq; if (m == autoMode) { sync(); inv(); return; } vector<ItemP> l; for (auto& i : items) if (i->group <= G::Screen) l.push_back(i);
    post([=] { for (auto& i : l) readItem(i); ui([=] { if (me != seq) return; bool had = autoMode >= 0; autoApply(m); if (m < 0 && !had) return; wstring t = m < 0 ? L"Todo como estaba antes" : wstring(L"Modo ") + MODES[m][0] + L" por " + autoWhy;
        if (win && IsWindowVisible(win) && !IsIconic(win)) { if (m < 0) say(t); else say(t, [] { autoApply(-1); say(L"Deshecho"); }); } else if (m >= 0) notify(t, L"Al cerrarla, todo vuelve a como estaba."); }); });
}
static wstring ruleOf(const wstring& path) { wstring e = exeOf(path) + L";"; for (auto& r : rules) if (r.key != L"juegos" && (L";" + r.exes).find(L";" + e) != wstring::npos) return r.key; return isGame(path) ? L"juegos" : L""; }
static void autoStart() { if (autoUse) watchApps(ruleOf, autoEval); else { watchApps(nullptr, autoEval); autoEval(); } }
static void setAutoUse(bool on) { autoUse = on; save(); autoStart(); inv(); }
static void setMode(int m) { autoOff(); int old = prof; auto l = modeSet(m); if (m < 3) setProf(m); change(l, wstring(L"Modo ") + MODES[m][0] + L" activado", [old] { setProf(old); }); }
static void toggleMute() { if (byButton()) return; if (pttOn) { pttBlock = !pttBlock; sync(); inv(); return; } if (auto c = ctl(mainMic(), L"Silenciado")) { put(c, !c->val); sync(); inv(); } }

// ---------- Horario de pantalla ----------
// Un solo aviso de Windows para el próximo cambio; mientras tanto no hace nada.
static bool sched; static int schedAt[2] = {480, 1200}, schedDone; static const wchar_t* DAY[2] = {L"De día", L"De noche"}; static int rampTo = -1, rampAt, rampTry; static void schedEdit(int n); static bool seen();
static CtlP schedLv(int n) { static CtlP c[2]; if (!c[n]) { c[n] = std::make_shared<Ctl>(); c[n]->name = n ? L"Brillo de noche" : L"Brillo de día"; c[n]->unit = L" %"; c[n]->kind = Kind::Range; c[n]->val = -1; c[n]->write = [n](int) { ui([n] { schedEdit(n); }); }; c[n]->read = [n] { return Val{schedLv(n)->val, L""}; }; } return c[n]; }
static wstring hhmm(int m) { return fmt(L"%02d:%02d", m / 60, m % 60); }
static int schedNow(int* id = nullptr, int* ms = nullptr) {   // 0 día, 1 noche; id: este turno de este día; ms: cuánto falta para el siguiente
    FILETIME f; SYSTEMTIME t; GetLocalTime(&t); SystemTimeToFileTime(&t, &f); long long v = ((long long)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000;
#ifdef PRUEBA
    if (const wchar_t* q = _wgetenv(L"DUBHUV_RELOJ")) if (FILE* x = _wfopen(q, L"r")) { int o = 0; if (fscanf(x, "%d", &o) == 1) v += o * 60000LL; fclose(x); }
#endif
    int day = v / 86400000, in = v % 86400000, m = in / 60000, a = schedAt[0], b = schedAt[1], n = (a < b ? m >= a && m < b : m >= a || m < b) ? 0 : 1; if (id) *id = (m < schedAt[n] ? day - 1 : day) * 2 + n; if (ms) *ms = (schedAt[!n] * 60000 - in + 86400000) % 86400000 + 300; return n;
}
static vector<ItemP> dimmable() { vector<ItemP> l; for (auto& i : items) if (i->group == G::Screen && i->get(L"Brillo")) l.push_back(i); return l; }
static void rampStop() { rampTo = -1; if (win) KillTimer(win, T_RAMP); }
static void ramp() {                               // baja o sube poco a poco para no deslumbrar
    auto l = dimmable(); if (l.empty() || rampTo < 0) { rampStop(); return; } auto c = l[0]->get(L"Brillo");
    if (!c->err.empty()) { if (++rampTry > 4) { schedDone = 0; rampStop(); SetTimer(win, T_DAY, 300000, 0); return; } }   // pantalla apagada: lo intenta de nuevo en 5 minutos
    else if (c->val != rampAt) { for (auto& s : snaps) if (s.name == L"Brillo" && s.item == keyOf(l[0])) s.old = rampTo; rampStop(); return; }   // alguien lo movió: manda ese cambio
    else { if (rampAt == rampTo) { rampStop(); return; } rampAt += max(-5, min(5, rampTo - rampAt)); }
    for (auto& i : l) put(i->get(L"Brillo"), rampAt); sync(); inv(); SetTimer(win, T_RAMP, 1500, 0);
}
static bool schedHeld(int v) { bool h = false; if (autoMode >= 0) for (auto& i : dimmable()) for (auto& s : snaps) if (s.name == L"Brillo" && s.item == keyOf(i)) { s.old = v; h = true; } return h; }   // un modo automático usa el brillo: se aplicará al terminar
static void schedEval() {
    if (shot || !win) return; if (!sched) { KillTimer(win, T_DAY); rampStop(); return; } int id, ms, n = schedNow(&id, &ms); SetTimer(win, T_DAY, ms, 0); if (id == schedDone) return;
    auto l = dimmable(); if (l.empty()) { if (!fullScan && !scanning) rescan(false); return; } auto c = l[0]->get(L"Brillo"); int to = max(c->min, min(c->max, schedLv(n)->val)), old = c->val; schedDone = id; save();
    if (schedHeld(to) || to == old) return; rampTo = to; rampAt = old; rampTry = 0; c->err.clear(); ramp(); if (seen()) say(wstring(DAY[n]) + fmt(L": brillo %d %%", to), [old] { rampStop(); for (auto& i : dimmable()) put(i->get(L"Brillo"), old); say(L"Deshecho"); sync(); });
}
static void schedEdit(int n) { save(); int v = schedLv(n)->val; if (!sched || schedNow() != n || schedHeld(v)) return; rampStop(); for (auto& i : dimmable()) put(i->get(L"Brillo"), v); inv(); }
static void setSched(bool on) { sched = on; schedDone = 0; if (on && schedLv(0)->val < 0) { auto l = dimmable(); int v = l.empty() ? 80 : l[0]->get(L"Brillo")->val; schedLv(0)->val = v; schedLv(1)->val = min(40, v); } save(); schedEval(); inv(); }
static void schedMove(int n, int d) { int v = (schedAt[n] + d + 1440) % 1440; if (v == schedAt[!n]) v = (v + d + 1440) % 1440; int was = schedNow(); schedAt[n] = v; if (schedNow() != was) schedDone = 0; else schedNow(&schedDone); save(); schedEval(); inv(); }
static int schedCard(int x, int y, int w);

// ---------- Lectura de la voz ----------
static float level = -120, held = -120, noise = 0, voice = -200; static ULONGLONG said, clipAt, alive, since, recAt; static wstring vstate, cand; static shared_ptr<Take> take; static wstring result; static float fixDb;
static void resetVoice() { hwMute = false; alive = since = GetTickCount64(); said = clipAt = 0; level = held = -120; noise = 0; voice = -200; vstate = cand = L""; }
static wstring judge() {
    ULONGLONG n = GetTickCount64(); if (!ready) return L"wait"; if (micId.empty()) return L"gone"; if (eng.error) return L"fail"; if (muted()) return L"muted"; if (hwMute) return L"button"; if (n - alive > (eng.direct ? 2500 : 15000)) return L"none"; if (n - clipAt < 2000) return L"hot"; if (n - said > 4000) return L"wait";
    return voice < -36 ? L"low" : voice > -13 ? L"hot" : L"ok";
}
static void words(wstring& t, wstring& h) {
    const wstring& s = vstate; if (s == L"gone") { bool bad = !problem.empty(); t = bad ? L"El Yeti no arrancó" : L"Conecta un micrófono"; h = bad ? L"Windows lo detecta, pero el driver falló (código " + problem + L"). Desconéctalo 10 segundos y vuelve a conectarlo." : L"Se activará solo en cuanto Windows lo reconozca."; }
    else if (s == L"fail") { t = L"No pude abrir el micrófono"; h = fmt(L"Otra app puede usarlo en exclusiva, o falta el permiso en Configuración, Privacidad, Micrófono. Código 0x%08lX.", (long)eng.error); }
    else if (s == L"muted" && pttOn && !pttBlock) { t = L"Mantén pulsado para hablar"; h = L"Tu tecla es " + vkName(pttKey) + L". Al soltarla, nadie te oye."; }
    else if (s == L"muted") { t = L"Micrófono silenciado"; h = L"Nadie te escucha en ninguna app."; } else if (s == L"button") { t = L"Silenciado con su botón"; h = L"Vuelve a pulsar el botón del micrófono para que te escuchen."; } else if (s == L"none") { t = L"No llega sonido"; h = isYeti ? L"Revisa el botón de silencio del Yeti y su perilla de ganancia." : L"Revisa si tiene un botón de silencio y que esté bien conectado."; }
    else if (s == L"hot") { t = L"Suenas demasiado fuerte"; h = isYeti ? L"Baja la ganancia en la perilla trasera del Yeti o aléjate un poco." : L"Baja el volumen del micrófono o aléjate un poco."; } else if (s == L"low") { t = L"Se te escucha muy bajo"; h = isYeti ? L"Acércate a unos 15 cm y habla hacia el logo, no hacia la punta." : L"Acércate un poco o sube el volumen del micrófono."; }
    else if (s == L"ok") { t = L"Se te escucha bien"; h = L"Mantén esta distancia y este tono."; } else { t = L"Listo, te escucho"; h = L"Habla con normalidad y te digo cómo suenas."; }
}

// ---------- Dibujo ----------
static HDC dc; static gx::Graphics* gp;
static HFONT font(int px, int w) { for (int i = 0; i < 64; i++) { static int k[64]; int key = P(px) * 1000 + w; if (fonts[i] && k[i] == key) return fonts[i]; if (!fonts[i]) { k[i] = key; return fonts[i] = CreateFontW(-P(px), 0, 0, 0, w == 700 ? 700 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, w == 1 ? L"Segoe Fluent Icons" : w == 600 ? L"Figtree SemiBold" : L"Figtree"); } } return fonts[0]; }
static void dropFonts() { for (auto& f : fonts) if (f) { DeleteObject(f); f = 0; } }
static RECT rc(float x, float y, float w, float h) { return {(int)x, (int)y, (int)(x + w), (int)(y + h)}; }
static int text(RECT r, const wstring& s, int px, int w, COLORREF c, UINT f = 0) { gp->Flush(gx::FlushIntentionSync); SelectObject(dc, font(px, w)); SetTextColor(dc, cr(c)); SetBkMode(dc, TRANSPARENT); if (!(f & DT_WORDBREAK)) f |= DT_SINGLELINE | DT_END_ELLIPSIS; return DrawTextW(dc, s.c_str(), -1, &r, f | DT_NOPREFIX); }
static SIZE measure(const wstring& s, int px, int w, int wrap = 0) { SelectObject(dc, font(px, w)); RECT r = {0, 0, wrap, 0}; DrawTextW(dc, s.c_str(), -1, &r, DT_CALCRECT | DT_NOPREFIX | (wrap ? DT_WORDBREAK : DT_SINGLELINE)); return {r.right, r.bottom}; }
static void path(gx::GraphicsPath& p, gx::RectF r, float d) { d = min(d * 2, min(r.Width, r.Height)); p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90); p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90); p.CloseFigure(); }
static void round(gx::Graphics* g, float x, float y, float w, float h, float rad, gx::Color c, bool stroke = false, float pw = 1) { if (w <= 0 || h <= 0) return; gx::GraphicsPath p; path(p, gx::RectF(x, y, w - (stroke ? 1 : 0), h - (stroke ? 1 : 0)), rad); if (stroke) { gx::Pen q(c, pw); g->DrawPath(&q, &p); } else { gx::SolidBrush b(c); g->FillPath(&b, &p); } }
static void box(RECT r, float rad, COLORREF c) { if (!rad) { gx::SolidBrush b(gc(c)); gp->SetPixelOffsetMode(gx::PixelOffsetModeNone); gp->FillRectangle(&b, (int)r.left, (int)r.top, (int)(r.right - r.left), (int)max(1L, r.bottom - r.top)); gp->SetPixelOffsetMode(gx::PixelOffsetModeHalf); return; } round(gp, r.left, r.top, r.right - r.left, r.bottom - r.top, rad, gc(c)); }
static void edge(RECT r, float rad, COLORREF c, float pw = 1) { round(gp, r.left, r.top, r.right - r.left, r.bottom - r.top, rad, gc(c), true, pw); }
static void shade(RECT r, float rad) {              // solo el borde: el centro lo tapa la tarjeta y pintarlo costaba dos tercios del dibujo
    int k0 = (int)ceilf(rad), w = r.right - r.left, h = r.bottom - r.top; auto st = gp->Save(); if (w > 2 * k0 && h > 2 * k0) { gp->ExcludeClip(gx::Rect(r.left + k0, r.top + 1, w - 2 * k0, h - 2)); gp->ExcludeClip(gx::Rect(r.left + 1, r.top + k0, w - 2, h - 2 * k0)); }
    for (int i = 9; i > 0; i--) { float k = i * 1.5f * S; round(gp, r.left - k, r.top - k + P(3), r.right - r.left + 2 * k, r.bottom - r.top + 2 * k, rad + k, gx::Color(theme == 1 ? 16 : 3, 0, 0, 0)); }
    gp->Restore(st);
}
static void icon(RECT r, const wchar_t* g, int px, COLORREF c) { text(r, g, px, 1, c, DT_CENTER | DT_VCENTER); }

static gx::Bitmap* photo(int id) {                 // las fotos van dentro del programa; se leen, se dibujan y se sueltan
    HRSRC r = FindResourceW(inst, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (!r) return 0; DWORD n = SizeofResource(inst, r); HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, n); memcpy(GlobalLock(m), LockResource(LoadResource(inst, r)), n); GlobalUnlock(m); IStream* s; CreateStreamOnHGlobal(m, 1, &s); auto b = new gx::Bitmap(s); s->Release(); return b;
}
static const int* screenOf(int id) {                // tamaño de la imagen y dónde está su pantalla
    static const int A[] = {482, 452, 43, 41, 396, 225}, B[] = {660, 452, 132, 41, 396, 225}, C[] = {692, 400, 46, 41, 600, 251}; if (id == IMG_MON) return A; if (id < IMG_FORMA) return 0; wstring s = FORMAS[id - IMG_FORMA]; return s == L"p_v" ? A : s == L"p_alas" ? B : s == L"p_ancha" ? C : 0;
}
// Las fotos originales miden lo mismo que nuestros modelos 3D: la perilla, las luces y las teclas caen en su sitio
static wstring appDir(); static wstring shotDir() { return appDir() + L"mis-imagenes\\descargadas"; }
static vector<wstring> origNames(const Prod& p) { if (p.orig.empty()) return {}; if (p.orig == L"yeti") return {L"yeti-negro", L"yeti-plata", L"yeti-azul"}; return {p.orig}; }
static wstring origFile(const Prod& p) { auto n = origNames(p); return n.empty() ? L"" : shotDir() + L"\\" + n[n.size() > 1 ? skin : 0] + L".png"; }
static bool there(const wstring& f) { return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES; }
static gx::Bitmap* picture(const Prod& p) { if (p.photo) if (wstring f = origFile(p); !f.empty() && there(f)) { std::unique_ptr<gx::Bitmap> o(new gx::Bitmap(f.c_str())), b(photo(p.photo == IMG_YETI ? IMG_YETI + skin : p.photo)); if (b && o->GetLastStatus() == gx::Ok && o->GetWidth() == b->GetWidth() && o->GetHeight() == b->GetHeight()) return o.release(); }
    if (p.photo) return photo(p.photo == IMG_YETI ? IMG_YETI + skin : p.photo); auto b = p.file.empty() ? nullptr : new gx::Bitmap(p.file.c_str()); if (b && b->GetLastStatus() != gx::Ok) { delete b; b = nullptr; } return b; }
// La palabra "dubhub" con las dos u sonriendo. Todos los redondos comparten radio (19) y grosor (10,5). Mide 61,25 de alto
static float word(gx::Graphics* g, float x, float y, float h, const char* s, gx::Color ink, gx::Color hot) {   // devuelve el ancho; sin g solo mide
    const float k = h / 61.25f, w = 10.5f * k, r = 19 * k, top = y, foot = y + h, c = foot - w / 2 - r, q = r - k; float a = x + w / 2, end = a; gx::Pen p(ink, w), u(hot, w); u.SetStartCap(gx::LineCapRound); u.SetEndCap(gx::LineCapRound);
    for (; *s; s++) {
        float wide = *s == 'd' || *s == 'b' ? 2 * r : 2 * q; end = a + wide;
        if (g) { if (*s == 'u') { gx::GraphicsPath m; m.AddLine(a, c - 7 * k, a, c); m.AddArc(a, c - r, 2 * q, 2 * r, 180, -180); m.AddLine(end, c, end, c - 7 * k); g->DrawPath(&u, &m); } else { float t = *s == 'd' ? end : a; g->DrawLine(&p, t, top, t, foot); if (*s == 'h') { gx::GraphicsPath m; m.AddArc(a, c - r, 2 * q, 2 * r, 180, 180); m.AddLine(end, c, end, foot); g->DrawPath(&p, &m); } else g->DrawEllipse(&p, a, c - r, 2 * r, 2 * r); } }
        a = end + (*s == 'b' ? 17 : 18) * k;
    }
    return end + w / 2 - x;
}
static void badge(gx::Graphics* g, float z, gx::Color ink, gx::Color hot) { float h = z / word(0, 0, 0, 1, "du", ink, hot); word(g, 0, (z - h) / 2, h, "du", ink, hot); }   // en la bandeja no cabe la palabra
// ---------- Luz de los audífonos ----------
static int lzFx = -1, lzHue = 345, lzSat = 100, lzLv = 100; static bool lzGo;   // lzFx: -1 sin elegir, 0 apagada, 1 fija, 2 respirar, 3 destello, 4 arcoíris
static COLORREF hsv(float h, float s, float v) { auto f = [&](float n) { float k = fmodf(n + h / 60, 6); return (int)lroundf(255 * v * (1 - s * max(0.f, min(min(k, 4 - k), 1.f)))); }; return f(5) << 16 | f(3) << 8 | f(1); }
static void tint(BYTE* px, int n, int w) {         // el logotipo de la foto se enciende con tu color
    COLORREF c = hsv(lzHue, lzSat / 100.f, .35f + .65f * lzLv / 100.f); for (int i = 0; i < n; i++) { BYTE* q = px + 4 * i; int b = q[0], g = q[1], r = q[2], mx = max(r, max(g, b)), mn = min(r, min(g, b)); if (mx - mn < 34 || g > min(r, b) + 12) continue; float z = mx / 255.f; COLORREF k = lzFx == 4 ? hsv(i % w * 1400.f / w, .85f, 1) : c; if (!lzFx) k = 0x3A3A3A; q[2] = (k >> 16 & 255) * z; q[1] = (k >> 8 & 255) * z; q[0] = (k & 255) * z; }
}
struct Tile { HBITMAP b; int w, h; }; static std::map<wstring, Tile> tiles;
static void dropTiles() { for (auto& t : tiles) DeleteObject(t.second.b); tiles.clear(); }
static gx::RectF fit(float iw, float ih, float ph, float w, float h) { float z = min(h * ph / (ih - 52), w * .9f / (iw - 52)), fw = iw * z, fh = ih * z; return gx::RectF((w - fw) / 2, h * (h < P(80) ? .5f : .93f) - (h < P(80) ? fh / 2 : (ih - 26) * z), fw, fh); }
static CtlP drag_(); static unsigned kbHash(const ItemP& i); static void kbTint(BYTE* px, int w, int h, gx::RectF q, int iw, const ItemP& i);
static void tile(const Prod& p, RECT r) {          // foto de frente y sin fondo, guardada con transparencia
    int w = r.right - r.left, h = r.bottom - r.top; if (w < 4 || h < 4) return; if (!p.pic()) { icon(r, p.icon.c_str(), max(18, (int)(h / S * .4f)), pal.mut); return; }
    int id = p.photo == IMG_YETI ? IMG_YETI + skin : p.photo; wstring k = fmt(L"%d %d %d %d ", id, w, h, theme) + p.file; ItemP kb = p.key == L"teclado" ? p.get(G::Keyboard) : ItemP(); if (kb && !kb->cells) kb.reset(); if (kb) k += fmt(L" %x", kbHash(kb)); auto it = tiles.find(k);
    if (it == tiles.end()) {
        if (tiles.size() > 48) dropTiles(); BITMAPINFO bi = {}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* px = 0; HBITMAP hb = CreateDIBSection(0, &bi, DIB_RGB_COLORS, &px, 0, 0); if (!hb) return;
        gx::Bitmap bm(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px); gx::Graphics g(&bm); g.SetInterpolationMode(gx::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); std::unique_ptr<gx::Bitmap> im(picture(p));
        if (im) { gx::RectF q = fit(im->GetWidth(), im->GetHeight(), p.h, w, h); float fw = q.Width, fh = q.Height, y = q.Y;
            if (theme && h >= P(80)) { gx::GraphicsPath e; float gw = min((float)w, fw * 1.2f); e.AddEllipse(gx::RectF((w - gw) / 2, max(0.f, y), gw, min((float)h, y + fh) - max(0.f, y))); gx::PathGradientBrush b(&e); int n = 1; gx::Color out(0, 255, 255, 255); b.SetCenterColor(gx::Color(70, 255, 255, 255)); b.SetSurroundColors(&out, &n); g.FillPath(&b, &e); }   // en oscuro, una luz detrás separa el producto negro del fondo
            g.DrawImage(im.get(), gx::RectF((w - fw) / 2, y, fw, fh)); }
        g.Flush(gx::FlushIntentionSync); if (p.photo == IMG_ROG && lzFx >= 0) tint((BYTE*)px, w * h, w); if (kb && im) kbTint((BYTE*)px, w, h, fit(im->GetWidth(), im->GetHeight(), p.h, w, h), im->GetWidth(), kb);   // la foto se ilumina con tu color
        it = tiles.emplace(k, Tile{hb, w, h}).first;
    }
    gp->Flush(gx::FlushIntentionSync); HDC m = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(m, it->second.b); BLENDFUNCTION f = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; GdiAlphaBlend(dc, r.left, r.top, w, h, m, 0, 0, w, h, f); SelectObject(m, o); DeleteDC(m);
}

static void lzArm() { wstring me = fmt(L"%d ", IMG_ROG); for (auto t = tiles.begin(); t != tiles.end();) if (t->first.find(me) == 0) { DeleteObject(t->second.b); t = tiles.erase(t); } else ++t; lzGo = true; if (win) SetTimer(win, T_LUZ, 300, 0); inv(); }   // el aparato guarda cada cambio: se envía uno solo cuando sueltas
static void mlSend(); static void lzSend() { KillTimer(win, T_LUZ); mlSend(); if (!lzGo) return; lzGo = false; for (auto& p : prods) if (auto c = ctl(p.get(G::Ear), L"Luz")) put(c, max(0, lzFx) << 24 | hsv(lzHue, lzSat / 100.f, lzLv / 100.f)); save(); }
static CtlP lzCtl(int n) { static CtlP c[2]; int* v = n ? &lzLv : &lzHue; if (!c[n]) { auto k = c[n] = std::make_shared<Ctl>(); k->name = n ? L"Intensidad" : L"Color"; k->unit = n ? L" %" : L"°"; k->kind = Kind::Range; k->min = n ? 5 : 0; k->max = n ? 100 : 359; k->write = [n](int x) { ui([n, x] { if (n) lzLv = x; else lzHue = x, lzSat = 100; if (lzFx < 1 || (lzFx == 4 && !n)) lzFx = 1; lzArm(); }); }; k->read = [v] { return Val{*v, L""}; }; } if (drag_() != c[n] && !c[n]->pend) c[n]->val = *v; return c[n]; }

// ---------- Luz del micrófono ----------
static struct { int mode = -1, zone = 0, hue[2] = {345, 222}, sat[2] = {100, 100}, lv = 100; bool go = false; } ml;   // mode: -1 sin elegir, 0 apagada, 1 un color, 2 dos colores
static void mlArm() { ml.go = true; if (win) SetTimer(win, T_LUZ, 400, 0); inv(); }
static int mlRgb(int z) { return ml.mode < 1 ? 0 : (int)hsv(ml.hue[z], ml.sat[z] / 100.f, ml.lv / 100.f); }
static void mlSend() { if (!ml.go) return; ml.go = false; for (auto& p : prods) if (auto i = p.get(G::Ear)) if (auto c = i->get(L"Luz del micrófono")) { put(i->get(L"Luz de abajo"), mlRgb(ml.mode == 2)); put(c, mlRgb(0)); } save(); }
static CtlP tmCtl(); static CtlP mlCtl(int n) { static CtlP c[2]; int* v = n ? &ml.lv : &ml.hue[ml.mode == 2 ? ml.zone : 0]; if (!c[n]) { auto k = c[n] = std::make_shared<Ctl>(); k->name = n ? L"Intensidad" : L"Color"; k->unit = n ? L" %" : L"°"; k->kind = Kind::Range; k->min = n ? 5 : 0; k->max = n ? 100 : 359; k->write = [n](int x) { ui([n, x] { int z = ml.mode == 2 ? ml.zone : 0; if (n) ml.lv = x; else ml.hue[z] = x, ml.sat[z] = 100; if (ml.mode < 1) ml.mode = 1; mlArm(); }); }; k->read = [n] { return Val{n ? ml.lv : ml.hue[ml.mode == 2 ? ml.zone : 0], L""}; }; } if (drag_() != c[n] && !c[n]->pend) c[n]->val = *v; return c[n]; }

// ---------- Zonas que se pueden pulsar ----------
struct Hot { RECT r; wstring id; std::function<void()> act; CtlP slide; bool top; }; static vector<Hot> hots; static wstring hover, focus; static bool keys, onTop; static CtlP drag; static CtlP drag_() { return drag; } static bool hit(RECT r, const wstring& id, std::function<void()> f, CtlP s = nullptr); static RECT toastR; static RECT dragR; static int dragOld, headH;
static bool hit(RECT r, const wstring& id, std::function<void()> f, CtlP s) { hots.push_back({r, id, std::move(f), s, onTop}); if (keys && focus == id) { RECT q = r; InflateRect(&q, P(3), P(3)); edge(q, P(12), pal.ink, 2 * S); } return hover == id; }
static int button(int x, int y, const wstring& t, const wstring& id, std::function<void()> f, int kind = 0, int w = 0, const wchar_t* ic = 0) {   // 0 borde, 1 principal, 2 marcado, 3 enlace
    int tw = measure(t, 15, kind == 1 ? 600 : 400).cx + (ic ? P(28) : 0), bw = w ? w : tw + P(kind == 3 ? 4 : 34); RECT r = rc(x, y, bw, P(44)); bool h = hit(r, id, std::move(f)); COLORREF c = pal.ink;
    if (kind == 1) { box(r, P(w ? 12 : 22), h ? tema.on ? tono::mix(pal.hot, 0, .11f) : 0xC71843 : pal.hot); c = pal.hotInk; } else if (kind == 2) { box(r, P(22), pal.act); c = pal.actInk; } else if (kind == 0) { if (h) box(r, P(22), pal.soft); edge(r, P(22), h ? pal.ink : pal.line); }
    int tx = x + (bw - tw) / 2; if (ic) { icon(rc(tx, y, P(20), P(44)), ic, 17, c); tx += P(28); } text(rc(tx, y, tw + P(6), P(44)), t, 15, kind == 1 || kind == 3 ? 600 : 400, c, DT_VCENTER); if (kind == 3) { SIZE z = measure(t, 15, 600); gx::Pen p(gc(c), S); gp->DrawLine(&p, tx, y + P(32), tx + (int)z.cx, y + P(32)); }
    return bw;
}
static void sw(int x, int y, bool on, bool h) { round(gp, x, y, P(48), P(28), P(14), gc(on ? pal.act : h ? pal.mut : 0xB5B5B5)); round(gp, x + (on ? P(23) : P(3)), y + P(3), P(22), P(22), P(11), gc(on ? pal.actInk : 0xFFFFFF)); }

// ---------- Medidor de voz ----------
static COLORREF mix(COLORREF a, COLORREF b, int k) { COLORREF c = 0; for (int s = 0; s < 24; s += 8) c |= (((a >> s & 255) * k + (b >> s & 255) * (255 - k)) / 255) << s; return c; }

// ---------- El micrófono como control ----------
// La voz sale del micrófono con las cinco barras del logo. La rueda y el botón de la foto son la rueda y el botón de verdad.
static const float YK[3][4] = {{102.f / 205, 205.1f / 451, 102.f / 205, 170.3f / 451}, {102.3f / 208, 200.3f / 450, 102.3f / 208, 164.8f / 450}, {102.8f / 205, 203.2f / 451, 102.8f / 205, 168.9f / 451}};   // rueda y luz en cada color
static RECT stage, stageV, stageL; static int stageIn; static POINT dialC; static float dialA, dialV; static float wave[3], past[6]; static bool blink; static const Prod* prod(const wstring& k);
static bool deaf() { return vstate == L"gone" || vstate == L"muted" || vstate == L"button" || vstate == L"fail"; }
static void waveStep() { float a = deaf() ? 0 : max(0.f, min(1.f, (level + 52) / 42)); for (int i = 5; i; i--) past[i] = past[i - 1]; past[0] = a; for (int i = 0; i < 3; i++) { float t = past[i * 2]; wave[i] += (t > wave[i] ? .55f : .18f) * (t - wave[i]); } }   // cada fila repite a la anterior un instante después
static void voiceBars(float cx, float in, float mid, float pitch, float th, float room) {
    static const float FORM[3] = {1, .88f, .62f};   // el contorno de la D
    for (int i = -2; i <= 2; i++) { float a = wave[abs(i)], len = th + (room - th) * FORM[abs(i)] * a; COLORREF c = mix(pal.hot, pal.line, (int)(255 * min(1.f, a * 3))); round(gp, cx + in, mid + i * pitch - th / 2, len, th, th / 2, gc(c)); round(gp, cx - in - len, mid + i * pitch - th / 2, len, th, th / 2, gc(c)); }
}
static void anyStage(const Prod& p, RECT r, bool hots, bool bars) {   // cualquier otro micrófono: su foto, o un círculo con su icono, y tu voz a los lados
    int w = r.right - r.left, h = r.bottom - r.top; float cx = r.left + w / 2.f, in, mid; float d = min(h * .5f, w * .34f); bool pic = p.pic() && p.iw > 52 && p.ih > 52;
    if (pic) { gx::RectF q = fit(p.iw, p.ih, p.h, w * .62f, h); in = q.Width * (p.iw - 52) / p.iw / 2 + P(16); mid = r.top + q.Y + q.Height / 2; } else { in = d / 2 + P(16); mid = r.top + h * .5f; }
    float pitch = min(h * .085f, P(30) * 1.f), th = pitch * .72f; voiceBars(cx, in, mid, pitch, th, w / 2.f - in - P(4)); if (bars && !theme) return;
    if (pic) { RECT q = r; q.left += (int)(w * .19f); q.right = q.left + (int)(w * .62f); tile(p, q); } else { round(gp, cx - d / 2, mid - d / 2, d, d, d / 2, gc(pal.soft)); icon(rc((int)(cx - d / 2), (int)(mid - d / 2), (int)d, (int)d), p.icon.c_str(), max(18, (int)(d / S * .42f)), pal.ink); }
    if (hots) { stage = r; stageIn = in - 1; stageV = rc(r.left, mid - 2.5f * pitch, w, 5 * pitch); SetRectEmpty(&stageL); }
}
static void drawStage(RECT r, bool hots, bool bars = false, bool home = page.empty()) {   // bars: solo las barras, para animarlas sin repintar el micrófono
    auto p = prod(micKey); if (!p) return; if (p->photo != IMG_YETI) { anyStage(*p, r, hots, bars); return; } int w = r.right - r.left, h = r.bottom - r.top; float cx = r.left + w / 2.f; static const int SZ[3][2] = {{205, 451}, {208, 450}, {205, 451}}; gx::RectF q = fit(SZ[skin][0], SZ[skin][1], p->h, w, h); auto k = YK[skin]; float u = q.Height / 451, kx = r.left + q.X + k[0] * q.Width, ky = r.top + q.Y + k[1] * q.Height, lx = r.left + q.X + k[2] * q.Width, ly = r.top + q.Y + k[3] * q.Height;
    float pitch = 27 * u, th = 19.5f * u, mid = r.top + q.Y + 84 * u, in = 64 * u, room = w / 2.f - in - P(4);
    voiceBars(cx, in, mid, pitch, th, room);
    if (bars && !theme) return; tile(*p, r); if (bars) return; auto v = ctl(mainMic(), L"Volumen"); if (hots) { stage = r; stageIn = in - 1; stageV = rc(r.left, mid - 2.5f * pitch, w, 5 * pitch); stageL = v ? rc(lx - 14 * u, ly - 14 * u, 28 * u, 24 * u) : RECT{}; } if (!v) return; bool mu = hushed(), hm = hover == L"ybtn", hk = hover == L"ydial" || drag == v; float R = 25 * u, off = 108 * u, base = r.top + q.Y + 250 * u; gx::Pen ln(gc(pal.mut), S);
    if (mu && blink) { gx::SolidBrush b(gc(skin == 1 ? 0xB8B8B4 : 0x1C1C1C)); gp->FillEllipse(&b, lx - 4 * u, ly - 4 * u, 8 * u, 8 * u); }
    else { gx::GraphicsPath e; e.AddEllipse(lx - 13 * u, ly - 13 * u, 26 * u, 26 * u); gx::PathGradientBrush b(&e); int n = 1; gx::Color o(0, 255, 30, 40); b.SetCenterColor(gx::Color(190, 255, 40, 50)); b.SetSurroundColors(&o, &n); gp->FillPath(&b, &e); gx::SolidBrush d(gc(0xFF4A50)); gp->FillEllipse(&d, lx - 2.6f * u, ly - 2.6f * u, 5.2f * u, 5.2f * u); }
    if (home) return;
    if (hm) { gx::Pen g(gc(0xFFFFFF, 220), 1.5f * S); gp->DrawEllipse(&g, lx - 10 * u, ly - 10 * u, 20 * u, 20 * u); }
    float f = (v->val - v->min) / (float)max(1, v->max - v->min); gx::Pen bk(gx::Color(skin == 1 ? 70 : 90, skin == 1 ? 0 : 255, skin == 1 ? 0 : 255, skin == 1 ? 0 : 255), 4 * u), ar(gc(mu ? 0x9A9A9A : hk ? tema.on ? tono::mix(pal.ring, 0xFFFFFF, .2f) : 0xFF3D68 : skin == 1 ? pal.hot : pal.ring), 4 * u); for (auto z : {&bk, &ar}) { z->SetStartCap(gx::LineCapRound); z->SetEndCap(gx::LineCapRound); }
    gp->DrawArc(&bk, kx - R, ky - R, 2 * R, 2 * R, 135, 270); if (f > .004f) gp->DrawArc(&ar, kx - R, ky - R, 2 * R, 2 * R, 135, 270 * f); float an = (135 + 270 * f) * 3.14159f / 180; { gx::SolidBrush b(gc(0xFFFFFF)); gp->FillEllipse(&b, kx + cosf(an) * 7.2f * u - 1.8f * u, ky + sinf(an) * 7.2f * u - 1.8f * u, 3.6f * u, 3.6f * u); }
    gx::PointF A[] = {{lx - 11 * u, ly}, {cx - off + 14 * u, ly}, {cx - off + 14 * u, base - 17 * u}, {cx - off + 4 * u, base - 17 * u}}, B[] = {{kx + R + 5 * u, ky}, {cx + off - 14 * u, ky}, {cx + off - 14 * u, base - 17 * u}, {cx + off - 4 * u, base - 17 * u}}; gp->DrawLines(&ln, A, 4); gp->DrawLines(&ln, B, 4);   // cada mando, unido a su dato
    int lw = (int)(w / 2.f - off), big = lw > P(120) ? 34 : 26; RECT a = rc(r.left, base - P(38), lw, P(42)), b = rc(cx + off, base - P(38), lw, P(42)); text(a, mu ? (lw > P(130) ? L"En silencio" : L"Silencio") : L"En vivo", lw > P(120) ? 26 : 19, 600, mu ? pal.warn : pal.ink, DT_RIGHT | DT_VCENTER); text(b, fmt(L"%d %%", v->val), big, 600, pal.ink, DT_VCENTER);
    text(rc(a.left, a.bottom, lw, P(20)), pttOn ? (mu ? L"Mantén tu tecla" : L"Hablando") : hwMute && !muted() ? L"Con su botón" : mu ? L"Toca para hablar" : L"Toca para callar", 14, 400, hm ? pal.ink : pal.mut, DT_RIGHT); text(rc(b.left, b.bottom, lw, P(20)), L"Gira la rueda", 14, 400, hk ? pal.ink : pal.mut);
    if (!hots) return; auto m = ctl(mainMic(), L"Silenciado"); auto tog = [m] { if (byButton()) return; if (pttOn) { say(L"Pulsar para hablar está activado"); return; } if (m) change({{m, !m->val}}, m->val ? L"Micrófono activado" : L"Micrófono en silencio"); }; hit(rc(a.left, a.top, lw, P(66)), L"ybtn", tog, nullptr); hit(rc(lx - 14 * u, ly - 13 * u, 28 * u, 23 * u), L"ybtn", tog, nullptr); hit(rc(kx - 31 * u, ky - 25 * u, 62 * u, 56 * u), L"ydial", nullptr, v); hit(rc(b.left, b.top, lw, P(66)), L"ydial", nullptr, v); dialC = {(LONG)kx, (LONG)ky};
}

// ---------- Páginas ----------
static const Prod* prod(const wstring& k) { for (auto& p : prods) if (p.key == k) return &p; return nullptr; }
static wstring shortName(const ItemP& i) { for (auto& p : prods) for (auto& x : p.items) if (x == i) return p.name; return i ? i->name : L"Ninguno"; }
static wstring subtitle(const Prod& p) {
    auto on = [](const ItemP& i) { auto c = ctl(i, L"Principal"); return c && c->val; }; auto mu = [](const ItemP& i) { auto c = ctl(i, L"Silenciado"); return c && c->val; };
    if (p.key == micKey) { auto m = p.get(G::Mic); if (!m) return problem.empty() ? L"Desconectado" : L"Falló al arrancar"; return mu(m) ? L"En silencio" : on(m) ? wstring(L"Tu micrófono") : L"En espera, hablas por " + shortName(current(G::Mic)); }
    if (auto c = p.get(G::Cam)) return on(p.get(G::Mic)) ? L"Cámara y micrófono actual" : L"Cámara lista"; if (auto s = p.get(G::Screen)) { auto h = s->get(L"Frecuencia"); return sched ? wstring(DAY[!schedNow()]) + L" a las " + hhmm(schedAt[!schedNow()]) : h ? wstring(L"Pantalla principal") : L"Conectada"; }
    if (auto e = ctl(p.get(G::Ear), L"Estado")) if (e->err.empty() && !e->val) return L"Guardados o apagados";
    if (auto o = p.get(G::Out)) return on(o) ? (mu(o) ? L"En silencio" : L"Tu salida de sonido") : L"Conectados, sin usar"; if (p.get(G::Mouse)) return p.get(G::Mouse)->get(L"Receptor") ? L"En reposo o apagado" : L"Conectado"; if (p.get(G::Keyboard)) return L"Conectado";
    if (auto g = p.get(G::Gpu)) { auto t = g->get(L"Temperatura"); return !t ? L"Conectada" : t->val < 75 ? L"Temperatura normal" : L"Muy caliente"; } return L"Conectado";
}
struct Fact { const wchar_t* icon; wstring value, name; };
static vector<Fact> facts(const Prod& p) {          // siempre tres datos por aparato, para que todas las tarjetas sean iguales
    vector<Fact> f; auto num = [&](const ItemP& i, const wchar_t* n, const wchar_t* ic, const wchar_t* name) { if (auto c = ctl(i, n)) if (c->err.empty() && (c->kind != Kind::Choice || c->val >= 0)) { wstring t = c->kind == Kind::Info ? c->text : fmt(L"%d", c->val) + c->unit; for (size_t k = 0; k < c->names.size() && k < c->opts.size(); k++) if (c->opts[k] == c->val) t = c->names[k]; f.push_back({ic, t, name}); } };
    auto khz = [&](const ItemP& i) { if (auto c = ctl(i, L"Formato")) f.push_back({L"\uE9D9", c->text.substr(0, c->text.find(L',')), L"Calidad"}); }; auto m = p.get(G::Mic), o = p.get(G::Out);
    if (p.key == micKey) { num(m, L"Volumen", L"\uE767", L"Volumen"); f.push_back({L"\uE77B", PROF[prof].name, L"Perfil"}); khz(m); }
    else if (auto c = p.get(G::Cam)) { num(c, L"Brillo", L"\uE706", L"Brillo"); num(c, L"Contraste", L"\uE7A1", L"Contraste"); if (has(c->name, L"1080")) f.push_back({L"\uE714", L"1080p", L"Vídeo"}); }
    else if (auto c = p.get(G::Screen)) { num(c, L"Frecuencia", L"\uEC4A", L"Frecuencia"); num(c, L"Brillo", L"\uE706", L"Brillo"); if (auto z = ctl(c, L"Resolución")) f.push_back({L"\uE740", z->text.substr(z->text.rfind(L' ') + 1) + L"p", L"Resolución"}); }
    else if (auto c = p.get(G::Gpu)) { num(c, L"Temperatura", L"\uE9CA", L"Temperatura"); num(c, L"Ventilador", L"\uE895", L"Ventilador"); num(c, L"Memoria", L"\uE950", L"Memoria"); }
    else if (auto c = p.get(G::Mouse)) { num(c, L"Batería", L"\uE83F", L"Batería"); if (f.empty() && c->get(L"Receptor")) f.push_back({L"\uE996", L"Sin leer", L"Batería"}); num(c, L"Sensibilidad", L"\uE7C9", L"Sensibilidad"); if (auto w = c->get(L"Conexión"); (c->get(L"Receptor") || c->get(L"Batería")) && !(w && w->text == L"USB")) f.push_back({L"\uE701", L"Inalámbrica", L"Conexión"}); else num(c, L"Conexión", L"\uE701", L"Conexión"); if (p.key == L"raton" && f.size() < 3) f.push_back({L"\uE962", L"60 g", L"Peso"}); }
    else if (p.get(G::Keyboard)) { num(p.get(G::Keyboard), L"Conexión", L"\uE88E", L"Conexión"); if (p.key == L"teclado") { f.push_back({L"\uE945", L"Magnéticas", L"Teclas"}); f.push_back({L"\uE765", L"Completo", L"Tamaño"}); } }
    else { if (auto b = ctl(p.get(G::Ear), L"Batería")) if (b->err.empty() && b->val >= 0) f.push_back({L"\uE83F", fmt(L"%d %%", b->val), L"Batería"}); num(o, L"Volumen", L"\uE767", L"Sonido"); num(m, L"Volumen", L"\uE720", L"Micrófono"); khz(o ? o : m); }
    if (f.size() > 3) f.resize(3); return f;
}
static void track(const CtlP& c, int x, int y, int w, const wstring& id) {
    RECT r = rc(x, y, w, P(40)); bool h = hit(r, id, nullptr, c) || drag == c; float f = (c->val - c->min) / (float)max(1, c->max - c->min), t = P(h ? 18 : 16), kx = x + t / 2 + f * (w - t), ty = y + (P(40) - t) / 2.f; round(gp, x, ty, w, t, t / 2, gc(pal.line)); if (c->name != L"Balance") round(gp, x, ty, kx - x + t / 2, t, t / 2, gc(pal.act)); if (c->name == L"Balance") { float m = x + w / 2.f; round(gp, min(m, kx) - t / 2, ty, fabsf(kx - m) + t, t, t / 2, gc(pal.act)); } float d = t - P(8); round(gp, kx - d / 2, ty + P(4), d, d, d / 2, gc(pal.actInk));
}
static std::map<wstring, HICON> icons; static void dropIcons() { for (auto& i : icons) if (i.second) DestroyIcon(i.second); icons.clear(); }
static void loadApps() { post([] { auto l = scanApps(); ui([l] { // conserva los controles que ya están en pantalla
    if (drag) return; vector<ItemP> r; wstring now, was; for (auto& n : l) { ItemP k = n; for (auto& o : apps) if (o->id == n->id && o->note == n->note) { k = o; for (int j = 0; j < 2; j++) { auto a = o->ctls[j], b = n->ctls[j]; a->text = b->text; if (!a->pend && GetTickCount64() - a->at > 1500) a->val = b->val; } } r.push_back(k); }
    static wstring last; for (auto& i : r) now += i->id + i->ctls[0]->text + fmt(L"%d %d|", i->ctls[0]->val, i->ctls[1]->val); apps = r; if (now != last) { last = now; inv(); } }); }); }
static int volRow(int L, int CW, int y, const wstring& id, const wstring& name, const wstring& sub, const CtlP& v, const CtlP& m, std::function<void(RECT)> pic) {
    bool wide = CW >= P(620), off = m && m->val; int nw = wide ? P(270) : CW - P(120), x = L + P(62); pic(rc(L, y + P(14), P(44), P(44))); text(rc(x, y + P(14), nw - P(62), P(24)), name, 16, 600, pal.ink); text(rc(x, y + P(37), nw - P(62), P(20)), off ? wstring(L"En silencio") : sub, 14, 400, off ? pal.warn : pal.mut);
    int bx = L + CW - P(44); if (m) { RECT b = rc(bx, y + P(14), P(44), P(44)); wstring d = name + (off ? L": sonido activado" : L": en silencio"); bool h = hit(b, L"vm" + id, [m, d] { change({{m, !m->val}}, d); }); box(b, P(22), off ? pal.ink : h ? pal.line : pal.bg); if (!off) edge(b, P(22), pal.line); icon(b, off ? L"\uE74F" : L"\uE767", 18, off ? pal.bg : pal.ink); }
    text(rc(bx - P(66), y + P(14), P(56), P(44)), fmt(L"%d %%", v->val), 16, 600, off ? pal.mut : pal.ink, DT_RIGHT | DT_VCENTER); if (wide) track(v, L + nw, y + P(16), CW - nw - P(126), L"vs" + id); else track(v, L, y + P(60), CW, L"vs" + id); y += P(wide ? 72 : 108); box(rc(L, y, CW, 1), 0, pal.line); return y;
}
static int mixer(int L, int CW, int y) {
    int w = min(CW, P(920)); L += (CW - w) / 2; if (auto o = current(G::Out)) { const Prod* q = nullptr; for (auto& p : prods) for (auto& i : p.items) if (i == o) q = &p; y = volRow(L, w, y, L"all", L"Volumen general", shortName(o), o->get(L"Volumen"), o->get(L"Silenciado"), [q](RECT r) { if (q) tile(*q, r); }); }
    if (apps.empty()) { text(rc(L, y + P(24), w, P(24)), L"Ninguna app está usando el sonido", 16, 600, pal.ink, DT_CENTER); text(rc(L, y + P(50), w, P(22)), L"Reproduce algo y aparecerá aquí.", 15, 400, pal.mut, DT_CENTER); return y + P(90); }
    for (auto& i : apps) y = volRow(L, w, y, i->id, i->name, i->ctls[0]->err.empty() ? i->ctls[0]->text : i->ctls[0]->err, i->ctls[0], i->ctls[1], [i](RECT r) {
        auto k = icons.find(i->id); if (k == icons.end()) { HICON h = 0; UINT u; if (i->id != i->name) PrivateExtractIconsW(i->id.c_str(), 0, P(40), P(40), &h, &u, 1, 0); k = icons.emplace(i->id, h).first; }
        if (k->second) { gp->Flush(gx::FlushIntentionSync); DrawIconEx(dc, r.left + P(2), r.top + P(2), k->second, P(40), P(40), 0, 0, DI_NORMAL); } else icon(r, L"\uE7F4", 24, pal.ink); });
    text(rc(L, y + P(14), w, P(22)), L"Windows recuerda el volumen de cada app. Silenciar una no afecta a las demás.", 14, 400, pal.mut, DT_CENTER); return y + P(50);
}
static wstring factText(const Prod& p) { auto f = facts(p); if (f.empty() || f[0].value == L"Sin leer") return subtitle(p); wstring v; for (auto& q : f) v += (v.empty() ? L"" : L"  ·  ") + (q.value.find_first_not_of(L"-0123456789") == wstring::npos ? q.name + L" " : L"") + q.value; return v; }
static void factRow(const Prod& p, int cx, int y) {   // un solo dato: el principal, o lo que necesita tu atención
    auto f = facts(p); bool hot = false; auto mu = ctl(p.get(p.key == micKey ? G::Mic : G::Out), L"Silenciado"); wstring one; for (auto& x : fixes()) if (x.key == p.key) { one = L"Mejora lista"; hot = true; }
    if (p.key == micKey && (deaf() || vstate == L"low" || vstate == L"hot" || vstate == L"none")) { wstring h; words(one, h); hot = true; } else if (mu && mu->val && !p.get(G::Cam) && !p.get(G::Screen)) { one = L"En silencio"; hot = true; }
    if (auto g = ctl(p.get(G::Gpu), L"Temperatura")) if (g->val >= 75) { one = fmt(L"Muy caliente, %d °C", g->val); hot = true; } if (auto b = ctl(p.get(G::Mouse), L"Batería")) if (b->err.empty() && b->val <= 20) { one = fmt(L"Batería baja, %d %%", b->val); hot = true; }
    if (one.empty()) one = f.empty() || p.get(G::Keyboard) || (p.get(G::Mouse) && f[0].name == L"Conexión") || f[0].value == L"Sin leer" ? p.get(G::Mouse) && p.get(G::Mouse)->get(L"Receptor") ? L"En reposo" : subtitle(p) : p.get(G::Cam) ? subtitle(p) : f[0].value; text(rc(cx - P(100), y, P(200), P(22)), one, 14, hot ? 600 : 400, hot ? pal.warn : pal.mut, DT_CENTER | DT_VCENTER);
}
static RECT stand(const Prod& p, int cx, int base, int oh, int w) { float h = oh / p.h; return rc(cx - w / 2, base - h * .93f, w, h); }   // de pie sobre una línea
static void desk(int L, int CW, int y) {             // un protagonista, tu voz; el resto, en una fila con la misma línea de suelo
    vector<const Prod*> d; const Prod* yt = 0; for (auto& p : prods) if (p.key == micKey) yt = &p; else if (p.pic() || !(p.items.size() == 1 && p.items[0]->group == G::Out && !p.items[0]->get(L"Principal")->val)) d.push_back(&p);
    int n = d.size(), cols = min(max(1, n), max(4, (int)(CW / P(170)))), rows = (n + cols - 1) / cols, cell = P(166), oh = max(P(240), min(P(460), H - y - scrollY - rows * cell - P(112))), cx = L + CW / 2, w = min(CW, (int)(oh * 1.75f));
    if (yt) { bool h = hit(rc(cx - w / 2, y, w, oh + P(80)), L"cardyeti", [] { go(micKey); }); drawStage(stand(*yt, cx, y + oh, oh, w), true, false, true); wstring t, q; words(t, q); auto v = ctl(mainMic(), L"Volumen"); text(rc(L, y + oh + P(12), CW, P(34)), t, 24, 600, pal.ink, DT_CENTER | DT_VCENTER); text(rc(L, y + oh + P(46), CW, P(22)), v ? yt->name + fmt(L"  ·  %d %%", v->val) : yt->name, 15, 400, h ? pal.ink : pal.mut, DT_CENTER | DT_VCENTER); }
    y += oh + P(96); int cw = min(CW / cols, P(230));
    for (int i = 0; i < n; i++) { auto p = d[i]; int row = i / cols, k = min(cols, n - row * cols), x = cx - k * cw / 2 + (i % cols) * cw, t = y + row * cell; wstring id = p->key; if (hit(rc(x, t, cw, cell - P(8)), L"card" + id, [id] { go(id); })) box(rc(x + P(4), t, cw - P(8), cell - P(8)), P(20), pal.soft);
        int mid = x + cw / 2; if (p->pic()) { bool flat = p->get(G::Keyboard) || p->get(G::Gpu); tile(*p, stand(*p, mid, t + P(92), flat ? P(68) : P(78), cw - P(30))); } else icon(rc(x, t + P(20), cw, P(70)), p->icon.c_str(), 40, pal.mut);
        wstring nm = p->name; size_t sp = nm.find(L' '); if (measure(nm, 15, 600).cx > cw - P(16) && sp != wstring::npos) nm = nm.substr(sp + 1); text(rc(x + P(8), t + P(104), cw - P(16), P(22)), nm, 15, 600, pal.ink, DT_CENTER); factRow(*p, mid, t + P(126)); }
    contentH = y + rows * cell;
}
static void home(int L, int CW, int y) {
    y += P(16); int x = L; for (auto n : {L"Todos", L"Volumen"}) { wstring c = n, t = c == L"Todos" ? L"Tu equipo" : L"Volumen"; bool on = (cat == L"Volumen") == (c == L"Volumen"); int z = measure(t, 19, 600).cx; bool h = hit(rc(x - P(6), y, z + P(12), P(44)), L"cat" + c, [c] { cat = c; scrollY = 0; route(); if (c == L"Volumen") loadApps(); }); text(rc(x, y, z + P(4), P(34)), t, 19, 600, on || h ? pal.ink : pal.mut, DT_VCENTER); if (on) round(gp, x, y + P(36), P(26), P(6), P(3), gc(pal.hot)); x += z + P(26); }
    y += P(56); if (cat == L"Volumen") { contentH = mixer(L, CW, y); return; }
    if (scanning && items.empty()) { text(rc(L, y + P(200), CW, P(30)), L"Buscando tus aparatos…", 18, 600, pal.ink, DT_CENTER); contentH = 0; return; }
    if (CW >= P(780)) { desk(L, CW, y); return; }
    for (auto& p : prods) { wstring k = p.key; if (k == micKey) { RECT r = rc(L, y, CW, P(270)); hit(rc(L, y, CW, P(320)), L"card" + k, [k] { go(k); }); drawStage(r, true, false, true); text(rc(L, y + P(262), CW, P(24)), p.name, 17, 600, pal.ink, DT_CENTER); factRow(p, L + CW / 2, y + P(287)); y += P(326); continue; }   // ventana estrecha: el Yeti arriba y los demás en fila
        RECT r = rc(L - P(8), y, CW + P(16), P(80)); if (hit(r, L"card" + k, [k] { go(k); })) box(r, P(18), pal.soft); tile(p, rc(L, y + P(8), P(72), P(64))); wstring v = factText(p); text(rc(L + P(90), y + P(17), CW - P(120), P(24)), p.name, 16, 600, pal.ink); text(rc(L + P(90), y + P(41), CW - P(120), P(22)), v, 14, 400, pal.mut); icon(rc(L + CW - P(24), y, P(20), P(80)), L"\uE76C", 13, pal.mut); y += P(82); }
    contentH = y;
}
static int ctlRow(const CtlP& c, int x, int y, int w, G g);
static int earOff(int x, int y, int w, const wchar_t* t) { icon(rc(x, y + P(4), P(28), P(28)), L"\uE7F6", 22, pal.ink); text(rc(x + P(42), y + P(4), w - P(42), P(28)), L"Sácalos del estuche", 18, 600, pal.ink, DT_VCENTER); y += P(42); return y + text(rc(x, y, w, P(90)), t, 15, 400, pal.mut, DT_WORDBREAK) + P(12); }
static bool earHere(const ItemP& i) { auto e = ctl(i, L"Estado"); return e && e->err.empty() && e->val; }
static int noiseCard(const ItemP& i, int x, int y, int w) {
    if (!earHere(i)) return earOff(x, y, w, L"Al encenderse aparecerán aquí la batería, la cancelación de ruido y el modo ambiente."); auto m = i->get(L"Ruido exterior"), a = i->get(L"Cancelación adaptable"), f = i->get(L"Fuerza"); y = ctlRow(m, x, y, w, G::Ear);
    static const wchar_t* T[] = {L"Oyes solo el aislamiento de las almohadillas. Es lo que menos batería gasta.", L"Borra los ruidos constantes, como ventiladores, motores o tráfico.", L"Deja pasar lo que ocurre a tu alrededor sin quitártelos."}; y += text(rc(x, y, w, P(60)), T[max(0, min(2, m->val))], 15, 400, pal.mut, DT_WORDBREAK) + P(16);
    if (m->val == 1) { y = ctlRow(a, x, y, w, G::Ear); if (!a->val) y = ctlRow(f, x, y, w, G::Ear); } return y;
}
static int colorRow(int x, int y, int w, const wstring& tag, const CtlP& c, int hue, int sat, bool plain, bool bar, std::function<void(int, int)> pick) {   // colores listos y barra de tono
    text(rc(x, y, w, P(26)), L"Color", 16, 600, pal.ink); y += P(36); static const int C[][2] = {{345, 100}, {18, 100}, {45, 100}, {130, 100}, {185, 100}, {222, 100}, {275, 100}, {0, 0}}; int d = P(36), g = min(P(16), (w - 8 * d) / 7); 
    for (int k = 0; k < 8; k++) { int h = C[k][0], s = C[k][1]; RECT r = rc(x + P(3) + k * (d + g), y, d, d); hit(r, tag + fmt(L"c%d", k), [h, s, pick] { pick(h, s); }); box(r, d / 2, hsv(h, s / 100.f, 1)); if (!s) edge(r, d / 2, pal.line); if (plain && sat == s && (!s || hue == h)) { RECT q = r; InflateRect(&q, P(4), P(4)); edge(q, d / 2 + P(4), pal.ink, 2 * S); } } y += d + P(14); if (!bar) return y;
    { RECT r = rc(x, y, w, P(40)); bool h = hit(r, tag + L"ztono", nullptr, c) || drag == c; int t = P(16), ty = y + P(12); gp->Flush(gx::FlushIntentionSync); for (int k = 0; k < w; k++) { int e = min(k, w - 1 - k), in = e >= t / 2 ? 0 : t / 2 - (int)sqrtf(t * t / 4.f - (t / 2.f - e) * (t / 2.f - e)); gx::SolidBrush b(gc(hsv(359.f * max(0, min(w - t, k - t / 2)) / (w - t), 1, 1))); gp->FillRectangle(&b, x + k, ty + in, 1, t - 2 * in); }
        float kx = x + P(14) + c->val / 359.f * (w - P(28)); int z = P(h ? 30 : 28); round(gp, kx - z / 2.f, y + P(20) - z / 2.f, z, z, z / 2.f, gc(0xFFFFFF)); round(gp, kx - z / 2.f, y + P(20) - z / 2.f, z, z, z / 2.f, gc(0xB0B0B0), true, S); round(gp, kx - z / 2.f + P(5), y + P(20) - z / 2.f + P(5), z - P(10), z - P(10), z / 2.f - P(5), gc(hsv(c->val, sat / 100.f, 1))); } y += P(50); return y;
}
static int lightCard(const ItemP& i, int x, int y, int w) {
    if (!earHere(i)) return earOff(x, y, w, L"La luz está en los propios audífonos, y solo se puede cambiar cuando están encendidos."); static const wchar_t* N[] = {L"Apagada", L"Fija", L"Respirar", L"Destello", L"Arcoíris"}; text(rc(x, y, w, P(26)), L"Efecto", 16, 600, pal.ink); y += P(34);
    int cx = x; for (int k = 0; k < 5; k++) { int bw = measure(N[k], 15, 400).cx + P(34); if (cx + bw > x + w) cx = x, y += P(52); button(cx, y, N[k], fmt(L"lz%d", k), [k] { lzFx = k; lzArm(); }, lzFx == k ? 2 : 0); cx += bw + P(8); } y += P(62);
    y = colorRow(x, y, w, L"l", lzCtl(0), lzHue, lzSat, lzFx > 0 && lzFx < 4, lzFx && lzFx != 4, [](int h, int s) { lzHue = h; lzSat = s; if (lzFx < 1 || lzFx == 4) lzFx = 1; lzArm(); }); if (lzFx && lzFx != 4) {
    y = ctlRow(lzCtl(1), x, y, w, G::Ear); } if (lzFx < 0) y += text(rc(x, y, w, P(60)), L"Los audífonos no dicen qué luz tienen ahora. En cuanto elijas una, Dubhub la recordará.", 14, 400, pal.mut, DT_WORDBREAK) + P(8); return y;
}
static int micLight(const ItemP& i, int x, int y, int w) {
    static const wchar_t* N[] = {L"Apagada", L"Un color", L"Dos colores"}; text(rc(x, y, w, P(26)), L"Luz", 16, 600, pal.ink); y += P(34); int cx = x; for (int k = 0; k < 3; k++) cx += button(cx, y, N[k], fmt(L"ml%d", k), [k] { ml.mode = k; mlArm(); }, ml.mode == k ? 2 : 0) + P(8); y += P(62);
    if (ml.mode == 2) { cx = x; for (int k = 0; k < 2; k++) cx += button(cx, y, k ? L"Abajo" : L"Arriba", fmt(L"mz%d", k), [k] { ml.zone = k; inv(); }, ml.zone == k ? 2 : 0) + P(8); y += P(62); }
    int z = ml.mode == 2 ? ml.zone : 0; y = colorRow(x, y, w, L"m", mlCtl(0), ml.hue[z], ml.sat[z], ml.mode > 0, ml.mode != 0, [z](int h, int s) { ml.hue[z] = h; ml.sat[z] = s; if (ml.mode < 1) ml.mode = 1; mlArm(); }); if (ml.mode) y = ctlRow(mlCtl(1), x, y, w, G::Ear); auto c = i->get(L"Luz del micrófono");
    if (!c->err.empty()) y += text(rc(x, y, w, P(60)), c->err, 15, 600, pal.warn, DT_WORDBREAK) + P(8); return y + text(rc(x, y, w, P(90)), L"Se guarda en el micrófono: sigue igual aunque cierres Dubhub. Si usas HyperX NGENUITY, ciérrala para que no la cambie.", 14, 400, pal.mut, DT_WORDBREAK) + P(8);
}
static void setTemp(const ItemP& i, int v);
static wstring rangeText(const CtlP& c) { if (c->unit == L" mm") return fmt(c->val % 10 ? L"%d,%02d mm" : L"%d,%d mm", c->val / 100, c->val % 10 ? c->val % 100 : c->val % 100 / 10); return c->name != L"Balance" ? fmt(L"%d", c->val) + c->unit : !c->val ? wstring(L"Centrado") : fmt(L"%d %% %ls", abs(c->val), c->val < 0 ? L"izquierda" : L"derecha"); }
static int ctlRow(const CtlP& c, int x, int y, int w, G g) {
    if (c->kind == Kind::Info) return y; y += P(6); wstring id = fmt(L"c%p", c.get()); wstring n = c->name == L"Balance de blancos automático" ? L"Blancos automáticos" : c->name;
    if (c->kind == Kind::Range) {
        text(rc(x, y, w, P(24)), n, 16, 400, pal.ink, DT_VCENTER); text(rc(x, y, w, P(24)), c->err.empty() ? rangeText(c) : c->err, c->err.empty() ? 19 : 16, 600, c->err.empty() ? pal.ink : pal.warn, DT_RIGHT | DT_VCENTER); y += P(24); track(c, x, y, w, id); return y + P(48);
    }
    if (c->kind == Kind::Choice && n == L"Color de las luces") return colorRow(x, y, w, id, c, c->val / 1000, c->val % 1000, c->val >= 0, false, [c](int h, int s) { put(c, h * 1000 + s); }) + P(4);
    if (c->kind == Kind::Choice) {
        text(rc(x, y, w, P(24)), n, 16, 400, pal.ink, DT_VCENTER); y += P(30); int cx = x; for (size_t k = 0; k < c->opts.size(); k++) { int v = c->opts[k]; wstring t = c->names.empty() ? fmt(L"%d", v) + c->unit : c->names[k]; int bw = measure(t, 15, 400).cx + P(34); if (cx + bw > x + w) { cx = x; y += P(52); } button(cx, y, t, id + t, [c, v, n, t] { if (n == L"Temperatura") for (auto& i : items) if (i->get(L"Temperatura") == c) { setTemp(i, v); return; } if (c->val != v) change({{c, v}}, n + (c->names.empty() ? L" a " : L": ") + t); }, c->val == v ? 2 : 0); cx += bw + P(8); } y += P(56); if (n == L"Entrada") y += text(rc(x, y - P(4), w, P(60)), L"Si no hay nada conectado en la que elijas, la imagen vuelve sola en 15 segundos. Si no vuelve, usa el botón del monitor.", 14, 400, pal.mut, DT_WORDBREAK) + P(8); return y;
    }
    if (n == L"Principal") { wstring what = g == G::Mic ? L"Micrófono de Windows" : L"Salida de sonido de Windows"; text(rc(x, y, w, P(44)), what, 16, 400, pal.ink, DT_VCENTER); if (c->val) text(rc(x, y, w, P(44)), L"En uso", 16, 400, pal.mut, DT_RIGHT | DT_VCENTER); else { int bw = measure(L"Usar", 15, 400).cx + P(34); button(x + w - bw, y, L"Usar", id, [c, g] { change({{c, 1}}, g == G::Mic ? L"Micrófono cambiado" : L"Salida cambiada"); }); } return y + P(56); }
    bool h = hit(rc(x, y, w, P(44)), id, [c, n] { change({{c, !c->val}}, n + (c->val ? L": no" : L": sí")); }); text(rc(x, y, w - P(60), P(44)), n, 16, 400, pal.ink, DT_VCENTER); sw(x + w - P(48), y + P(8), c->val, h); return y + P(56);
}
static int tab;
static void startTest() { if (eng.recording() || !eng.running) return; stopWav(); result.clear(); take = std::make_shared<Take>(); recAt = GetTickCount64(); eng.record(take); }
static int eqCard(int x, int y, int w) {
    bool h = hit(rc(x, y, w, P(44)), L"eqon", [] { eqOn = !eqOn; eqSend(); save(); }); text(rc(x, y, w - P(60), P(44)), L"Ecualizador", 20, 600, pal.ink, DT_VCENTER); sw(x + w - P(48), y + P(8), eqOn, h); y += P(40);
    text(rc(x, y, w, P(22)), wstring(L"Curva del perfil ") + PROF[prof].name, 15, 400, pal.mut); y += P(32); int gh = P(92); RECT gr = rc(x, y, w, gh); box(gr, P(12), pal.soft); COLORREF ink = eqOn ? pal.hot : pal.mut;
    { box(rc(x + P(12), y + gh / 2, w - P(24), 1), 0, pal.line); Biquad b[5]; for (int i = 0; i < 5; i++) b[i].set(EQ[i], eqv[prof][i]); vector<gx::PointF> pt; for (int i = 0; i <= 80; i++) { float hz = 60 * powf(250, i / 80.f), db = 0; for (auto& q : b) db += q.db(hz); pt.push_back(gx::PointF(x + P(12) + (w - P(24)) * i / 80.f, y + gh / 2 - max(-15.f, min(15.f, db)) / 15 * (gh / 2 - P(8)))); } gx::Pen p(gc(ink), 2.5f * S); gp->DrawLines(&p, pt.data(), pt.size()); }
    y += gh + P(14); int cw = w / 5, sh = P(130);
    for (int i = 0; i < 5; i++) { auto c = eqCtl(i); int cx = x + cw * i + cw / 2; wstring id = fmt(L"eq%d", i); text(rc(cx - cw / 2, y, cw, P(22)), fmt(c->val > 0 ? L"+%d" : L"%d", c->val), 15, 600, eqOn ? pal.ink : pal.mut, DT_CENTER); RECT r = rc(cx - P(20), y + P(24), P(40), sh); hit(r, id, nullptr, c);
        float top = r.top + P(14), len = sh - P(28), ky = top + len * (12 - c->val) / 24.f, mid = top + len / 2; round(gp, cx - P(3), top, P(6), len, P(3), gc(pal.line)); round(gp, cx - P(3), min(ky, mid), P(6), fabsf(ky - mid), 0, gc(eqOn ? pal.act : pal.mut)); round(gp, cx - P(13), ky - P(13), P(26), P(26), P(13), gc(0xFFFFFF)); round(gp, cx - P(13), ky - P(13), P(26), P(26), P(13), gc(hover == id || drag == c ? 0x222222 : 0xB0B0B0), true, S * 1.2f);
        text(rc(cx - cw / 2, y + sh + P(28), cw, P(20)), EQ[i].name, 14, 600, pal.ink, DT_CENTER); text(rc(cx - cw / 2, y + sh + P(47), cw, P(18)), EQ[i].hz < 1000 ? fmt(L"%.0f Hz", EQ[i].hz) : fmt(L"%g kHz", EQ[i].hz / 1000), 13, 400, pal.mut, DT_CENTER); }
    y += sh + P(78); bool rec = eng.recording(), ok = !micId.empty() && !muted(); wstring t = rec ? fmt(L"Habla… %d", max(1, 5 - (int)((GetTickCount64() - recAt) / 1000))) : wstring(L"Ajustar a mi voz"); int bw = button(x, y, t, L"eqauto", [ok] { if (!ok) { say(L"Activa tu micrófono para ajustar el ecualizador"); return; } eqAfter = true; startTest(); }, rec ? 2 : 1); button(x + bw + P(18), y, L"Restablecer", L"eqdef", [] { eqSet(EQDEF[prof], L"Curva de partida"); }, 3); y += P(58);
    wstring n = filt ? L"Discord, OBS y las demás apps ya reciben esta voz al elegir tu micrófono." : cableId.empty() ? L"Por ahora solo se oye con «Escucharme» y en la prueba de voz. Para que Discord u OBS reciban esta voz activa «Mejorar mi voz en todas las apps» en Ajustes, Voz." : useCable ? L"En Discord u OBS, elige CABLE Output como micrófono." : L"Pulsa «Enviar a CABLE» para que Discord u OBS reciban esta voz."; return y + text(rc(x, y, w, P(90)), n, 14, 400, pal.mut, DT_WORDBREAK) + P(8);
}
static int schedCard(int x, int y, int w) {
    bool h = hit(rc(x, y, w, P(44)), L"sched", [] { setSched(!sched); }); text(rc(x, y, w - P(60), P(44)), L"Horario", 20, 600, pal.ink, DT_VCENTER); sw(x + w - P(48), y + P(8), sched, h); y += P(44); int n = schedNow();
    wstring t = sched ? wstring(L"Ahora ") + (n ? L"de noche" : L"de día") + L". Cambia a las " + hhmm(schedAt[!n]) + L"." : wstring(L"El brillo cambia solo, poco a poco, de día y de noche."); y += text(rc(x, y, w, P(60)), t, 15, 400, pal.mut, DT_WORDBREAK) + P(12); if (!sched) return y;
    for (int i = 0; i < 2; i++) {
        y += P(10); icon(rc(x, y, P(24), P(40)), i ? L"\uE708" : L"\uE706", 18, pal.ink); text(rc(x + P(34), y, w - P(200), P(40)), DAY[i], 16, 600, pal.ink, DT_VCENTER);
        for (int k = 0; k < 2; k++) { RECT b = rc(x + w - (k ? P(40) : P(156)), y, P(40), P(40)); bool hh = hit(b, fmt(L"at%d%d", i, k), [i, k] { schedMove(i, k ? 30 : -30); }); if (hh) box(b, P(20), pal.soft); edge(b, P(20), pal.line); icon(b, k ? L"\uE710" : L"\uE738", 13, pal.ink); }
        text(rc(x + w - P(116), y, P(76), P(40)), hhmm(schedAt[i]), 16, 600, pal.ink, DT_CENTER | DT_VCENTER); y += P(48);
        track(schedLv(i), x, y, w - P(64), fmt(L"lv%d", i)); text(rc(x + w - P(60), y, P(60), P(40)), fmt(L"%d %%", schedLv(i)->val), 16, 400, pal.mut, DT_RIGHT | DT_VCENTER); y += P(50);
    }
    return y;
}
static Depth depth; static RECT stageK, stageB;
static int say2(int x, int y, int w, const wchar_t* t) { y -= P(12); return y + text(rc(x, y, w - P(60), P(60)), t, 14, 400, pal.mut, DT_WORDBREAK) + P(14); }   // qué hace un ajuste, bajo su interruptor
// ---------- Tecla y gatillo ----------
// La tecla baja y, a la misma altura, una gráfica cuenta su recorrido; la franja de abajo es lo que recibe el juego.
// Al entrar y al cambiar un ajuste se enseña una demostración. Si pulsas de verdad, manda tu tecla. En reposo no se dibuja nada.
struct Trig { enum { N = 96 }; float d[N] = {}; bool on[N] = {}; int at = 0, demo = -1, quiet = 0; unsigned sig = 0; bool run = false, down = false, rt = false; float peak = 0, valley = 0, next = -1; }; static Trig tr;
static ItemP theKeys() { auto p = prod(page); auto k = p ? p->get(G::Keyboard) : ItemP(); return k && k->get(L"Punto de activación") ? k : ItemP(); }
static void trFeed(float d) {                      // mismo modelo que usa Hubless (MIT) para los Wooting
    auto k = theKeys(); if (!k) return; auto v = [&](const wchar_t* n) { return k->get(n)->val / 100.f; }; float act = v(L"Punto de activación"), pr = v(L"Sensibilidad al pulsar"), re = v(L"Sensibilidad al soltar"); bool rapid = k->get(L"Rapid Trigger")->val, all = k->get(L"En todo el recorrido")->val; tr.next = -1;
    if (!rapid) tr.down = d >= act, tr.rt = false; else if (d < .05f) tr.down = tr.rt = false; else if (tr.rt && !all && d < act) tr.down = tr.rt = false;
    else if (tr.down) { tr.peak = max(tr.peak, d); if (d <= tr.peak - re) tr.down = false, tr.valley = d; } else { tr.valley = tr.rt ? min(tr.valley, d) : d; if (tr.rt ? d >= tr.valley + pr : d >= act) tr.down = tr.rt = true, tr.peak = d; }
    if (rapid && tr.rt) tr.next = tr.down ? tr.peak - re : tr.valley + pr; tr.d[tr.at] = d; tr.on[tr.at] = tr.down; tr.at = (tr.at + 1) % Trig::N;
}
static float trPath(float t) {
    auto k = theKeys(); if (!k) return 0; float act = k->get(L"Punto de activación")->val / 100.f, re = k->get(L"Rapid Trigger")->val ? k->get(L"Sensibilidad al soltar")->val / 100.f : .3f, deep = max(act, min(3.9f, max(act + 1.3f, 3.2f))), part = k->get(L"En todo el recorrido")->val ? max(.3f, min(act - .3f, deep - re - .3f)) : max(min(deep, act + .1f), deep - max(1.f, re + .3f));
    const float K[][2] = {{0, 0}, {.08f, 0}, {.18f, deep}, {.28f, deep}, {.36f, part}, {.42f, part}, {.5f, deep}, {.57f, deep}, {.65f, part}, {.71f, part}, {.79f, deep}, {.85f, deep}, {.94f, 0}, {1.01f, 0}};
    for (int i = 1; i < 14; i++) if (t < K[i][0]) { float f = (t - K[i - 1][0]) / (K[i][0] - K[i - 1][0]); f = f * f * (3 - 2 * f); return K[i - 1][1] + f * (K[i][1] - K[i - 1][1]); } return 0;
}
static void trGo(bool demo) { if (demo) tr.demo = 0; tr.quiet = 0; if (!tr.run && win && !shot) { tr.run = true; SetTimer(win, T_TRAZO, 33, 0); } }
static void trTick() {
    if (!seen() || tab || !theKeys()) { KillTimer(win, T_TRAZO); tr.run = false; tr.demo = -1; return; } int live = max((int)depth.top.exchange(0), (int)depth.now); float d = 0;
    if (live) tr.demo = -1, tr.quiet = 0, d = live * 4 / 255.f; else if (tr.demo >= 0) { d = trPath(tr.demo % Trig::N / (float)Trig::N); if (++tr.demo >= 2 * Trig::N) tr.demo = -1, tr.quiet = Trig::N; } else tr.quiet++;
    trFeed(d); if (!pop && !IsRectEmpty(&stageK)) part(stageK); if (tr.demo < 0 && tr.quiet >= Trig::N) { KillTimer(win, T_TRAZO); tr.run = false; }
}
#ifdef PRUEBA
static void trDemo() { auto was = page; page = L"teclado"; for (int i = 0; i < 2 * Trig::N - 26; i++) trFeed(trPath(i % Trig::N / (float)Trig::N)); page = was; }
#endif
static void drawTrig(RECT r) {
    auto k = theKeys(); if (!k) return; box(r, P(18), pal.soft); int w = r.right - r.left; float top = r.top + P(30), span = P(84), d = tr.d[(tr.at + Trig::N - 1) % Trig::N]; int act = k->get(L"Punto de activación")->val; auto Y = [&](float mm) { return top + mm / 4 * span; };
    float cx = r.left + P(116), cy = Y(d), plate = Y(4) + P(30); int gx0 = r.left + P(206), gx1 = r.right - P(20), foot = r.top + P(148);
    // tecla de perfil: tapa, vástago y base
    round(gp, cx - P(11), cy + P(20), P(22), plate + P(8) - cy - P(20), P(4), gc(theme ? 0x6A6A6A : 0x9A9A9A)); round(gp, cx - P(54), plate, P(108), P(12), P(5), gc(theme ? 0x4A4A4A : 0xC9C9C9));
    { gx::PointF q[] = {{cx - P(34), cy}, {cx + P(34), cy}, {cx + P(45), cy + P(30)}, {cx - P(45), cy + P(30)}}; gx::Color c = gc(tr.down ? pal.hot : pal.ink); gx::SolidBrush b(c); gx::Pen e(c, P(8)); e.SetLineJoin(gx::LineJoinRound); gx::PointF z[] = {{q[0].X + P(4), cy + P(4)}, {q[1].X - P(4), cy + P(4)}, {q[2].X - P(4), q[2].Y - P(4)}, {q[3].X + P(4), q[3].Y - P(4)}}; gp->FillPolygon(&b, z, 4); gp->DrawPolygon(&e, z, 4); }
    // la línea de activación cruza la tecla y la gráfica: cuando la tapa la toca, cuenta
    { gx::Pen p(gc(pal.ink), max(1.f, 1.5f * S)); p.SetDashStyle(gx::DashStyleDash); gp->DrawLine(&p, (float)r.left + P(16), Y(act / 100.f), (float)gx1, Y(act / 100.f)); text(rc(r.left + P(16), (int)Y(act / 100.f) - P(20), P(54), P(18)), fmt(act % 10 ? L"%d,%02d" : L"%d,%d", act / 100, act % 10 ? act % 100 : act % 100 / 10), 13, 600, pal.ink, DT_VCENTER); }
    if (tr.next > 0 && d > .05f) { gx::Pen p(gc(pal.hot), 2 * S); gp->DrawLine(&p, cx + P(54), Y(min(4.f, tr.next)), cx + P(76), Y(min(4.f, tr.next))); }   // dónde ocurre el siguiente cambio
    int n = 0; float dx = (gx1 - gx0) / (float)(Trig::N - 1); for (int i = 0; i < Trig::N; i++) { int a = (tr.at + i) % Trig::N, b = (a + Trig::N - 1) % Trig::N; if (tr.on[a] && (!i || !tr.on[b])) n++; }
    for (int pass = 0; pass < 2; pass++) { gx::Pen p(gc(pass ? pal.hot : pal.mut), 2.5f * S); p.SetLineJoin(gx::LineJoinRound); p.SetStartCap(gx::LineCapRound); p.SetEndCap(gx::LineCapRound); vector<gx::PointF> l; auto out = [&] { if (l.size() > 1) gp->DrawLines(&p, l.data(), l.size()); l.clear(); }; for (int i = 0; i < Trig::N; i++) { int a = (tr.at + i) % Trig::N; gx::PointF q(gx0 + i * dx, Y(tr.d[a])); if (tr.on[a] == !!pass) l.push_back(q); else { if (!l.empty()) l.push_back(q); out(); } } out(); }
    round(gp, gx0, foot, gx1 - gx0, P(8), P(4), gc(theme ? 0x3A3A3A : 0xDCDCDC)); for (int i = 0; i < Trig::N;) { if (!tr.on[(tr.at + i) % Trig::N]) { i++; continue; } int e = i; while (e < Trig::N && tr.on[(tr.at + e) % Trig::N]) e++; round(gp, gx0 + i * dx, foot, max((float)P(6), (e - i) * dx), P(8), P(4), gc(pal.hot)); i = e; }
    text(rc(gx0, r.top + P(6), P(160), P(20)), tr.down ? L"Pulsada" : L"Suelta", 14, 600, tr.down ? pal.hot : pal.mut, DT_VCENTER); text(rc(gx1 - P(170), r.top + P(6), P(170), P(20)), n == 1 ? wstring(L"Cuenta 1 vez") : n ? fmt(L"Cuenta %d veces", n) : w > P(420) ? wstring(L"Pulsa una tecla") : wstring(), 14, 600, n ? pal.ink : pal.mut, DT_RIGHT | DT_VCENTER);
}
static int keysCard(const ItemP& i, int x, int y, int w) {
    if (auto c = i->get(L"Perfil")) if (c->opts.size() > 1) y = ctlRow(c, x, y, w, G::Keyboard); auto a = i->get(L"Punto de activación"), r = i->get(L"Rapid Trigger"); y = ctlRow(a, x, y, w, G::Keyboard); y -= P(6);
    unsigned g = 1; for (auto n : {L"Perfil", L"Punto de activación", L"Rapid Trigger", L"Sensibilidad al pulsar", L"Sensibilidad al soltar", L"En todo el recorrido"}) g = g * 401 + i->get(n)->val; if (g != tr.sig) { tr.sig = g; trGo(true); }
    stageK = rc(x, y, w, P(168)); drawTrig(stageK); y += P(180);
    y = ctlRow(r, x, y, w, G::Keyboard); y = say2(x, y, w, r->val ? L"La tecla se suelta en cuanto subes el dedo y vuelve a contar en cuanto bajas." : L"La tecla se suelta al volver a pasar por el punto de activación.");
    if (r->val) { bool two = w >= P(440); int g = P(28), cw = two ? (w - g) / 2 : w; int e = ctlRow(i->get(L"Sensibilidad al pulsar"), x, y, cw, G::Keyboard); y = ctlRow(i->get(L"Sensibilidad al soltar"), two ? x + cw + g : x, two ? y : e, cw, G::Keyboard); y = ctlRow(i->get(L"En todo el recorrido"), x, y, w, G::Keyboard); }
    return y;
}
// ---------- Luz a medida ----------
struct Cap { int row, col; float x, y, w, h; wchar_t t; };
static const vector<Cap>& caps() {                 // teclado completo, en anchos de tecla
    static vector<Cap> v; if (!v.empty()) return v; auto add = [](int r, float x, int c0, int n, const wchar_t* t = L"", float w = 1, float h = 1) { for (int i = 0; i < n; i++) { v.push_back({r, c0 + i, x, r ? r + .25f : 0, w, h, i < (int)wcslen(t) ? t[i] : L' '}); x += w; } };
    add(0, 0, 0, 1); add(0, 2, 2, 4); add(0, 6.5f, 6, 4); add(0, 11, 10, 4); add(0, 15.25f, 14, 3); add(0, 18.5f, 17, 4);
    add(1, 0, 0, 13, L" 1234567890"); add(1, 13, 13, 1, L"", 2); add(1, 15.25f, 14, 3); add(1, 18.5f, 17, 4);
    add(2, 0, 0, 1, L"", 1.5f); add(2, 1.5f, 1, 12, L"QWERTYUIOP"); add(2, 13.5f, 13, 1, L"", 1.5f); add(2, 15.25f, 14, 3); add(2, 18.5f, 17, 3, L"789"); add(2, 21.5f, 20, 1, L"", 1, 2);
    add(3, 0, 0, 1, L"", 1.75f); add(3, 1.75f, 1, 11, L"ASDFGHJKL"); add(3, 12.75f, 13, 1, L"", 2.25f); add(3, 18.5f, 17, 3, L"456");
    add(4, 0, 0, 1, L"", 2.25f); add(4, 2.25f, 2, 10, L"ZXCVBNM"); add(4, 12.25f, 13, 1, L"", 2.75f); add(4, 16.25f, 15, 1, L"\u2191"); add(4, 18.5f, 17, 3, L"123"); add(4, 21.5f, 20, 1, L"", 1, 2);
    add(5, 0, 0, 3, L"", 1.25f); add(5, 3.75f, 6, 1, L"", 6.25f); add(5, 10, 10, 4, L"", 1.25f); add(5, 15.25f, 14, 3, L"\u2190\u2193\u2192"); add(5, 18.5f, 18, 1, L"0", 2); add(5, 20.5f, 19, 1); return v;
}
static int mix(int a, int b, float f) { int o = 0; for (int s = 0; s < 24; s += 8) o |= (int)((a >> s & 255) * (1 - f) + (b >> s & 255) * f) << s; return o; }
static int capColor(const ItemP& i, const Cap& c) { int fx = i->get(L"Efecto")->val; if (fx >= 14) return mix(i->get(L"Color A")->val & 0xFFFFFF, i->get(L"Color B")->val & 0xFFFFFF, c.x / i->cells->wide); return i->cells->px[c.row * 21 + c.col]; }
static unsigned kbHash(const ItemP& i) { unsigned h = 7; std::lock_guard<std::mutex> l(i->cells->m); for (auto& c : caps()) h = h * 31 + capColor(i, c); return h; }
static void kbTint(BYTE* px, int w, int h, gx::RectF q, int iw, const ItemP& i) {   // la foto se ilumina como tu teclado
    static BYTE map[25][90]; static bool ok; auto& cs = caps(); if (!ok) { ok = true; for (int r = 0; r < 25; r++) for (int c = 0; c < 90; c++) { float best = 1e9f, x = c / 4.f + .12f, y = r / 4.f + .12f; for (size_t k = 0; k < cs.size(); k++) { float dx = max(max(cs[k].x - x, x - cs[k].x - cs[k].w), 0.f), dy = max(max(cs[k].y - y, y - cs[k].y - cs[k].h), 0.f), z = dx * dx + dy * dy; if (z < best) best = z, map[r][c] = k; } } }
    int col[128]; { std::lock_guard<std::mutex> l(i->cells->m); for (size_t k = 0; k < cs.size(); k++) col[k] = capColor(i, cs[k]); } float z = q.Width / iw, x0 = q.X + 26 * z + (q.Width - 52 * z) * .018f, xw = (q.Width - 52 * z) * .964f, y0 = q.Y + 26 * z, yh = (q.Height - 52 * z) * .82f;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { BYTE* p = px + 4 * (y * w + x); int mx = max(p[0], max(p[1], p[2])), mn = min(p[0], min(p[1], p[2])); if (mx - mn < 26) continue; int c = col[map[max(0, min(24, (int)((y - y0) / yh * 25)))][max(0, min(89, (int)((x - x0) / xw * 90)))]]; p[2] = (c >> 16 & 255) * mx / 255; p[1] = (c >> 8 & 255) * mx / 255; p[0] = (c & 255) * mx / 255; }
}
static int kcHue = 345, kcSat = 100, kcSlot, kcSeq, kcFx; static vector<int> kcOld;
static int kcColor() { return hsv(kcHue, kcSat / 100.f, 1); }
static void kcApply() { auto k = theKeys(); if (k && k->get(L"Efecto")->val >= 14) put(k->get(kcSlot ? L"Color B" : L"Color A"), 1 << 24 | kcColor()); }   // nebulosa y espiral: el color va al efecto
static CtlP kcCtl(int n) { static CtlP c[2]; int* v = n ? &kcSat : &kcHue; if (!c[n]) { auto k = c[n] = std::make_shared<Ctl>(); k->name = n ? L"Saturación" : L"Tono"; k->unit = n ? L" %" : L"°"; k->kind = Kind::Range; k->max = n ? 100 : 359; k->write = [n](int x) { ui([n, x] { (n ? kcSat : kcHue) = x; if (!n && kcSat < 5) kcSat = 100; kcApply(); inv(); }); }; k->read = [v] { return Val{*v, L""}; }; } if (drag_() != c[n] && !c[n]->pend) c[n]->val = *v; return c[n]; }
static void kcFollow(const ItemP& k) { int c = k->get(kcSlot ? L"Color B" : L"Color A")->val & 0xFFFFFF; static int last = -1, slot = -1; if (c == last && kcSlot == slot) return; last = c; slot = kcSlot; if ((kcColor() & 0xF8FCF8) == c || drag_() == kcCtl(0) || drag_() == kcCtl(1)) return; int R = c >> 16, G = c >> 8 & 255, B = c & 255, x = max(R, max(G, B)), z = x - min(R, min(G, B)); kcSat = x ? 100 * z / x : 0; if (z) kcHue = ((int)lroundf(60.f * (x == R ? (float)(G - B) / z : x == G ? 2 + (float)(B - R) / z : 4 + (float)(R - G) / z)) + 360) % 360; }
static void kcSnap(const ItemP& k) { std::lock_guard<std::mutex> l(k->cells->m); kcOld.assign(k->cells->px, k->cells->px + 126); kcFx = k->get(L"Efecto")->val; }
static void kcSend(const ItemP& k) { auto e = k->get(L"Efecto"); if (e->val < 0 || e->val == 4 || e->val >= 14) put(e, 0); put(k->get(L"Teclas"), ++kcSeq); inv(); }   // esos efectos taparían lo pintado
static void painted(const wchar_t* what) { auto k = theKeys(); if (!k || kcOld.empty()) return; auto old = kcOld; int fx = kcFx; kcOld.clear(); say(what, [k, old, fx] { { std::lock_guard<std::mutex> l(k->cells->m); std::copy(old.begin(), old.end(), k->cells->px); } put(k->get(L"Teclas"), ++kcSeq); if (fx >= 0 && k->get(L"Efecto")->val != fx) put(k->get(L"Efecto"), fx); say(L"Deshecho"); }); }
static void fill(const wchar_t* what, std::function<int(const Cap&)> f) { auto k = theKeys(); if (!k) return; kcSnap(k); { std::lock_guard<std::mutex> l(k->cells->m); for (auto& c : caps()) { int v = f(c); if (v >= 0) k->cells->px[c.row * 21 + c.col] = v; } } kcSend(k); painted(what); }
static void brush(int x, int y) {                  // se pinta arrastrando, como con un pincel
    auto k = theKeys(); if (!k) return; if (kcOld.empty()) kcSnap(k); float u = (stageB.right - stageB.left) / k->cells->wide, cx = (x - stageB.left) / u, cy = (y - stageB.top) / u; for (auto& c : caps()) if (c.x < k->cells->wide - .1f && cx >= c.x && cx < c.x + c.w && cy >= c.y && cy < c.y + c.h) { int& q = k->cells->px[c.row * 21 + c.col]; if (q == kcColor()) return; { std::lock_guard<std::mutex> l(k->cells->m); q = kcColor(); } kcSend(k); return; }
}
static int keyLight(const ItemP& i, int x, int y, int w) {
    auto e = i->get(L"Efecto"); if (e->val < 14) { text(rc(x, y, w, P(22)), L"Elige un color y arrastra sobre las teclas para pintarlas.", 14, 400, pal.mut, DT_VCENTER); y += P(30); } bool own = e->val >= 14; if (own) kcFollow(i); float wide = i->cells->wide, u = min(w / wide, (float)P(34)); int bh = (int)(6.25f * u); stageB = rc(x, y, (int)(u * wide), bh); if (!own) hit(stageB, L"kboard", nullptr, i->get(L"Teclas"));
    { std::lock_guard<std::mutex> l(i->cells->m); for (auto& c : caps()) if (c.x < wide - .1f) { int v = capColor(i, c); float g = max(1.f, 1.5f * S), kx = x + c.x * u + g, ky = y + c.y * u + g, kw = c.w * u - 2 * g, kh = c.h * u - 2 * g; bool dark = !(v & 0xF8F8F8); round(gp, kx, ky, kw, kh, P(4), gc(dark ? pal.soft : v)); if (dark || v > 0xF0F0F0) round(gp, kx, ky, kw, kh, P(4), gc(pal.line), true); int lum = (v >> 16 & 255) * 3 + (v >> 8 & 255) * 6 + (v & 255); if (c.t != L' ') text(rc((int)kx, (int)ky, (int)kw, (int)kh), wstring(1, c.t), 11, 600, dark ? pal.mut : lum > 1300 ? 0x222222 : 0xFFFFFF, DT_CENTER | DT_VCENTER); } }
    y += bh + P(12); int cx = x; auto chip = [&](const wchar_t* t, std::function<int(const Cap&)> f) { int bw = measure(t, 15, 400).cx + P(34); if (cx + bw > x + w) cx = x, y += P(50); button(cx, y, t, wstring(L"kz") + t, [t, f] { fill(t, f); }); cx += bw + P(6); };
    if (own) { static const wchar_t* N[] = {L"Primer color", L"Segundo color"}; for (int k = 0; k < 2; k++) { int bw = measure(N[k], 15, 400).cx + P(62); button(cx, y, N[k], fmt(L"kslot%d", k), [k] { kcSlot = k; }, kcSlot == k ? 2 : 0, bw); cx += bw + P(6); } }
    else { chip(L"Todo", [](const Cap&) { return kcColor(); }); chip(L"WASD", [](const Cap& c) { return (c.row == 2 && c.col == 2) || (c.row == 3 && c.col > 0 && c.col < 4) ? kcColor() : -1; }); chip(L"Flechas", [](const Cap& c) { return (c.row == 4 && c.col == 15) || (c.row == 5 && c.col > 13 && c.col < 17) ? kcColor() : -1; }); chip(L"Números", [](const Cap& c) { return c.row == 1 && c.col && c.col < 11 ? kcColor() : -1; }); chip(L"Degradado", [wide](const Cap& c) { return (int)hsv(fmodf(kcHue + c.x / wide * 110, 360), kcSat / 100.f, 1); }); chip(L"Arcoíris", [wide](const Cap& c) { return (int)hsv(c.x / wide * 330, 1, 1); }); }
    y += P(58); static const int C[] = {345, 18, 45, 90, 130, 165, 190, 222, 275, 310, -1, -2}; int d = P(32), n = 12, g = max(P(6), min(P(18), (w - P(6) - n * d) / (n - 1))), per = min(n, max(1, (w - P(6) + g) / (d + g)));   // el último apaga las teclas
    for (int k = 0; k < (own ? n - 1 : n); k++) { int h = C[k]; RECT r = rc(x + P(3) + k % per * (d + g), y + k / per * (d + g), d, d); hit(r, fmt(L"kc%d", k), [h] { if (h == -2) { fill(L"Teclas apagadas", [](const Cap&) { return 0; }); return; } kcSat = h < 0 ? 0 : 100; if (h >= 0) kcHue = h; kcApply(); }); if (h == -2) { edge(r, d / 2, pal.line); icon(r, L"\uE711", 12, pal.mut); continue; } box(r, d / 2, h < 0 ? 0xFFFFFF : hsv(h, 1, 1)); if (h < 0) edge(r, d / 2, pal.line); if (h < 0 ? !kcSat : kcSat && h == kcHue) { InflateRect(&r, P(4), P(4)); edge(r, d / 2 + P(4), pal.ink, 2 * S); } }
    y += ((n + per - 1) / per) * (d + g) + P(2); bool two = w >= P(440); int gap = P(28), cw = two ? (w - gap) / 2 : w, q = ctlRow(kcCtl(0), x, y, cw, G::Keyboard); y = ctlRow(kcCtl(1), two ? x + cw + gap : x, two ? y : q, cw, G::Keyboard);
    y = ctlRow(e, x, y, w, G::Keyboard); if (e->val < 0) y = say2(x, y, w, L"Ahora usas un efecto creado en Wootility."); auto sp = i->get(L"Velocidad"), br = i->get(L"Brillo de las teclas"); if (e->val > 0) { q = ctlRow(sp, x, y, cw, G::Keyboard); y = ctlRow(br, two ? x + cw + gap : x, two ? y : q, cw, G::Keyboard); } else y = ctlRow(br, x, y, w, G::Keyboard);
    auto m = i->get(L"Mis luces"); button(x, y, L"Volver a mis luces de antes", L"kmine", [m] { put(m, 1); say(L"Tus luces de antes"); }); return y + P(56);
}
static bool isTyping(const CtlP& c) { for (auto n : {L"Velocidad de repetición", L"Espera antes de repetir", L"Aviso al pulsar Mayús 5 veces"}) if (c->name == n) return true; return false; }
static int typingCard(const ItemP& i, int x, int y, int w) { for (auto& c : i->ctls) if (isTyping(c)) { y = ctlRow(c, x, y, w, G::Keyboard); if (c->kind == Kind::Toggle) y = say2(x, y, w, c->val ? L"Windows interrumpe con una ventana si pulsas Mayús cinco veces seguidas. En juegos conviene apagarlo." : L"Windows ya no te interrumpe aunque pulses Mayús muchas veces."); } return y; }
static bool isPointer(const CtlP& c) { for (auto n : {L"Velocidad del puntero", L"Aceleración", L"Líneas por giro de rueda", L"Tiempo de doble clic", L"Botones para zurdos"}) if (c->name == n) return true; return false; }
static int pointerCard(const ItemP& i, int x, int y, int w) {
    for (auto& c : i->ctls) if (isPointer(c)) { y = ctlRow(c, x, y, w, G::Mouse); if (c->name == L"Aceleración") { y -= P(12); y += text(rc(x, y, w - P(60), P(60)), c->val ? L"El puntero llega más lejos cuanto más rápido mueves la mano. Para apuntar en juegos, mejor apagada." : L"El puntero sigue tu mano siempre igual. Es lo ideal para apuntar en juegos.", 14, 400, pal.mut, DT_WORDBREAK) + P(14); } }
    return y;
}
static bool isColor(const CtlP& c) { for (auto n : {L"Temperatura", L"Gamma", L"Intensidad de color", L"Tono", L"Rojo", L"Verde", L"Azul"}) if (c->name == n) return true; return false; }
static void setTemp(const ItemP& i, int v) {      // en sRGB, cambiar la temperatura pasa el monitor a Estándar: deshacer vuelve al modo, no solo al color
    auto t = i->get(L"Temperatura"), m = i->get(L"Modo de imagen"); if (t->val == v) return; int o = t->val, om = m ? m->val : 0; wstring n; for (size_t k = 0; k < t->opts.size(); k++) if (t->opts[k] == v) n = t->names[k]; put(t, v);
    say(L"Temperatura: " + n, [t, m, o, om] { if (m && m->val != om) put(m, om); else put(t, o); say(L"Deshecho"); });
}
static int colorCard(const ItemP& i, int x, int y, int w) {   // rojo, verde y azul solo cuentan con la temperatura «A medida»
    auto t = i->get(L"Temperatura"); bool mine = !t || t->val == 11; if (t) y = ctlRow(t, x, y, w, G::Screen); if (t && !mine) y += P(4);
    if (mine) if (i->get(L"Rojo") && i->get(L"Verde") && i->get(L"Azul")) { static const COLORREF K[] = {0xE5383B, 0x2FA84F, 0x2F6BFF}; int g = P(20), z = (w - 2 * g) / 3, n = 0; for (auto s : {L"Rojo", L"Verde", L"Azul"}) { auto c = i->get(s); int cx = x + n * (z + g); round(gp, cx, y + P(8), P(10), P(10), P(5), gc(K[n])); text(rc(cx + P(18), y, z - P(18), P(26)), s, 15, 400, pal.ink, DT_VCENTER); text(rc(cx, y, z, P(26)), fmt(L"%d", c->val), 15, 600, pal.ink, DT_RIGHT | DT_VCENTER); track(c, cx, y + P(24), z, fmt(L"rgb%d", n)); n++; } y += P(76); }
    auto md = i->get(L"Modo de imagen"); bool srgb = md && md->val == 12;
    for (auto s : {L"Intensidad de color", L"Tono", L"Gamma"}) if (auto c = srgb && s[0] == L'G' ? nullptr : i->get(s)) y = ctlRow(c, x, y, w, G::Screen); if (srgb) y += text(rc(x, y + P(4), w, P(60)), L"En modo sRGB la gamma es fija, y al cambiar la temperatura el monitor pasa a Estándar.", 14, 400, pal.mut, DT_WORDBREAK) + P(12); return y;
}
static int availH(int y) { return H - y - scrollY - P(28); }   // lo que queda de ventana, sin bajar
static int words3(int x, int y, int w, const vector<wstring>& n) {   // pestañas: solo palabras, con una barra del logo debajo
    tab = max(0, min((int)n.size() - 1, tab)); int cx = x, px = 19, gap = P(26), tw = 0; for (auto& t : n) tw += measure(t, 19, 600).cx + gap; if (tw - gap > w) px = 15, gap = P(14); for (int i = 0; i < (int)n.size(); i++) { int z = measure(n[i], px, 600).cx; bool h = hit(rc(cx - P(6), y, z + P(12), P(44)), fmt(L"tab%d", i), [i] { tab = i; pttPick = false; btnOpen = 0; if (btnPick) btnPick = 0, btnApply(); }); text(rc(cx, y, z + P(4), P(34)), n[i], px, 600, i == tab || h ? pal.ink : pal.mut, DT_VCENTER); if (i == tab) round(gp, cx, y + P(36), P(26), P(6), P(3), gc(pal.hot)); cx += z + gap; } return y + P(64);
}
static int picks(int x, int y, int w, const wchar_t* id, const wchar_t* const* name, int now, std::function<void(int)> f, std::function<void(int, RECT, COLORREF)> pic) {   // tres opciones que enseñan lo que hacen
    int g = P(10), z = (w - 2 * g) / 3; for (int i = 0; i < 3; i++) { RECT r = rc(x + i * (z + g), y, z, P(104)); bool on = i == now, h = hit(r, fmt(L"%ls%d", id, i), [f, i] { f(i); }); if (on || h) box(r, P(18), pal.soft); edge(r, P(18), on ? pal.ink : pal.line, (on ? 2 : 1) * S); pic(i, rc(r.left + P(14), r.top + P(14), z - P(28), P(44)), on ? pal.hot : pal.mut); text(rc(r.left, r.top + P(68), z, P(24)), name[i], 15, on ? 600 : 400, pal.ink, DT_CENTER); } return y + P(116);
}
static int micCard(int x, int y, int w) {
    text(rc(x, y, w, P(26)), L"¿Para qué hablas?", 16, 600, pal.ink); y += P(34); const wchar_t* N[] = {PROF[0].name, PROF[1].name, PROF[2].name};
    y = picks(x, y, w, L"prof", N, prof, [](int k) { result.clear(); setProf(k); }, [](int k, RECT r, COLORREF c) { Biquad b[5]; for (int i = 0; i < 5; i++) b[i].set(EQ[i], eqOn ? eqv[k][i] : 0); vector<gx::PointF> pt; float h = r.bottom - r.top; for (int i = 0; i <= 40; i++) { float hz = 60 * powf(250, i / 40.f), db = 0; for (auto& q : b) db += q.db(hz); pt.push_back(gx::PointF(r.left + (r.right - r.left) * i / 40.f, r.top + h / 2 - max(-6.f, min(6.f, db)) / 6 * h * .46f)); } gx::Pen p(gc(c), 3 * S); p.SetStartCap(gx::LineCapRound); p.SetEndCap(gx::LineCapRound); gp->DrawLines(&p, pt.data(), pt.size()); });
    y += text(rc(x, y, w, P(60)), PROF[prof].tip, 14, 400, pal.mut, DT_WORDBREAK) + P(22);
    text(rc(x, y, w, P(26)), L"Quitar ruido", 16, 600, pal.ink); y += P(34); static const wchar_t* Q[] = {L"Apagado", L"Natural", L"Máximo"}; static const wchar_t* T[] = {L"Tu voz sale con el sonido de la habitación.", L"Una red neuronal baja ventilador, teclado y calle. Tu voz conserva su tono.", L"Borra casi todo el fondo. Úsalo en sitios ruidosos y apaga Krisp en Discord."};
    y = picks(x, y, w, L"cut", Q, noiseCut, setNoise, [](int k, RECT r, COLORREF c) { static const float V[13] = {0, 0, .55f, 1, .7f, 0, 0, 0, .8f, .5f, .95f, 0, 0}, Z[13] = {.34f, .46f, 0, 0, 0, .4f, .5f, .36f, 0, 0, 0, .48f, .36f}; static const float K[3] = {1, .42f, 0}; float w = r.right - r.left, h = r.bottom - r.top, st = w / 13, bw = min(st * .6f, P(5) * 1.f); for (int i = 0; i < 13; i++) { bool v = V[i] > 0; float q = max(bw, h * (v ? V[i] : Z[i] * K[k])); if (!v && !K[k]) continue; round(gp, r.left + st * i + (st - bw) / 2, r.top + (h - q) / 2, bw, q, bw / 2, gc(v ? c : pal.mut, v ? 255 : 120)); } });   // voz con el ruido que queda
    y += text(rc(x, y, w, P(60)), T[noiseCut], 14, 400, pal.mut, DT_WORDBREAK) + P(18); return y;
}
static int skinCard(int x, int y, int w) {
    text(rc(x, y, w, P(26)), L"¿De qué color es el tuyo?", 16, 600, pal.ink); y += P(34); static const wchar_t* N[] = {L"Negro", L"Plata", L"Azul"};
    return picks(x, y, w, L"skin", N, skin, [](int i) { skin = i; save(); }, [](int k, RECT r, COLORREF) { if (auto p = prod(micKey)) { int o = skin; skin = k; InflateRect(&r, 0, P(6)); tile(*p, r); skin = o; } }) + P(8);
}
// Colores de fábrica: el aparato no dice cuál es el suyo, así que lo elige la persona. El primero es la foto normal
struct Paint { const wchar_t *base, *file, *name; int rgb; }; static const Paint PAINT[] = {
    {L"gpx2", L"gpx2", L"Negro", 0x1C1C1C}, {L"gpx2", L"gpx2-blanco", L"Blanco", 0xF1F1F1}, {L"g305", L"g305", L"Negro", 0x1C1C1C}, {L"g305", L"g305-blanco", L"Blanco", 0xF1F1F1}, {L"g305", L"g305-lila", L"Lila", 0xA9AEDB}, {L"g305", L"g305-azul", L"Azul", 0x0A6EBD}, {L"g305", L"g305-menta", L"Menta", 0x0FDCC3},
    {L"g203", L"g203", L"Negro", 0x1C1C1C}, {L"g203", L"g203-blanco", L"Blanco", 0xF1F1F1}, {L"g203", L"g203-lila", L"Lila", 0xA9AEDB}, {L"g203", L"g203-azul", L"Azul", 0x2382D0}, {L"a30", L"a30", L"Azul marino", 0x23263A}, {L"a30", L"a30-blanco", L"Blanco", 0xF1F1F1},
    {L"*", L"", L"Ninguna de estas", -1},   // gráficas, por el número del modelo: Windows dice la marca y el chip, pero no la serie
    {L"3050", L"gpu-3050-dual", L"ASUS Dual", -1}, {L"3060", L"gpu-3060-dual", L"ASUS Dual", -1}, {L"3060ti", L"gpu-3060ti-dual", L"ASUS Dual", -1}, {L"3070", L"gpu-3070-dual", L"ASUS Dual", -1}, {L"3070", L"gpu-3070-tuf", L"ASUS TUF", -1}, {L"3070ti", L"gpu-3070ti-tuf", L"ASUS TUF", -1},
    {L"3080", L"gpu-3080-tuf", L"ASUS TUF", -1}, {L"3080ti", L"gpu-3080ti-tuf", L"ASUS TUF", -1}, {L"3090", L"gpu-3090-tuf", L"ASUS TUF", -1}, {L"3090ti", L"gpu-3090ti-tuf", L"ASUS TUF", -1}, {L"4060", L"gpu-4060-dual", L"ASUS Dual", -1}, {L"4060ti", L"gpu-4060ti-dual", L"ASUS Dual", -1},
    {L"4070", L"gpu-4070-dual", L"ASUS Dual", -1}, {L"4070", L"gpu-4070-proart", L"ASUS ProArt", -1}, {L"4070s", L"gpu-4070s-dual", L"ASUS Dual", -1}, {L"4070ti", L"gpu-4070ti-tuf", L"ASUS TUF", -1}, {L"4070tis", L"gpu-4070tis-tuf", L"ASUS TUF", -1}, {L"4080", L"gpu-4080-tuf", L"ASUS TUF", -1},
    {L"4080s", L"gpu-4080s-tuf", L"ASUS TUF", -1}, {L"4090", L"gpu-4090-tuf", L"ASUS TUF", -1}, {L"4090", L"gpu-4090-strix", L"ASUS ROG Strix", -1}, {L"5050", L"gpu-5050-dual", L"ASUS Dual", -1}, {L"5060", L"gpu-5060-dual", L"ASUS Dual", -1}, {L"5060ti", L"gpu-5060ti-dual", L"ASUS Dual", -1},
    {L"5070", L"gpu-5070-prime", L"ASUS Prime", -1}, {L"5070ti", L"gpu-5070ti-tuf", L"ASUS TUF", -1}, {L"5080", L"gpu-5080-tuf", L"ASUS TUF", -1}, {L"5090", L"gpu-5090-tuf", L"ASUS TUF", -1}, {L"7600", L"gpu-7600-dual", L"ASUS Dual", -1}, {L"7700xt", L"gpu-7700xt-tuf", L"ASUS TUF", -1},
    {L"7800xt", L"gpu-7800xt-tuf", L"ASUS TUF", -1}, {L"9060xt", L"gpu-9060xt-prime", L"ASUS Prime", -1}, {L"9070xt", L"gpu-9070xt-prime", L"ASUS Prime", -1}};
static wstring gpuBrand(const ItemP& i) { auto c = i && i->group == G::Gpu ? i->get(L"Fabricante") : nullptr; return c ? c->text : L""; }
static wstring gpuModel(wstring n) {                 // "GeForce RTX 4070 Ti SUPER" es 4070tis; las de portátil no llevan tarjeta que enseñar
    for (auto& c : n) c = towlower(c); if (n.find(L"laptop") != wstring::npos || n.find(L"mobile") != wstring::npos) return L""; size_t a = n.find(L"rtx "); a = a != wstring::npos ? a + 4 : (a = n.find(L"rx ")) != wstring::npos ? a + 3 : a; if (a == wstring::npos) return L"";
    wstring r; while (a < n.size() && iswdigit(n[a])) r += n[a++]; if (r.size() != 4) return L""; std::wistringstream s(n.substr(a)); wstring w; while (s >> w) { if (w == L"ti" || w == L"xt" || w == L"xtx" || w == L"gre") r += w; else if (w == L"super") r += L's'; else if (w == L"d" || w == L"ada") return L""; } return r;
}
static vector<const Paint*> paints(const Prod& p) {
    vector<const Paint*> r; auto g = p.get(G::Gpu); if (!g) { for (auto& c : PAINT) if (c.rgb >= 0 && (p.shot == c.base || p.orig == c.base)) r.push_back(&c); return r; }
    wstring m = gpuModel(g->name); for (auto& c : PAINT) if (c.rgb < 0 && m == c.base) r.push_back(&c); if (!r.empty() && gpuBrand(g) != L"ASUS") for (auto& c : PAINT) if (*c.base == L'*') r.insert(r.begin(), &c); return r;   // de otra marca no se pone sola: solo si la eliges
}
static int paintNow(const Prod& p); static void paintSet(const wstring& key, const Paint* c);
static int paintCard(const Prod& p, int x, int y, int w) {
    auto l = paints(p); bool gpu = l[0]->rgb < 0; text(rc(x, y, w, P(26)), gpu ? gpuBrand(p.get(G::Gpu)) == L"ASUS" ? L"¿Cuál es la tuya?" : L"¿Cuál se parece a la tuya?" : L"¿De qué color es el tuyo?", 16, 600, pal.ink); y += P(40); int now = paintNow(p), z = P(44), cx = x; wstring key = p.key;
    if (gpu) { for (int i = 0; i < (int)l.size(); i++) { auto c = l[i]; int bw = measure(c->name, 15, 400).cx + P(34); if (cx + bw > x + w) cx = x, y += P(52); button(cx, y, c->name, fmt(L"pinta%d", i), [key, c] { paintSet(key, c); }, i == now ? 2 : 0); cx += bw + P(8); } return y + P(56); }
    for (int i = 0; i < (int)l.size(); i++) { auto c = l[i]; int cw = max(z, (int)measure(c->name, 14, 400).cx) + P(22); if (cx + cw > x + w) cx = x, y += P(84); RECT r = rc(cx, y, cw, P(76)); bool h = hit(r, fmt(L"pinta%d", i), [key, c] { paintSet(key, c); }); float ox = cx + (cw - z) / 2.f; round(gp, ox, y, z, z, z / 2.f, gc(c->rgb)); round(gp, ox, y, z, z, z / 2.f, gc(pal.line), true, S); if (i == now || h) round(gp, ox - 4 * S, y - 4 * S, z + 8 * S, z + 8 * S, z / 2.f + 4 * S, gc(i == now ? pal.ink : pal.line), true, 2 * S); text(rc(cx, y + z + P(8), cw, P(22)), c->name, 14, i == now ? 600 : 400, pal.ink, DT_CENTER); cx += cw; }
    return y + P(92);
}
static int headRow(const wstring& name, const Prod* now, int L, int CW, int y) {   // volver, nombre y salto directo a otro aparato
    y += P(16); RECT b = rc(L, y, P(44), P(44)); if (hit(b, L"back", [] { go(L""); })) box(b, P(22), pal.soft); edge(b, P(22), pal.line); icon(b, L"\uE76B", 14, pal.ink); text(rc(L + P(58), y, CW - P(58), P(44)), name, 26, 600, pal.ink, DT_VCENTER);
    if (now) { RECT e = rc(L + P(66) + measure(name, 26, 600).cx, y + P(4), P(36), P(36)); wstring k = now->key; if (hit(e, L"pic", [k] { picMenu(k); })) box(e, P(18), pal.soft); icon(e, L"\uE722", 15, pal.mut); }
    int z = P(48), g = P(6), n = prods.size(), used = now ? P(124) : P(80), tw = n * (z + g) - g, x = L + CW - tw; if (measure(name, 26, 600).cx + used + tw > CW) { y += P(54); if (tw > CW) z = (CW + g) / n - g; x = L; }
    for (auto& q : prods) { RECT r = rc(x, y - P(2), z, z); wstring k = q.key; bool on = now && q.key == now->key; if (hit(r, L"go" + k, [k] { go(k); }) || on || theme) box(r, P(14), theme ? (on || hover == L"go" + k ? 0x6E6E6E : 0x4A4A4A) : pal.soft); if (on) edge(r, P(14), pal.ink, 1.5f * S); RECT t = r; InflateRect(&t, -P(5), -P(5)); tile(q, t); x += z + g; }
    return y + P(62);
}
// ---------- Tu imagen en vivo ----------
static bool camOn; static RECT stageC;             // se apaga sola al salir de la ficha, minimizar, ocultar, bloquear o suspender
static void route();
static void camSwitch() { camOn = !camOn; if (camOn) cam.state = Camera::Opening; route(); inv(); }
static void camFrame() { if (cam.state > Camera::Live) camOn = false; static int last = -1; int s = cam.state; if (s != last || pop || IsRectEmpty(&stageC) || stageC.top < headH || stageC.bottom > H) { last = s; inv(); return; } InvalidateRect(win, &stageC, 0); }
static void drawCam(HDC d, RECT r) {               // imagen con las esquinas redondeadas
    int w = r.right - r.left, h = r.bottom - r.top; if (w < 2 || h < 2) return; BITMAPINFO i = {}; i.bmiHeader.biSize = sizeof i.bmiHeader; i.bmiHeader.biWidth = w; i.bmiHeader.biHeight = -h; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32; void* px = 0; HBITMAP b = CreateDIBSection(d, &i, DIB_RGB_COLORS, &px, 0, 0); if (!b) return;
    if (cam.paint((DWORD*)px, w, h)) { HDC m = CreateCompatibleDC(d); HGDIOBJ o = SelectObject(m, b); BitBlt(d, r.left, r.top, w, h, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteDC(m); gx::Graphics g(d); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gx::GraphicsPath c; path(c, gx::RectF(r.left, r.top, w, h), P(20)); c.AddRectangle(gx::RectF(r.left - 1, r.top - 1, w + 2, h + 2)); gx::SolidBrush k(gc(pal.bg)); g.FillPath(&k, &c); }
    else box(r, P(20), pal.soft); DeleteObject(b);
}
// ---------- Botones ----------
static const wchar_t* const BACT[] = {L"Como siempre", L"Silenciar micrófono", L"Cambiar de modo", L"Abrir Dubhub", L"Abrir una app", L"Reproducir o pausar", L"Siguiente", L"Anterior", L"Subir volumen", L"Bajar volumen", L"Copiar", L"Pegar", L"Recortar pantalla", L"Pulsar una tecla"};
static void btnRun(int vk);
static void btnApply() { if (shot) return; buttons(btnPick ? vector<Btn>() : btns, [](int vk, bool learn) { ui([vk, learn] { if (learn) { btnOpen = vk; inv(); } else btnRun(vk); }); }); }
static Btn* btnOf(int vk) { for (auto& b : btns) if (b.vk == vk) return &b; return nullptr; }
static wstring btnWhat(int vk) { auto b = btnOf(vk); return !b ? L"Como siempre" : b->act == B_Key ? L"Tecla " + vkName(b->key) : b->act == B_App ? L"Abrir " + appName(b->path) : BACT[b->act]; }
static void btnSet(int vk, int act, int key = 0, const wstring& path = L"") {
    if (act && pttOn && vk == pttKey) { say(L"Ese botón ya es tu tecla para hablar"); return; } for (size_t i = 0; i < btns.size(); i++) if (btns[i].vk == vk) { btns.erase(btns.begin() + i); break; } if (act) btns.push_back({vk, act, key, path}); save(); btnApply(); say(vkName(vk) + L": " + btnWhat(vk)); inv();
}
static void btnApp(int vk) { wchar_t b[MAX_PATH] = L""; OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = L"Aplicaciones\0*.exe\0"; o.lpstrFile = b; o.nMaxFile = MAX_PATH; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (GetOpenFileNameW(&o)) btnSet(vk, B_App, 0, b); }
static bool btnSeen;                               // la pestaña está a la vista
static int btnCard(int x, int y, int w, G g) {
    btnSeen = true; vector<int> l; if (g == G::Mouse) l = {VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2}; else if (g == G::Out) l = {VK_MEDIA_PLAY_PAUSE, VK_MEDIA_NEXT_TRACK, VK_MEDIA_PREV_TRACK}; else { for (auto& b : btns) if (b.vk > 7) l.push_back(b.vk); if (btnOpen > 7 && !btnOf(btnOpen)) l.push_back(btnOpen); }
    auto note = [&](const wchar_t* t) { y += text(rc(x, y, w, P(140)), t, 15, 400, pal.mut, DT_WORDBREAK) + P(12); };
    note(g == G::Mouse ? L"Elige qué hace cada botón. También puedes pulsarlo aquí para elegirlo." : g == G::Out ? L"Elige qué hacen sus botones de música. Funciona si tus audífonos los envían a Windows." : l.empty() ? L"Dale otra función a una tecla que uses poco, como Pausa, F9 o las del teclado numérico." : L"Estas teclas hacen otra cosa.");
    for (int vk : l) {
        bool o = btnOpen == vk; wstring v = btnWhat(vk); int bw = min(w / 2 + P(30), (int)measure(v, 15, 400).cx + P(40)); text(rc(x, y, w - bw - P(8), P(44)), vkName(vk), 16, 600, pal.ink, DT_VCENTER); button(x + w - bw, y, v, fmt(L"bt%d", vk), [vk] { btnOpen = btnOpen == vk ? 0 : vk; if (btnPick) btnPick = 0, btnApply(); }, o || btnOf(vk) ? 2 : 0, bw); y += P(54);
        if (!o) continue; int cx = x, now = btnOf(vk) ? btnOf(vk)->act : 0; for (int a = 0; a <= B_Key; a++) { bool wait = a == B_Key && btnPick == 2; wstring n = wait ? L"Pulsa la tecla. Esc cancela" : BACT[a]; int z = measure(n, 15, 400).cx + P(34); if (cx + z > x + w) cx = x, y += P(50); button(cx, y, n, fmt(L"ba%d", a), [vk, a] { if (a == B_App) btnApp(vk); else if (a == B_Key) btnPick = btnPick == 2 ? 0 : 2, btnApply(); else btnSet(vk, a); }, a == now || wait ? 2 : 0); cx += z + P(8); } y += P(64);
    }
    if (g == G::Keyboard) { button(x, y, btnPick == 1 ? L"Pulsa la tecla. Esc cancela" : L"Agregar una tecla", L"btnew", [] { btnPick = btnPick == 1 ? 0 : 1; btnOpen = 0; btnApply(); }, btnPick == 1 ? 2 : 0); y += P(60); }
    note(L"Una pulsación hace una sola acción. En los juegos, todo vuelve a su función normal, para respetar sus reglas."); note(g == G::Mouse ? L"Vale para cualquier ratón conectado, mientras Dubhub esté abierto." : g == G::Out ? L"Vale también para las teclas de música de tu teclado, mientras Dubhub esté abierto." : L"Vale para cualquier teclado conectado, mientras Dubhub esté abierto. Dubhub no ve las demás teclas."); return y;
}
static bool btnKey(int k) {                        // tecla o botón pulsado con la ventana delante
    if (btnPick) { int p = btnPick; btnPick = 0; if (k != VK_ESCAPE) { if (p == 1) { if (btnTrigger(k) && k > 7) btnOpen = k; else say(L"Esa tecla la necesitas para escribir. Prueba con Pausa, F9 o el teclado numérico"); } else if (btnTarget(k) && k != btnOpen) { btnSet(btnOpen, B_Key, k); return true; } else say(L"Esa tecla no se puede usar aquí"); } btnApply(); inv(); return true; }
    if (btnSeen && k < 7 && btnTrigger(k)) { btnOpen = k; inv(); return true; } return false;
}
static void detail(const Prod& p, int L, int CW, int y0) {
    int y = headRow(p.name, &p, L, CW, y0); bool two = CW >= P(780), yeti = p.key == micKey; int gap = P(44), lw = two ? (int)((CW - gap) * (yeti ? .52f : .44f)) : CW, bx = two ? L + lw + gap : L, bw = two ? CW - lw - gap : CW, room = availH(y);
    // Pestañas: una por parte del aparato, y en Avanzado lo que casi nunca se toca
    struct Tab { wstring name; std::function<int(int, int, int)> f; }; vector<Tab> t; vector<std::pair<CtlP, G>> adv; auto fx = fixes(); G first = p.key == micKey ? G::Mic : p.get(G::Cam) ? G::Cam : p.get(G::Screen) ? G::Screen : p.get(G::Out) ? G::Out : p.items.empty() ? G::Mic : p.items[0]->group;
    vector<ItemP> l; for (auto& i : p.items) if (i->group == first) l.push_back(i); for (auto& i : p.items) if (i->group != first && i->group == G::Ear) l.push_back(i); for (auto& i : p.items) if (i->group != first && i->group != G::Ear) l.push_back(i); bool defs = false;
    for (auto& i : l) {
        if (i->group == G::Ear && i->get(L"Luz del micrófono")) { t.push_back({L"Luz", [i](int x, int yy, int w) { return micLight(i, x, yy, w); }}); continue; }
        if (i->group == G::Ear && i->get(L"Ruido exterior")) { t.push_back({L"Ruido", [i](int x, int yy, int w) { return noiseCard(i, x, yy, w); }}); t.push_back({L"Luz", [i](int x, int yy, int w) { return lightCard(i, x, yy, w); }}); if (earHere(i)) for (auto& c : i->ctls) if (c->adv) adv.push_back({c, i->group}); continue; }
        if (i->group == G::Keyboard) {
            if (i->get(L"Punto de activación")) { t.push_back({L"Teclas", [i](int x, int yy, int w) { return keysCard(i, x, yy, w); }}); t.push_back({L"Luz", [i](int x, int yy, int w) { return keyLight(i, x, yy, w); }}); } auto lit = [](const CtlP& c) { return c->kind != Kind::Info && (has(c->name, L"luces") || c->name == L"Arcoíris"); }; auto own = [lit](const CtlP& c) { return c->kind != Kind::Info && !lit(c) && c->def == INT_MIN && !has(c->name, L"Mayús"); }; bool keys = i->get(L"Punto de activación") != nullptr;
            if (!keys && std::any_of(i->ctls.begin(), i->ctls.end(), own)) t.push_back({L"Teclado", [i, own](int x, int yy, int w) { for (auto& c : i->ctls) if (own(c)) yy = ctlRow(c, x, yy, w, G::Keyboard); if (!i->note.empty()) yy += text(rc(x, yy, w, P(120)), i->note, 15, 400, pal.mut, DT_WORDBREAK) + P(10); return yy; }});
            if (!keys && std::any_of(i->ctls.begin(), i->ctls.end(), lit)) t.push_back({L"Luz", [i, lit](int x, int yy, int w) { for (auto& c : i->ctls) if (lit(c)) yy = ctlRow(c, x, yy, w, G::Keyboard); if (!i->note.empty()) yy += text(rc(x, yy, w, P(120)), i->note, 15, 400, pal.mut, DT_WORDBREAK) + P(10); return yy; }}); t.push_back({L"Escritura", [i](int x, int yy, int w) { return typingCard(i, x, yy, w); }});
            if (i->restore) t.push_back({L"Avanzado", [i](int x, int yy, int w) {
                for (auto& c : i->ctls) if (c->adv) { yy = ctlRow(c, x, yy, w, G::Keyboard); if (c->kind == Kind::Toggle) yy = say2(x, yy, w, L"Responde lo más rápido posible. A cambio, las luces pueden simplificarse."); }
                button(x, yy + P(4), L"Volver a mi configuración original", L"korig", [i] { KillTimer(win, T_TECLA); post([i] { wstring m = L"Tu teclado está como antes de Dubhub"; try { i->restore(); } catch (Err& e) { m = e.msg; } for (auto& c : i->ctls) c->at = 0; readItem(i); ui([m] { say(m); }); }); }, 0); yy += P(62);
                return yy + text(rc(x, yy, w, P(60)), L"Para reasignar teclas o crear macros, usa Wootility, la app de Wooting.", 14, 400, pal.mut, DT_WORDBREAK) + P(10); }}); continue; }
        auto ptr = [&] { if (i->group == G::Mouse && i->get(L"Velocidad del puntero")) t.push_back({L"Puntero", [i](int x, int yy, int w) { return pointerCard(i, x, yy, w); }}); };
        vector<CtlP> cs, glow; for (auto& c : i->ctls) if (c->kind != Kind::Info) { if (i->kind != L'b' && has(c->name, L"luces")) { glow.push_back(c); continue; } if (c->def != INT_MIN) defs = true; if (c->adv) adv.push_back({c, i->group}); else if (i->group == G::Screen && isColor(c)) continue; else if (i->group == G::Mouse && isPointer(c)) continue; else if (!(c->name == L"Principal" && !c->val && p.key == micKey && i->group == G::Mic)) cs.push_back(c); } auto shine = [&] { if (!glow.empty()) t.push_back({L"Luz", [i, glow](int x, int yy, int w) { for (auto& c : glow) yy = ctlRow(c, x, yy, w, i->group); if (!i->note.empty()) yy += text(rc(x, yy, w, P(120)), i->note, 15, 400, pal.mut, DT_WORDBREAK) + P(10); return yy; }}); }; if (cs.empty()) { shine(); ptr(); continue; } bool main = i == l[0];
        t.push_back({i->group == G::Mic ? L"Micrófono" : i->group == G::Out ? L"Sonido" : i->group == G::Mouse ? L"Ratón" : i->kind == L'b' ? L"Luz" : i->group == G::Ear ? L"Más funciones" : L"Imagen", [&p, i, cs, main, fx](int x, int yy, int w) {
            for (auto& c : cs) { if (p.key == micKey && i->group == G::Mic) { if (c->name == L"Volumen") { if (!isYeti) yy = ctlRow(c, x, yy, w, i->group); yy = micCard(x, yy, w); continue; } if (isYeti && c->name == L"Silenciado") continue; } if (screenOf(p.photo) && i->group == G::Screen && c->name == L"Brillo" && c->err.empty()) continue; yy = ctlRow(c, x, yy, w, i->group);
                if (c->name == L"Balance") { text(rc(x, yy, w, P(44)), L"Probar cada lado", 16, 400, pal.ink, DT_VCENTER); int b2 = measure(L"Derecho", 15, 400).cx + P(34), b1 = measure(L"Izquierdo", 15, 400).cx + P(34); wstring id = i->id; button(x + w - b2, yy, L"Derecho", L"lado1", [id] { playSide(id, 1); }); button(x + w - b2 - P(8) - b1, yy, L"Izquierdo", L"lado0", [id] { playSide(id, 0); }); yy += P(56); } }
            if ((main || i->group == G::Ear) && !i->note.empty()) yy += text(rc(x, yy, w, P(120)), i->note, 15, 400, pal.mut, DT_WORDBREAK) + P(10);
            if (main) for (auto& f : fx) if (f.key == p.key) { button(x, yy + P(4), f.label, L"fix", [f] { change({f.c}, f.done); }, 1, w); yy += P(60); }
            return yy; }}); shine(); ptr();
        if (main && p.key == micKey) { t.push_back({L"Ecualizador", eqCard}); if (isYeti) t.push_back({L"Color", skinCard}); } if (i->group == G::Screen) for (auto& c : i->ctls) if (isColor(c)) { t.push_back({L"Color", [i](int x, int yy, int w) { return colorCard(i, x, yy, w); }}); break; } if (main && i->group == G::Screen && i->get(L"Brillo")) t.push_back({L"Horario", schedCard});
    }
    { G b = p.get(G::Mouse) ? G::Mouse : p.get(G::Keyboard) ? G::Keyboard : G::Mic; for (auto& i : p.items) if ((i->group == G::Out && (i->ears || model(L"a", p.name, L""))) || (i->group == G::Ear && i->kind == L'a')) b = G::Out; if (b != G::Mic) t.push_back({L"Botones", [b](int x, int yy, int w) { return btnCard(x, yy, w, b); }}); }
    if (paints(p).size() > 1) t.push_back({p.get(G::Gpu) ? L"Modelo" : L"Color", [&p](int x, int yy, int w) { return paintCard(p, x, yy, w); }});
    if (!adv.empty()) t.push_back({L"Avanzado", [&p, adv, defs](int x, int yy, int w) {
        bool dbl = w >= P(440); int g = P(28), cw = dbl ? (w - g) / 2 : w, n = 0, e = yy; for (int pass = 0; pass < 2; pass++) for (auto& a : adv) if ((a.first->kind == Kind::Toggle) == !!pass) { int q = ctlRow(a.first, x + (dbl && n % 2 ? cw + g : 0), yy, cw, a.second); e = max(e, q); if (!dbl || n % 2) yy = e; n++; } yy = e;
        if (defs) { button(x, yy + P(4), L"Valores de fábrica", L"reset", [&p] { vector<Ch> l; for (auto& i : p.items) for (int pass = 0; pass < 2; pass++) for (auto& c : i->ctls) if (c->def != INT_MIN && (c->kind == Kind::Toggle) == !!pass) l.push_back({c, c->def}); change(l, L"Valores de fábrica"); }, 3); yy += P(52); } return yy; }});
    // Datos de solo lectura
    vector<std::pair<wstring, CtlP>> info; for (auto& i : p.items) if (!((i->group == G::Mic || i->group == G::Out) && (p.get(G::Cam) || p.get(G::Screen))) && !(p.key == micKey)) for (auto& c : i->ctls) if (c->kind == Kind::Info && !(i->group == G::Ear && (c->name == L"Estado" || c->val < 0 || !c->err.empty()))) { info.push_back({c->name == L"Formato" ? (i->group == G::Mic ? L"Calidad del micrófono" : L"Calidad del sonido") : c->name, c}); }

    bool only = t.empty(), eye = !!p.get(G::Cam); if (only) lw = CW, bx = L; int under = yeti ? P(result.empty() ? 150 : 250) : P(only ? 230 : eye ? 170 : 110), ph = two ? max(P(yeti ? 300 : 190), min(P(yeti ? 480 : 430), room - under)) : yeti ? P(320) : P(200); int fw = 16, fh = 9; if (eye && camOn) { int a, b; cam.size(a, b); if (a > 1 && b > 1) fw = a, fh = b; ph = min(lw * fh / fw, two ? max(P(190), room - under) : P(360)); } RECT pr = rc(L, y, lw, ph); if (yeti) drawStage(pr, true); else { if (only) { int m = min(lw, P(700)); pr = rc(L + (lw - m) / 2, y, m, ph); } if (eye && camOn) {
        int w = pr.right - pr.left; float z = min(w / (float)fw, ph / (float)fh); int vw = (int)(fw * z), vh = (int)(fh * z); stageC = rc(pr.left + (w - vw) / 2, y + (ph - vh) / 2, vw, vh); if (cam.state == Camera::Live) { gp->Flush(gx::FlushIntentionSync); drawCam(dc, stageC); } else { box(stageC, P(20), pal.soft); text(stageC, L"Encendiendo la cámara…", 16, 400, pal.mut, DT_CENTER | DT_VCENTER); } }
        else { if (eye) hit(pr, L"camfoto", camSwitch); tile(p, pr); } } int ly = y + ph + P(20), be = y;
    if (auto c = ctl(p.get(G::Screen), L"Brillo")) if (auto z6 = screenOf(p.photo); z6 && c->err.empty()) {   // la pantalla de la foto se aclara como la tuya, y se arrastra
        gx::RectF q = fit(z6[0], z6[1], p.h, lw, ph); float z = q.Width / z6[0], f = (c->val - c->min) / (float)max(1, c->max - c->min); RECT s = rc(L + q.X + z6[2] * z, y + q.Y + z6[3] * z, z6[4] * z, z6[5] * z); bool h = hit(s, L"pantalla", nullptr, c); int v = 18 + (int)(237 * f); auto tc = ctl(p.get(G::Screen), L"Temperatura"); int k5 = tc ? tc->val : 5; float cr_ = k5 == 8 ? .88f : 1, cg = k5 == 4 ? .92f : k5 == 8 ? .95f : 1, cb = k5 == 4 ? .78f : k5 == 8 ? 1 : .93f + .07f * f; gx::SolidBrush b(gx::Color(255, (int)(v * cr_), (int)(v * cg), (int)(v * cb))); gp->FillRectangle(&b, (int)s.left, (int)s.top, (int)(s.right - s.left), (int)(s.bottom - s.top));
        COLORREF k = f > .45f ? 0x222222 : 0xFFFFFF; int m = (s.top + s.bottom) / 2, sw = s.right - s.left; text(rc(s.left, m - P(40), sw, P(50)), fmt(L"%d %%", c->val), 40, 600, k, DT_CENTER | DT_VCENTER); text(rc(s.left, m + P(12), sw, P(22)), h || drag == c ? L"‹  Arrastra  ›" : L"Brillo", 15, 400, k, DT_CENTER | DT_VCENTER); }
    if (!yeti) {   // qué es y cómo está, en dos líneas centradas
        ly -= P(8); text(rc(L, ly, lw, P(32)), eye && camOn ? wstring(cam.state == Camera::Live ? L"En vivo" : L"Un momento") : eye && cam.state > Camera::Live ? wstring(L"No puedo mostrar tu imagen") : subtitle(p), 24, 600, pal.ink, DT_CENTER | DT_VCENTER); ly += P(34); vector<std::pair<wstring, wstring>> f; auto put = [&](const wstring& n, const wstring& v) { for (auto& q : f) if (q.first == n || (!only && q.second == v)) return; f.push_back({n, v}); }; for (auto& [n, c] : info) put(n, c->err.empty() ? c->text : c->err);
        if (!only) for (auto& i : p.items) if (i->group == G::Mouse && i->get(L"Receptor")) { int h = measure(i->note, 15, 400, lw - P(30)).cy; text(rc(L + P(15), ly, lw - P(30), h), i->note, 15, 400, pal.mut, DT_WORDBREAK | DT_CENTER); ly += h; f.clear(); }
        if (!only) { wstring v; for (auto& q : f) v += (v.empty() ? L"" : L"  ·  ") + q.second; if (!v.empty()) { text(rc(L, ly, lw, P(22)), v, 15, 400, pal.mut, DT_CENTER | DT_VCENTER); ly += P(24); } }
        if (eye && !only) {
            int st = cam.state; const wchar_t* why = camOn ? L"Solo la ves tú. Se apaga al salir de aquí." : st == Camera::Busy ? L"Otra app está usando la cámara. Ciérrala y vuelve a intentarlo." : st == Camera::Denied ? L"Windows no permite usar la cámara a las apps de escritorio." : st == Camera::Fail ? L"La cámara no responde. Desconéctala y vuelve a conectarla." : nullptr;
            if (why) { int h = measure(why, 15, 400, lw).cy; text(rc(L, ly, lw, h), why, 15, 400, camOn ? pal.mut : pal.warn, DT_WORDBREAK | DT_CENTER); ly += h; } ly += P(16);
            bool den = !camOn && st == Camera::Denied; wstring b = den ? L"Abrir permisos de cámara" : camOn ? L"Apagar cámara" : L"Verme en vivo"; int bw2 = measure(b, 15, 400).cx + P(62); button(L + (lw - bw2) / 2, ly, b, L"see", den ? std::function<void()>([] { cam.state = Camera::Off; ShellExecuteW(0, L"open", L"ms-settings:privacy-webcam", 0, 0, SW_SHOW); inv(); }) : camSwitch, 0, 0, L"\uE722"); ly += P(60); }
        if (only) { for (auto& q : facts(p)) if (q.value != L"Sin leer") put(q.name, q.value); ly += P(14); int n = f.size(), cols = max(1, min(n, max(2, (int)(CW / P(170))))), cw = min(CW / cols, P(190)); for (int i = 0; i < n; i++) { int k = min(cols, n - i / cols * cols), x = L + (CW - k * cw) / 2 + i % cols * cw, t = ly + i / cols * P(62); text(rc(x + P(4), t, cw - P(8), P(26)), f[i].second, 18, 600, pal.ink, DT_CENTER | DT_VCENTER); text(rc(x, t + P(27), cw, P(20)), f[i].first, 14, 400, pal.mut, DT_CENTER); } if (n) ly += ((n + cols - 1) / cols) * P(62) + P(8);
            for (auto& i : p.items) if (!i->note.empty()) { int nw = min(CW, P(560)), h = measure(i->note, 15, 400, nw).cy; text(rc(L + (CW - nw) / 2, ly, nw, h), i->note, 15, 400, pal.mut, DT_WORDBREAK | DT_CENTER); ly += h + P(8); } } }
    if (!only) { int by = two ? y : ly + P(10); vector<wstring> n; for (auto& q : t) n.push_back(q.name); int yy = words3(bx, by, bw, n); be = t[max(0, min((int)t.size() - 1, tab))].f(bx, yy, bw); if (!two) ly = be + P(24); }
    if (yeti) {
        ly -= P(8); wstring tt, hh; words(tt, hh); int th = measure(tt, 24, 600, lw).cy; text(rc(L, ly, lw, th), tt, 24, 600, pal.ink, DT_WORDBREAK | DT_CENTER); ly += th + P(4); th = measure(hh, 15, 400, lw).cy; text(rc(L, ly, lw, th), hh, 15, 400, pal.mut, DT_WORDBREAK | DT_CENTER); ly += max(th, P(20)) + P(16);
        bool ok = !micId.empty() && !muted(), rec = eng.recording(); int x = L; auto adv = [&](int b) { x += b + P(10); }; auto next = [&](const wchar_t* t) { if (x + measure(t, 15, 400).cx + P(66) > L + lw) { x = L; ly += P(54); } };
        if (ok) {   // botones centrados bajo el micrófono
            struct B { wstring t, id; std::function<void()> f; int k; const wchar_t* ic; }; vector<B> b; b.push_back({rec ? fmt(L"Habla… %d", max(1, 5 - (int)((GetTickCount64() - recAt) / 1000))) : result.empty() ? wstring(L"Probar mi voz") : wstring(L"Repetir prueba"), L"test", [] { eqAfter = false; startTest(); }, rec ? 2 : 0, L"\uE7C8"});
            b.push_back({monOn ? L"Dejar de oírme" : L"Escucharme", L"mon", [] { monOn = !monOn; route(); if (monOn) say(L"Usa auriculares para evitar el pitido"); }, monOn ? 2 : 0, 0}); if (!cableId.empty()) b.push_back({L"Enviar a CABLE", L"cable", [] { useCable = !useCable; save(); route(); }, useCable ? 2 : 0, 0});
            auto wd = [](const B& q) { return measure(q.t, 15, 400).cx + P(q.ic ? 62 : 34); }; for (size_t i = 0; i < b.size();) { size_t e = i; int tw = -P(10); while (e < b.size() && (e == i || tw + P(10) + wd(b[e]) <= lw)) tw += P(10) + wd(b[e++]); x = L + (lw - tw) / 2; for (; i < e; i++) adv(button(x, ly, b[i].t, b[i].id, b[i].f, b[i].k, 0, b[i].ic)); ly += P(56); } x = L;
        }
        if (!result.empty()) { int h = measure(result, 16, 400, lw).cy; text(rc(L, ly, lw, h), result, 16, 400, pal.ink, DT_WORDBREAK | DT_CENTER); ly += h + P(10); bool wav = take && !take->raw.empty(); auto wd = [](const wchar_t* t, int w) { return measure(t, 15, w).cx + P(44); }; int tw = (wav ? wd(L"Oír original", 400) + wd(L"Oír mejorada", 400) : 0) + (fixDb ? wd(L"Ajustar volumen", 600) : 0) - P(10); x = L + max(0, (lw - tw) / 2); if (wav) { adv(button(x, ly, L"Oír original", L"raw", [] { playWav(take->raw); })); adv(button(x, ly, L"Oír mejorada", L"wet", [] { static const int Z[5] = {}; playWav(polish(take->raw, prof, eqOn ? eqv[prof] : Z, noiseCut)); })); }
            if (fixDb) { next(L"Ajustar volumen"); adv(button(x, ly, L"Ajustar volumen", L"fixdb", [] { auto c = ctl(mainMic(), L"Volumen"); if (!c) return; float k = c->val / 100.f; int to = (int)lroundf(100 * k * powf(10, fixDb / 20)); fixDb = 0; result = to > 100 || to < 5 ? L"Volumen al límite. Ajusta el resto con la ganancia del propio micrófono y repite." : L"Volumen ajustado. Repite la prueba para confirmarlo."; change({{c, max(5, min(100, to))}}, L"Volumen ajustado"); voice = -200; }, 1)); } ly += P(56); }
    }
    contentH = max(ly, be) + P(20);
}
static void adopt(vector<ItemP> l, bool audioOnly); static const wchar_t* RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"; static bool autoOn() { return !RegGetValueW(HKEY_CURRENT_USER, RUN, L"Dubhub", RRF_RT_REG_SZ, 0, 0, 0); }
static void setAuto(bool on) { HKEY k; if (RegCreateKeyW(HKEY_CURRENT_USER, RUN, &k)) return; wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring v = wstring(L"\"") + f + L"\" --tray"; if (on) RegSetValueExW(k, L"Dubhub", 0, REG_SZ, (BYTE*)v.c_str(), (v.size() + 1) * 2); else RegDeleteValueW(k, L"Dubhub"); RegCloseKey(k); }
static void setTheme(int t) { theme = t; pal = paletteOf(tema, t); dropTiles(); if (win) { BOOL d = t; DwmSetWindowAttribute(win, 20, &d, 4); COLORREF c = cr(pal.bg); DwmSetWindowAttribute(win, 35, &c, 4); } }
// ---------- Colores ----------
// El principal manda: con dos colores, el fondo lo acompaña. Con tres, el tercero es para lo que está encendido.
struct Mezcla { const wchar_t* n; bool tres; int h[3], s[3]; }; static const Mezcla MEZCLA[] = {
    {L"Lavanda", false, {262, 262, 262}, {100, 100, 100}}, {L"Menta", false, {160, 150, 160}, {100, 100, 100}}, {L"Durazno", false, {18, 26, 18}, {100, 100, 100}}, {L"Cielo", false, {214, 210, 214}, {100, 100, 100}},
    {L"Rosa y ciruela", true, {342, 338, 312}, {100, 100, 100}}, {L"Arena y bosque", true, {18, 42, 158}, {100, 100, 100}}, {L"Hielo y marino", true, {186, 208, 222}, {100, 100, 100}}, {L"Lila y menta", true, {266, 270, 168}, {100, 100, 100}}};
static int tmSlot; static void setTema(const Tema& t, bool keep = true) { tema = t; setTheme(theme); if (keep) save(); inv(); }
static void tmPick(int h, int s, bool keep) { Tema t = tema; int i = t.tres ? tmSlot : min(tmSlot, 1); if (!i && (!t.on || (t.s[1] && abs((t.h[1] - t.h[0] + 540) % 360 - 180) < 13))) t.h[1] = s ? h : t.h[1], t.s[1] = s; t.h[i] = s ? h : t.h[i]; t.s[i] = s; t.on = true; setTema(t, keep); }
static CtlP tmCtl() { static CtlP c; if (!c) { c = std::make_shared<Ctl>(); c->name = L"Tono"; c->unit = L"°"; c->kind = Kind::Range; c->max = 359; c->write = [](int x) { ui([x] { tmPick(x, 100, false); }); }; c->read = [] { return Val{tema.h[tmSlot], L""}; }; } if (drag_() != c && !c->pend) c->val = tema.h[tmSlot]; return c; }
static bool toneOf(COLORREF c, int& h) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, mx = max(r, max(g, b)), mn = min(r, min(g, b)), d = mx - mn; if (mx < 40 || d * 5 < mx) return false; float f = mx == r ? (g - b) / (float)d : mx == g ? 2 + (b - r) / (float)d : 4 + (r - g) / (float)d; h = ((int)lroundf(f * 60) + 360) % 360; return true; }
static bool gearTone(int& h, wstring& who) {       // de qué color va el equipo: primero las luces encendidas, después el color de los aparatos
    for (auto& p : prods) if (auto k = p.get(G::Keyboard)) if (k->cells) { std::lock_guard<std::mutex> l(k->cells->m); float x = 0, y = 0; int n = 0, q; for (int c : k->cells->px) if (toneOf(c, q)) x += cosf(q / 57.2958f), y += sinf(q / 57.2958f), n++; if (n > 20 && hypotf(x, y) > .8f * n) { h = ((int)lroundf(atan2f(y, x) * 57.2958f) + 360) % 360; who = p.name; return true; } }   // un arcoíris no tiene un color
    for (auto& p : prods) for (auto& i : p.items) { if (auto c = i->get(L"Color de las luces")) { auto f = i->get(L"Efecto de las luces"); if (c->val >= 0 && c->val % 1000 && f && f->val > 0 && f->val < 3) { h = c->val / 1000; who = p.name; return true; } } if (i->group == G::Ear && lzFx > 0 && lzFx < 4 && lzSat && i->get(L"Luz")) { h = lzHue; who = p.name; return true; } if (i->group == G::Ear && ml.mode > 0 && ml.sat[0] && i->get(L"Luz del micrófono")) { h = ml.hue[0]; who = p.name; return true; } }
    for (auto& p : prods) if (!p.get(G::Gpu)) { auto l = paints(p); int n = l.empty() ? -1 : paintNow(p); if (n >= 0 && toneOf(l[n]->rgb, h)) { who = p.name; return true; } } return false;
}
static void gearTema() { int h; wstring who; if (!gearTone(h, who)) { say(L"No encontré un color que copiar en tus aparatos. Elige uno a mano"); return; } Tema o = tema, t; t.on = true; t.h[0] = t.h[1] = t.h[2] = h; t.s[1] = 100; tmSlot = 0; setTema(t); say(L"Colores a juego con " + who, [o] { setTema(o); }); }
static int colorCard(int x, int y, int w) {
    text(rc(x, y, w, P(26)), L"Paletas", 18, 600, pal.ink); y += P(38); int g = P(12), n = w < P(520) ? 3 : 5, z = (w - (n - 1) * g) / n; bool lit = false; struct { const wchar_t* n; Tema t; } c[10]; c[0].n = L"Original"; for (int i = 0; i < 8; i++) { auto& m = MEZCLA[i]; c[i + 1].n = m.n; c[i + 1].t.on = true; c[i + 1].t.tres = m.tres; for (int k = 0; k < 3; k++) c[i + 1].t.h[k] = m.h[k], c[i + 1].t.s[k] = m.s[k]; }
    auto same = [](const Tema& a, const Tema& b) { if (a.on != b.on) return false; if (!a.on) return true; if (a.tres != b.tres) return false; for (int k = 0; k < (a.tres ? 3 : 2); k++) if (a.s[k] != b.s[k] || (a.s[k] && a.h[k] != b.h[k])) return false; return true; };
    for (int i = 0; i < 9; i++) lit |= same(tema, c[i].t); c[9].n = L"La tuya"; c[9].t = tema; int all = lit ? 9 : 10;
    for (int i = 0; i < all; i++) {                // una ventana en pequeño: fondo, barra negra, principal y controles
        RECT r = rc(x + i % n * (z + g), y + i / n * P(116), z, P(74)); Tema t = c[i].t; bool on = i == 9 || same(tema, t), h = hit(r, fmt(L"tm%d", i), [t] { tmSlot = 0; setTema(t); }); Pal q = paletteOf(t, theme); box(r, P(14), q.bg); edge(r, P(14), on || h ? pal.ink : pal.line, (on ? 2 : 1) * S);
        float m = (r.left + r.right) / 2.f, a = z * .27f, u = r.top + 1.5f * S; gx::PointF v[] = {{m - a - 6 * S, u}, {m + a + 6 * S, u}, {m + a, u + 14 * S}, {m - a, u + 14 * S}}; gx::SolidBrush b(gc(0x0D0D0D)); gp->FillPolygon(&b, v, 4);
        static const float L[] = {.5f, .8f, 1, .8f, .5f}; for (int e = 0; e < 5; e++) { float k = z * .32f * L[e]; round(gp, m - k / 2, u + (22 + e * 7) * S, k, 4.5f * S, 2.25f * S, gc(q.hot)); } round(gp, m - z * .3f, u + 61 * S, z * .6f, 5 * S, 2.5f * S, gc(q.act));
        text(rc(r.left - P(6), r.bottom + P(8), z + P(12), P(20)), c[i].n, 14, on ? 600 : 400, on ? pal.ink : pal.mut, DT_CENTER);
    }
    y += (all + n - 1) / n * P(116) + P(10); button(x, y, L"A juego con mi equipo", L"tmgear", gearTema); y += P(68);
    text(rc(x, y, w, P(26)), L"Tus colores", 18, 600, pal.ink); y += P(38); bool tres = tema.on && tema.tres; { int b = button(x, y, L"2 colores", L"tm2c", [] { Tema t = tema; if (!t.on) { t = Tema(); t.on = true; } t.tres = false; tmSlot = min(tmSlot, 1); setTema(t); }, tres ? 0 : 2); button(x + b + P(8), y, L"3 colores", L"tm3c", [] { Tema t = tema; if (!t.on) { t = Tema(); t.on = true; } t.tres = true; setTema(t); }, tres ? 2 : 0); } y += P(60);
    const wchar_t* N[] = {L"Principal", L"Fondo", L"Controles"}; COLORREF V[] = {pal.hot, pal.bg, pal.act}; int m = tres ? 3 : 2, bw = (w - (m - 1) * g) / m; for (int i = 0; i < m; i++) { RECT r = rc(x + i * (bw + g), y, bw, P(56)); bool on = i == tmSlot; if (hit(r, fmt(L"tmw%d", i), [i] { tmSlot = i; }) || on) box(r, P(14), pal.soft); edge(r, P(14), on ? pal.ink : pal.line, (on ? 2 : 1) * S); RECT o = rc(r.left + P(12), y + P(12), P(32), P(32)); box(o, P(16), V[i]); edge(o, P(16), pal.line); text(rc(r.left + P(54), y, bw - P(58), P(56)), N[i], 16, on ? 600 : 400, pal.ink, DT_VCENTER); } y += P(74);
    static const wchar_t* W[] = {L"El que manda: el logo, tu voz y lo que destaca. Si el fondo es del mismo tono, lo acompaña.", L"Siempre suave, para que el texto se lea bien. El último círculo lo deja sin color.", L"Interruptores, barras y botones elegidos."}; y += text(rc(x, y, w, P(60)), W[tmSlot], 14, 400, pal.mut, DT_WORDBREAK) + P(14);
    y = colorRow(x, y, w, L"tmc", tmCtl(), tema.h[tmSlot], tema.s[tmSlot], tema.on, true, [](int h, int s) { tmPick(h, s, true); }) + P(8);
    bool h = hit(rc(x, y, w, P(44)), L"dark", [] { setTheme(!theme); save(); }); text(rc(x, y, w - P(60), P(44)), L"Modo oscuro", 16, 400, pal.ink, DT_VCENTER); sw(x + w - P(48), y + P(8), theme, h); y += P(56);
    return y + text(rc(x, y, w, P(60)), L"La barra de arriba siempre es negra y los avisos siempre son rojos.", 14, 400, pal.mut, DT_WORDBREAK) + P(8);
}
static vector<std::pair<wstring, wstring>> cand2;   // apps abiertas que se pueden añadir
static bool realMic(const ItemP& i) { for (auto n : {L"cable output", L"voicemeeter", L"stereo mix", L"mezcla est", L"virtual"}) if (has(i->name, n)) return false; return i->group == G::Mic; }
static void makeReport() {                         // se guarda, se copia y se abre para que lo leas antes de compartirlo
    auto l = items; post([l] { wstring s = report(l), p = reportPath(); bool ok = saveText(p, s); ui([s, p, ok] {
        bool copied = false; if (OpenClipboard(win)) { EmptyClipboard(); if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2)) { memcpy(GlobalLock(g), s.c_str(), (s.size() + 1) * 2); GlobalUnlock(g); copied = SetClipboardData(CF_UNICODETEXT, g); if (!copied) GlobalFree(g); } CloseClipboard(); }
        if (ok) ShellExecuteW(0, L"open", p.c_str(), 0, 0, SW_SHOWNORMAL); say(ok && copied ? L"Informe copiado. Revísalo antes de compartirlo" : ok ? L"Informe guardado. Revísalo antes de compartirlo" : L"No pude guardar el informe"); }); });
}
static void settings(int L, int CW, int y0) {
    int y = headRow(L"Ajustes", nullptr, L, CW, y0) + P(6), w = min(CW, P(640)); L += (CW - w) / 2;
    auto body = [&](int x, int yy, int ww) {
        yy = words3(x, yy, ww, {L"General", L"Voz", L"Modos automáticos", L"Tu equipo", L"Colores"}); if (tab == 4) return colorCard(x, yy, ww); if (tab == 1) { text(rc(x, yy, ww, P(24)), L"Micrófono detectado", 16, 400, pal.ink); text(rc(x, yy, ww, P(24)), micId.empty() ? wstring(L"Ninguno") : micName(), 16, 600, pal.ink, DT_RIGHT); yy += P(28); yy += text(rc(x, yy, ww, P(60)), L"Dubhub lo elige solo: primero un micrófono de mesa; si no hay, el que uses en Windows. Si lo desconectas, pasa al siguiente.", 14, 400, pal.mut, DT_WORDBREAK) + P(22); bool h = hit(rc(x, yy, ww, P(44)), L"filt", [] { setFilter(!filt); }); text(rc(x, yy, ww - P(60), P(44)), filtBusy ? L"Esperando tu permiso de administrador…" : L"Mejorar mi voz en todas las apps", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), filt, h); yy += P(46);
            yy += text(rc(x, yy, ww, P(90)), (filt ? L"Discord y OBS reciben tu voz limpia al elegir " + micName() + L". Para lograrlo, la protección de audio de Windows está desactivada; al apagar esto vuelve a estar como antes." : L"Limpia la voz dentro de Windows, sin cables virtuales. Pide permiso de administrador y desactiva la protección de audio de Windows, lo que puede afectar a vídeos como Netflix."), 14, 400, pal.mut, DT_WORDBREAK) + P(26); text(rc(x, yy, ww, P(24)), L"Silenciar desde cualquier app", 16, 400, pal.ink); text(rc(x, yy, ww, P(24)), hotkey ? keyName : L"Atajo ocupado", 16, 600, pal.ink, DT_RIGHT); yy += P(40); h = hit(rc(x, yy, ww, P(44)), L"ptt", [] { setPtt(!pttOn); }); text(rc(x, yy, ww - P(60), P(44)), L"Pulsar para hablar", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), pttOn, h); yy += P(46);
        yy += text(rc(x, yy, ww, P(90)), L"Tus micrófonos quedan cerrados y se abren solo mientras mantienes la tecla. En Discord, elige «Actividad de voz».", 14, 400, pal.mut, DT_WORDBREAK) + P(10); button(x, yy, pttPick ? wstring(L"Pulsa una tecla o botón del ratón. Esc cancela") : L"Tecla: " + vkName(pttKey), L"pttkey", [] { pttPick = !pttPick; }, pttPick ? 2 : 0); yy += P(62);
        h = hit(rc(x, yy, ww, P(44)), L"hush", [] { autoHush = !autoHush; save(); barWatch(); }); text(rc(x, yy, ww - P(60), P(44)), L"Avisar si hablo en silencio", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), autoHush, h); yy += P(46); yy += text(rc(x, yy, ww, P(90)), L"Solo cuando otra app usa tu micrófono silenciado. Te oye por otro micrófono y no graba nada.", 14, 400, pal.mut, DT_WORDBREAK) + P(16); return yy; }
        if (tab == 2) {
        bool h = hit(rc(x, yy - P(6), ww, P(44)), L"autouse", [] { setAutoUse(!autoUse); }); text(rc(x, yy, ww - P(60), P(30)), L"Modos automáticos", 20, 600, pal.ink); sw(x + ww - P(48), yy + P(2), autoUse, h); yy += P(38);
        wstring d = !autoUse ? L"Apagados. Eliges el modo a mano." : autoMode >= 0 ? wstring(L"Ahora: modo ") + MODES[autoMode][0] + L" por " + autoWhy + L"." : L"Al abrir una de estas apps cambia el modo. Al cerrarla, todo vuelve a como estaba. Nunca abre el micrófono por su cuenta."; int dh = measure(d, 15, 400, ww).cy; text(rc(x, yy, ww, dh), d, 15, 400, pal.mut, DT_WORDBREAK); yy += dh + P(14); if (!autoUse) return yy;
        for (auto& r : rules) {
            wstring k = r.key; bool op = openRule == k, on = ruleActive(k); box(rc(x, yy, ww, 1), 0, pal.line); RECT ro = rc(x - P(10), yy + P(4), ww + P(20), P(48)); if (hit(ro, L"rule" + k, [k] { openRule = openRule == k ? L"" : k; })) box(ro, P(12), pal.soft); wstring v = r.mode < 0 ? L"No cambiar" : MODES[r.mode][0]; int vw = measure(v, 15, 400).cx + P(34);
            text(rc(x, yy + P(4), ww - vw - P(8), P(48)), r.label + (on ? L", abierta" : L""), 16, on ? 600 : 400, pal.ink, DT_VCENTER); text(rc(x + ww - vw, yy + P(4), vw - P(24), P(48)), v, 15, 400, pal.mut, DT_VCENTER | DT_RIGHT); icon(rc(x + ww - P(18), yy + P(4), P(18), P(48)), op ? L"\uE70E" : L"\uE70D", 12, pal.mut); yy += P(56); if (!op) continue;
            int cx = x; auto chip = [&](const wstring& n, const wstring& id, std::function<void()> f, int kind) { int b = measure(n, 15, kind == 3 ? 600 : 400).cx + P(kind == 3 ? 4 : 34); if (cx + b > x + ww) { cx = x; yy += P(52); } button(cx, yy, n, id, f, kind); cx += b + P(kind == 3 ? 16 : 8); };
            for (int m = 0; m < 5; m++) { int t = m == 4 ? -1 : m; chip(m == 4 ? L"No cambiar" : MODES[m][0], fmt(L"rm%d", m), [k, t] { for (auto& q : rules) if (q.key == k) q.mode = t; save(); autoEval(); }, r.mode == t ? 2 : 0); }
            if (r.custom) chip(L"Quitar app", L"rmx", [k] { rules.erase(std::remove_if(rules.begin(), rules.end(), [&](const Rule& q) { return q.key == k; }), rules.end()); openRule = L""; save(); refreshApps(); }, 3); yy += P(56);
        }
        box(rc(x, yy, ww, 1), 0, pal.line); yy += P(8); button(x, yy, adding ? L"Cancelar" : L"Añadir una app abierta", L"addapp", [] { adding = !adding; if (adding) { cand2.clear(); for (auto& p : openApps()) if (ruleOf(p).empty()) cand2.push_back({p, appName(p)}); } }, 3); yy += P(46);
        if (adding) { if (cand2.empty()) { text(rc(x, yy, ww, P(24)), L"Abre la app primero y vuelve aquí.", 15, 400, pal.mut); yy += P(32); }
            for (auto& c : cand2) { wstring p = c.first, n = c.second; RECT ro = rc(x - P(10), yy, ww + P(20), P(42)); if (hit(ro, L"add" + p, [p, n] { wstring k = exeOf(p); rules.insert(rules.begin(), {k, k + L";", n, 0, true}); openRule = k; adding = false; save(); refreshApps(); })) box(ro, P(12), pal.soft); text(rc(x, yy, ww - P(30), P(42)), n, 16, 400, pal.ink, DT_VCENTER); icon(rc(x + ww - P(18), yy, P(18), P(42)), L"\uE710", 13, pal.ink); yy += P(42); } }
        return yy; }
        if (tab == 3) { yy += text(rc(x, yy, ww, P(60)), fmt(L"Dubhub reconoce %d modelos de ratón, teclado, auriculares, pantalla, micrófono y cámara. Los demás aparecen con su nombre de Windows.", (int)models().size()), 14, 400, pal.mut, DT_WORDBREAK) + P(14); yy += text(rc(x, yy, ww, P(60)), L"Las funciones propias de cada aparato son archivos de texto. Puedes añadir o cambiar las tuyas y pulsar Buscar aparatos.", 14, 400, pal.mut, DT_WORDBREAK) + P(8); { int b = button(x, yy, L"Mis dispositivos", L"perfiles", [] { post([] { newProfile(); }); }); button(x + b + P(8), yy, scanning ? L"Buscando…" : L"Buscar aparatos", L"scan2", [] { rescan(false); }); } yy += P(66);
            text(rc(x, yy, ww, P(26)), L"¿A tu equipo le faltan funciones?", 16, 600, pal.ink); yy += P(28); yy += text(rc(x, yy, ww, P(90)), L"Crea un informe con los modelos y canales de lo que tienes conectado. No lleva números de serie ni tus ajustes. Tú lo revisas y decides si lo envías.", 14, 400, pal.mut, DT_WORDBREAK) + P(8);
            { int b = button(x, yy, L"Crear informe", L"informe", [] { makeReport(); }); button(x + b + P(8), yy, server().empty() ? L"Enviarlo en GitHub" : L"Enviar informe", L"enviar", [] { if (!server().empty()) { askForm(true); return; } ShellExecuteW(0, L"open", L"https://github.com/Dubbxd/dubhub/issues/new?template=device.yml", 0, 0, SW_SHOWNORMAL); }); } yy += P(66); for (auto& i : items) if (i->group == G::Disk || i->group == G::Net || i->group == G::Warn) for (auto& c : i->ctls) { text(rc(x, yy, ww, P(22)), c->name, 16, 600, pal.ink); text(rc(x, yy + P(22), ww, P(22)), c->text, 15, 400, i->group == G::Warn || has(c->text, L"revisar") ? pal.warn : pal.mut); yy += P(58); } return yy; }
        bool a = autoOn(), h = hit(rc(x, yy, ww, P(44)), L"auto", [] { setAuto(!autoOn()); }); text(rc(x, yy, ww - P(60), P(44)), L"Abrir al iniciar Windows", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), a, h); yy += P(56);
        text(rc(x, yy, ww, P(44)), L"Al cerrar la ventana, Dubhub sigue junto al reloj.", 15, 400, pal.mut, DT_WORDBREAK); yy += P(52);
        int b = button(x, yy, scanning ? L"Buscando…" : L"Buscar aparatos", L"scan", [] { rescan(false); }); button(x + b + P(8), yy, L"Salir", L"quit", [] { quitting = true; DestroyWindow(win); }); return upCard(x, yy + P(66), ww); };
    contentH = body(L, y, w) + P(20);
}
// ---------- Cabecera ----------
// La ventana no lleva barra de Windows: el logo ocupa su sitio y las lecturas cuelgan del borde como un visor.
static const COLORREF HB = 0x0D0D0D, HI = 0xF5F5F5, HM = 0xA0A0A0, HL = 0x343434, HH = 0x242424; static RECT hudV; static COLORREF hudBg = HB; static int hudN = -1;
static int bandH(int CW) { return CW >= P(1000) ? P(84) : P(136); }
static void gauge(int x, int y, int w, float f, COLORREF on) {   // barras inclinadas, como las de un instrumento
    int n = max(4, min(18, w / P(8))), k = (int)lroundf(max(0.f, min(1.f, f)) * n); for (int i = 0; i < n; i++) { float a = x + i * 8 * S, h = 7 * S; gx::PointF q[] = {{a + 2.5f * S, (float)y}, {a + 7.5f * S, (float)y}, {a + 5 * S, y + h}, {a, y + h}}; gx::SolidBrush b(gc(i < k ? on : HL)); gp->FillPolygon(&b, q, 4); }
}
static float hudLevel() { return hushed() || level < -90 ? 0 : (level + 60) / 54; }
static void hudVoice(RECT r) { box(r, 0, hudBg); gauge(r.left, r.top, r.right - r.left, hudLevel(), level > -4 ? 0xE8315D : HI); }
static void hudTick() { static bool half; if ((half = !half) || IsRectEmpty(&hudV) || shot) return; int n = (int)lroundf(max(0.f, min(1.f, hudLevel())) * 18) + (level > -4 ? 100 : 0); if (n != hudN) { hudN = n; part(hudV); } }
static void header(int L, int CW) {
    onTop = true; bool wide = CW >= P(1000); headH = bandH(CW); box({0, 0, W, headH}, 0, pal.bg); if (scrollY) box(rc(0, headH - 1, W, 1), 0, pal.line);
    int lh = wide ? P(72) : P(56); hit(rc(L, P(4), P(wide ? 154 : 134), lh - P(8)), L"brand", [] { go(L""); }); float lz = (wide ? 29 : 25) * S; word(gp, L, (float)(int)((lh - lz) / 2), lz, "dubhub", gc(pal.ink), gc(pal.hot));
    // botones de la ventana y ajustes
    bool big = win && IsZoomed(win); int bw = P(44), bh = P(34); struct { const wchar_t* id; const wchar_t* g; } wb[] = {{L"gear", L"\uE713"}, {L"wmin", L"\uE921"}, {L"wmax", big ? L"\uE923" : L"\uE922"}, {L"wclose", L"\uE8BB"}};
    for (int i = 0; i < 4; i++) { RECT r = rc(W - (4 - i) * bw, 0, bw, bh); bool h = hit(r, wb[i].id, i == 0 ? std::function<void()>([] { go(page == L"ajustes" ? L"" : L"ajustes"); }) : i == 1 ? std::function<void()>([] { ShowWindow(win, SW_MINIMIZE); }) : i == 2 ? std::function<void()>([] { ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE); }) : std::function<void()>([] { PostMessageW(win, WM_CLOSE, 0, 0); })), sel = !i && page == L"ajustes"; if (h || sel) box(r, 0, i == 3 ? 0xC42B1C : pal.soft); icon(r, wb[i].g, i ? 10 : 16, h && i == 3 ? 0xFFFFFF : pal.ink); }
    // el visor
    bool mu = hushed(), ok = pttOn || !micId.empty(), talk = pttOn && pttTalk, up = fixes().empty(); wstring t = !ok ? L"Sin micrófono" : mu ? wstring(L"En silencio") : pttOn ? (talk ? wstring(L"Te oyen") : L"Mantén " + vkName(pttKey)) : wstring(L"Silenciar");
    int cut = P(24), side = L + P(168) + cut, pw = wide ? min(P(860), W - 2 * max(side, 4 * bw + P(8) + cut)) : CW, px = (W - pw) / 2, py = wide ? 0 : P(56), hh = P(72); bool lab = pw >= P(480); int mw = lab ? measure(t, 15, 600).cx + P(62) : P(54), ow = up ? 0 : P(54), sw3 = (pw - mw - ow) / 3;
    gx::GraphicsPath shape; { float a = px, b = px + pw, y0 = py - 1.f, y1 = py + hh, c = cut; vector<gx::PointF> q; if (wide) q = {{a - c, y0}, {b + c, y0}, {b, y1}, {a, y1}}; else { float k = 14 * S; q = {{a + k, py + 0.f}, {b, py + 0.f}, {b, y1 - k}, {b - k, y1}, {a, y1}, {a, py + k}}; } gx::SolidBrush f(gc(HB)); gp->FillPolygon(&f, q.data(), q.size()); shape.AddPolygon(q.data(), q.size()); if (theme) { gx::Pen e(gc(HL), max(1.f, S)); gp->DrawPolygon(&e, q.data(), q.size()); } }
    auto o = current(G::Out); auto om = ctl(o, L"Silenciado"), ov = ctl(o, L"Volumen"); int md = autoMode >= 0 ? autoMode : modeNow(); struct { wchar_t k; const wchar_t* n; wstring v; } sg[] = {{'a', L"Hablas por", shortName(current(G::Mic))}, {'b', L"Escuchas por", om && om->val ? L"En silencio" : shortName(o)}, {'c', L"Modo", autoMode >= 0 ? wstring(MODES[autoMode][0]) + L", auto" : md < 0 ? L"Elegir" : MODES[md][0]}};
    auto slot = [&](int x, int w, COLORREF c) { float s = 6 * S; int l = x == px ? x - 2 * cut : x; gx::PointF q[] = {{l + s, py + 0.f}, {x + w + s, py + 0.f}, {x + w - s, py + (float)hh}, {l - s, py + (float)hh}}; gx::SolidBrush b(gc(c)); gp->SetClip(&shape); gp->FillPolygon(&b, q, 4); gp->ResetClip(); };
    auto bar = [&](int x) { gx::Pen p(gc(HL), max(1.f, S)); gp->DrawLine(&p, x + 4 * S, py + 14 * S, x - 4 * S, py + hh - 14 * S); };
    SetRectEmpty(&hudV); for (int i = 0; i < 3; i++) {
        int x = px + i * sw3, ix = x + P(lab ? 20 : 12), iw = sw3 - P(lab ? 30 : 18); wchar_t k = sg[i].k; bool h = hit(rc(x, py, sw3, hh), wstring(L"seg") + k, [k] { pop = pop == k ? 0 : k; }), sel = h || pop == k; if (sel) slot(x, sw3, HH); if (i) bar(x);
        text(rc(ix, py + P(8), iw, P(18)), sg[i].n, 13, 400, HM); text(rc(ix, py + P(26), iw, P(22)), sg[i].v, 15, 600, HI); int gy = py + P(54), gw = min(iw, P(144));
        if (!i) { hudBg = sel ? HH : HB; hudV = rc(ix, gy, gw, P(7) + 1); hudVoice(hudV); } else if (i == 1) gauge(ix, gy, gw, om && om->val ? 0 : ov ? ov->val / 100.f : 0, HI); else for (int m = 0, d = (gw - 3 * P(4)) / 4; m < 4; m++) box(rc(ix + m * (d + P(4)), gy + P(2), d, P(3)), P(1), m == md ? HI : HL);
    }
    { int x = px + 3 * sw3; if (!up) { bool h = hit(rc(x, py, ow, hh), L"opt", [] { optimize(); }); if (h) slot(x, ow, HH); bar(x); icon(rc(x, py, ow, hh), L"\uE945", 18, 0xFFC145); x += ow; }   // hay algo que optimizar
      int w = px + pw - x; bool h = hit(rc(x, py, w, hh), L"mute", [] { toggleMute(); }); COLORREF bg = mu ? (theme ? DARK.hot : LIGHT.hot) : talk ? pal.hot : h ? HH : HB; if (bg != HB) { float s = 6 * S, y0 = py, y1 = py + hh, k = wide ? 0 : 14 * S, e = wide ? cut : 0; vector<gx::PointF> q = {{x + s, y0}, {px + pw + e, y0}, {px + pw + 0.f, y1 - k}, {px + pw - k, y1}, {x - s, y1}}; gx::SolidBrush b(gc(bg)); gp->FillPolygon(&b, q.data(), q.size()); } else bar(x);
      COLORREF c = !ok ? HM : talk && !mu ? pal.hotInk : 0xFFFFFF; icon(lab ? rc(x + P(16), py, P(22), hh) : rc(x, py, w, hh), mu || !ok ? L"\uF781" : L"\uE720", 19, c); if (lab) text(rc(x + P(44), py, w - P(46), hh), t, 15, 600, c, DT_VCENTER); }
    if (pop) {
        vector<ItemP> l; if (pop != 'c') for (auto& i : items) if (i->group == (pop == 'a' ? G::Mic : G::Out)) l.push_back(i); int n = pop == 'c' ? 4 : l.size(), rh = P(66), qw = min(P(400), pw); bool mt = pop == 'b' && om; int qh = n * rh + P(24) + (mt ? P(112) : pop != 'b' ? P(74) : 0), qx = pop == 'a' ? px : min(px + (pop == 'b' ? 1 : 2) * sw3, px + pw - qw), qy = py + hh + P(8); RECT q = rc(qx, qy, qw, qh); shade(q, P(24)); box(q, P(24), pal.card); edge(q, P(24), pal.line); hit(q, L"pop", nullptr); int yy = qy + P(12);
        for (int i = 0; i < n; i++) {
            RECT ro = rc(qx + P(10), yy, qw - P(20), rh); RECT th = rc(qx + P(20), yy + P(7), P(52), P(52)); bool on, hh; wstring a, s;
            if (pop == 'c') { on = md == i; a = MODES[i][0]; s = MODES[i][1]; hh = hit(ro, fmt(L"mode%d", i), [i] { pop = 0; setMode(i); }); if (hh) box(ro, P(16), pal.soft); box(th, P(12), pal.soft); icon(th, MODES[i][2], 21, pal.ink); }
            else { auto it = l[i]; auto pc = it->get(L"Principal"); on = pc && pc->val; a = shortName(it); bool mic = pop == 'a'; hh = hit(ro, fmt(L"dev%d", i), [pc, a, mic] { pop = 0; if (pc && !pc->val) change({{pc, 1}}, (mic ? L"Ahora hablas por " : L"Ahora escuchas por ") + a); }); if (hh) box(ro, P(16), pal.soft); auto v = it->get(L"Volumen"), m = it->get(L"Silenciado"); s = m && m->val ? L"En silencio" : v ? fmt(L"Volumen %d %%", v->val) : L""; for (auto& p : prods) for (auto& x : p.items) if (x == it) tile(p, th); }
            text(rc(qx + P(86), yy + P(12), qw - P(140), P(22)), a, 16, 600, pal.ink); text(rc(qx + P(86), yy + P(34), qw - P(140), P(20)), s, 14, 400, pal.mut); if (on) icon(rc(qx + qw - P(50), yy, P(30), rh), L"\uE73E", 17, pal.ink); yy += rh;
        }
        if (pop == 'c') {
            box(rc(qx + P(20), yy + P(4), qw - P(40), 1), 0, pal.line); RECT ro = rc(qx + P(10), yy + P(8), qw - P(20), rh - P(4)); bool hh = hit(ro, L"autorow", [] { setAutoUse(!autoUse); }); if (hh) box(ro, P(16), pal.soft); text(rc(qx + P(24), yy + P(18), qw - P(110), P(22)), L"Cambio automático", 16, 600, pal.ink);
            text(rc(qx + P(24), yy + P(40), qw - P(110), P(20)), autoMode >= 0 ? L"Ahora por " + autoWhy : wstring(L"Según la app que abras"), 14, 400, pal.mut); sw(qx + qw - P(74), yy + P(24), autoUse, hh);
        }
        if (pop == 'a') {
            box(rc(qx + P(20), yy + P(4), qw - P(40), 1), 0, pal.line); RECT ro = rc(qx + P(10), yy + P(8), qw - P(20), rh - P(4)); bool hh = hit(ro, L"pttrow", [] { setPtt(!pttOn); }); if (hh) box(ro, P(16), pal.soft); text(rc(qx + P(24), yy + P(18), qw - P(110), P(22)), L"Pulsar para hablar", 16, 600, pal.ink);
            text(rc(qx + P(24), yy + P(40), qw - P(110), P(20)), L"Mantén " + vkName(pttKey), 14, 400, pal.mut); sw(qx + qw - P(74), yy + P(24), pttOn, hh);
        }
        if (mt) button(qx + P(20), yy + P(4), om->val ? L"Activar sonido" : L"Silenciar sonido", L"omute", [om] { pop = 0; change({{om, !om->val}}, om->val ? L"Sonido activado" : L"Sonido en silencio"); }, 0, qw - P(40)), button(qx + P(20), yy + P(56), L"Volumen por app", L"mixer", [] { cat = L"Volumen"; go(L""); loadApps(); }, 0, qw - P(40));
    }
    if (!toast.text.empty()) {
        int bw = toast.undo ? measure(L"Deshacer", 15, 600).cx + P(30) : 0, kw = toast.keep ? measure(L"Mantener", 15, 600).cx + P(30) : 0, avail = CW - bw - kw - P(56), tw = min(avail, (int)measure(toast.text, 16, 400).cx + 2), th = max(P(44), (int)measure(toast.text, 16, 400, tw).cy), qw = tw + bw + kw + P(kw && bw ? 48 : 42), qh = th + P(16), qx = (W - qw) / 2, qy = H - qh - P(20); RECT q = rc(qx, qy, qw, qh); toastR = q; box(q, P(16), 0x222222); if (theme) edge(q, P(16), 0x555555); hit(q, L"toast", nullptr);
        int lh = measure(toast.text, 16, 400, tw).cy; text(rc(qx + P(20), qy + (qh - lh) / 2, tw, lh), toast.text, 16, 400, 0xFFFFFF, DT_WORDBREAK); int x = qx + qw - P(8);
        auto tb = [&](const wchar_t* n, const wchar_t* id, int w, bool k, bool fill) { if (!w) return; x -= w; RECT b = rc(x, qy + (qh - P(44)) / 2, w, P(44)); bool hh = hit(b, id, [k] { settle(k); }); box(b, P(10), fill ? 0xFFFFFF : hh ? 0x555555 : 0x3C3C3C); text(b, n, 15, 600, fill ? 0x222222 : 0xFFFFFF, DT_CENTER | DT_VCENTER); x -= P(6); };
        if (kw) { tb(L"Mantener", L"keep", kw, true, true); tb(L"Deshacer", L"undo", bw, false, false); } else tb(L"Deshacer", L"undo", bw, false, true);
    }
    onTop = false;
}
// ---------- Animación al actualizar ----------
static int upShow; static ULONGLONG upAt; static bool upFresh;   // upShow: 0 nada, 1 trabajando, 2 recién actualizada. upFresh: falta enseñarla
static const int UP_HOLD = 2300, UP_END = 2750, IN_HOLD = 760, IN_END = 1000; static int upHold() { return upShow == 3 ? IN_HOLD : UP_HOLD; } static int upEnd() { return upShow == 3 ? IN_END : UP_END; }   // 3: saludo corto al abrir
static float ease(float t) { t = max(0.f, min(1.f, t)); return 1 - (1 - t) * (1 - t) * (1 - t); }
static void upDraw(RECT r, float ms) {             // las letras suben una tras otra y las dos u, las sonrisas del logotipo, dan un salto
    float a = upShow > 1 ? 1 - ease((ms - upHold()) / (upEnd() - upHold())) : 1; if (upShow == 3) ms *= 2; gx::SolidBrush bg(gc(pal.bg, 255 * a)); gp->FillRectangle(&bg, (int)r.left, (int)r.top, (int)(r.right - r.left), (int)(r.bottom - r.top)); SetRectEmpty(&stageV); SetRectEmpty(&stageL); SetRectEmpty(&stageK); SetRectEmpty(&stageC); if (upShow > 1) SetRectEmpty(&hudV);
    float h = min(P(76) * 1.f, (r.right - r.left) * .16f), k = h / 61.25f, cx = (r.left + r.right) / 2.f, y = (r.top + r.bottom) / 2.f - h, x = cx - word(0, 0, 0, h, "dubhub", gc(0), gc(0)) / 2; const char* L[] = {"d", "u", "b", "h", "u", "b"}; static const float ADV[] = {56, 54, 55, 54, 54, 0};
    for (int i = 0; i < 6; i++) { float t = ease((ms - 90 * i) / 520), up = (1 - t) * 34 * S; if (*L[i] == 'u') { float j = upShow == 1 ? fmodf(max(0.f, ms - 900), 1400) - (i == 4 ? 220 : 0) : ms - 1050 - (i == 4 ? 140 : 0); if (j > 0 && j < 460) up -= sinf(j / 460 * 3.14159f) * 15 * S; } if (t > 0) word(gp, x, y + up, h, L[i], gc(pal.ink, 255 * t * a), gc(pal.hot, 255 * t * a)); x += ADV[i] * k; }
    float t = ease((ms - 650) / 450) * a; COLORREF ink = mix(pal.ink, pal.bg, (int)(255 * t)), mut = mix(pal.mut, pal.bg, (int)(255 * t)); int ty = y + h + P(30) + (int)((1 - ease((ms - 650) / 450)) * 12 * S), w = r.right - r.left; if (t <= .02f || upShow == 3) return;
    if (upShow == 2) { text(rc(r.left, ty, w, P(34)), L"Dubhub se actualizó", 22, 600, ink, DT_CENTER); text(rc(r.left, ty + P(36), w, P(26)), L"Ya tienes la " APPVER, 15, 400, mut, DT_CENTER); return; }
    int pc = updatePercent(); text(rc(r.left, ty, w, P(34)), pc < 100 ? L"Descargando la versión nueva" : L"Instalando", 22, 600, ink, DT_CENTER); text(rc(r.left, ty + P(36), w, P(26)), pc < 100 ? fmt(L"%d %%", pc) : wstring(L"Dubhub se abrirá solo en unos segundos"), 15, 400, mut, DT_CENTER);
    float bw = min(P(260) * 1.f, w * .7f), by = ty + P(78), bh = 5 * S; round(gp, cx - bw / 2, by, bw, bh, bh / 2, gc(pal.line)); if (pc > 1) round(gp, cx - bw / 2, by, max(bh, bw * pc / 100), bh, bh / 2, gc(pal.hot));
}
static void upStart(int kind) { BOOL on = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0); if (!on) { if (kind == 2) say(L"Dubhub se actualizó a la " APPVER); return; } if (kind == 3 && upShow) return; upShow = kind; upAt = GetTickCount64(); pop = 0; SetTimer(win, T_ANIM, 16, 0); inv(); }   // quien apaga las animaciones de Windows ve solo un aviso
static void upStop() { if (!upShow) return; upShow = 0; KillTimer(win, T_ANIM); inv(); }

static void draw(HDC d) {
    dc = d; gx::Graphics g(d); gp = &g; g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); hots.clear(); SetRectEmpty(&stageK); SetRectEmpty(&stageV); SetRectEmpty(&stageL); SetRectEmpty(&stageC); SetRectEmpty(&toastR); RECT all = {0, 0, W, H}; HBRUSH b = CreateSolidBrush(cr(pal.bg)); FillRect(d, &all, b); DeleteObject(b);
    int m = W < P(680) ? P(16) : P(36), CW = min(W - 2 * m, P(1280)), L = (W - CW) / 2; headH = bandH(CW); int y = headH - scrollY; const Prod* p = prod(page);
    float ut = upShow ? GetTickCount64() - upAt : 0; if (upShow > 1 && ut < upHold()) { upDraw(all, ut); gp = 0; return; } if (upShow == 1) { upDraw(rc(0, headH, W, H - headH), ut); contentH = 0; header(L, CW); gp = 0; return; }   // mientras tapa la ventana no se dibuja lo de abajo
    btnSeen = false; if (page == L"ajustes") settings(L, CW, y); else if (p) detail(*p, L, CW, y); else home(L, CW, y); btnLearn = btnSeen; contentH += scrollY; int mx = max(0, contentH - H); if (scrollY > mx) { scrollY = mx; inv(); }
    if (mx) { float vis = H - headH, k = vis * vis / (contentH - headH); round(gp, W - P(8), headH + (vis - k) * scrollY / mx, P(5), k, P(3), gc(pal.mut, 120)); } header(L, CW); if (upShow > 1) { hots.clear(); upDraw(all, ut); } gp = 0;
}

// ---------- Aparatos ----------
static int shape(const wstring& s, int other) { for (int i = 0; i < (int)(sizeof FORMAS / sizeof *FORMAS); i++) if (s == FORMAS[i]) return IMG_FORMA + i; return other; }
static wstring ownPic(const wstring& key) {        // mis-imagenes\<equipo>.png
    wstring s = appDir() + L"mis-imagenes\\"; for (wchar_t c : key) s += c < 128 ? isalnum(c) ? (wchar_t)tolower(c) : L'-' : c; return s + L".png";
}
static Prod make0(const ItemP& i); static Prod make(const ItemP& i) { Prod p = make0(i); wstring f = ownPic(p.key); if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES) { p.file = f; p.photo = 0; p.solo = true; p.gen = false; } return p; }
static Prod make0(const ItemP& i) {
    struct K { const wchar_t *m, *key, *name, *orig; int img; float h; }; static const K T[] = {{L"yeti", L"yeti", L"Blue Yeti", L"yeti", IMG_YETI, .9f}, {L"rog cetra", L"rog", L"ROG Cetra SpeedNova", L"cetra", IMG_ROG, .68f}, {L"wg400", L"cam", L"Game Factor WG400", L"wg400", IMG_CAM, .58f}, {L"zowie", L"monitor", L"Monitor ZOWIE XL", L"zowie-xl", IMG_MON, .74f}, {L"superlight", L"raton", L"G Pro X Superlight 2", L"gpx2", IMG_MOUSE, .58f}, {L"wooting two", L"teclado", L"Wooting Two HE", L"wooting2he", IMG_KEY, .62f}, {L"rtx 2070 super", L"gpu", L"RTX 2070 SUPER", L"rtx2070s", IMG_GPU, .66f}};
    Prod p; p.icon = i->group == G::Mic ? L"\uE720" : i->group == G::Out ? L"\uE767" : i->group == G::Cam ? L"\uE722" : i->group == G::Screen ? L"\uE7F4" : i->group == G::Mouse ? L"\uE962" : i->group == G::Keyboard ? L"\uE765" : L"\uE977";
    const wchar_t own[2] = {i->kind, 0}; const wchar_t* kinds = i->kind ? own : i->group == G::Mic ? L"mac" : i->group == G::Out ? L"amcp" : i->group == G::Cam ? L"c" : i->group == G::Screen ? L"p" : i->group == G::Mouse ? L"r" : i->group == G::Keyboard ? L"t" : L"";
    if (auto m = *kinds ? model(kinds, i->name, i->usb) : nullptr) {   // está en el catálogo
        p.key = p.name = m->name; p.own = m->kind == L'm'; p.solo = true; p.h = m->kind == L'm' ? .86f : m->kind == L'p' ? .74f : m->kind == L'a' ? .72f : m->kind == L't' ? .62f : .6f; p.icon = m->kind == L'a' ? L"\uE7F6" : m->kind == L'm' ? L"\uE720" : p.icon;
        p.shot = m->photo; if (!m->photo.empty()) { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring d = f; d = d.substr(0, d.rfind(L'\\')) + L"\\catalogo\\" + m->photo + L".png"; if (GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES) p.file = d; }
        if (p.file.empty()) p.photo = shape(i->shape.empty() ? m->shape : i->shape, m->kind == L'r' ? IMG_MOUSE : m->kind == L't' ? IMG_KEY : m->kind == L'a' ? IMG_HEAD : m->kind == L'p' ? IMG_MON : m->kind == L'c' ? shape(L"c_barra", 0) : IMG_MIC); return p; }   // sin foto propia en catalogo\, el modelo 3D de su forma
    for (auto& k : T) if (has(i->name, k.m)) { p.key = k.key; p.name = k.name; p.photo = k.img; p.h = k.h; p.orig = k.orig; if (auto b = gpuBrand(i); !b.empty() && b != L"EVGA") p.orig.clear(); p.own = p.photo == IMG_YETI; return p; }   // la foto de la 2070 SUPER es la de EVGA
    wstring n = i->name; size_t a = n.find(L'('), b = n.rfind(L')'); if ((i->group == G::Mic || i->group == G::Out) && a != wstring::npos && b > a) { wstring in = n.substr(a + 1, b - a - 1); n = has(in, L"High Definition Audio") ? n.substr(0, a) : in; } while (!n.empty() && n.back() == L' ') n.pop_back();
    p.key = p.name = n;
    p.gen = true; if (i->kind == L'b') { p.gen = false; p.solo = true; p.icon = L"\uE950"; p.photo = shape(L"b_placa", 0); p.h = .7f; if (has(n, L"Z690M-PLUS")) p.shot = L"z690mplus"; return p; } if (i->group == G::Ear) { p.gen = false; p.solo = true; p.photo = shape(i->shape, i->kind == L'r' ? shape(L"r_oficina", 0) : i->kind == L't' ? shape(L"t_oficina", 0) : i->kind == L'm' ? IMG_MIC : IMG_HEAD); p.h = i->kind == L'm' ? .86f : i->kind == L'a' ? .72f : .6f; return p; }
    p.photo = i->group == G::Mouse ? shape(L"r_oficina", 0) : i->group == G::Keyboard ? shape(L"t_oficina", 0) : i->group == G::Cam ? shape(L"c_barra", 0) : i->group == G::Screen ? IMG_MON : i->group == G::Mic ? IMG_MIC : i->group == G::Out ? shape(L"o_altavoz", 0) : i->group == G::Gpu ? IMG_GPU : 0;   // desconocido: el modelo de su tipo
    p.h = i->group == G::Mic ? .86f : i->group == G::Screen ? .74f : i->group == G::Gpu ? .66f : i->group == G::Keyboard ? .62f : .6f; if (i->group == G::Gpu && gpuBrand(i) == L"ASUS") for (auto& c : PAINT) if (c.rgb < 0 && gpuModel(i->name) == c.base) { p.shot = c.file; break; } return p;
}
static void autoPics(); static void adopt(vector<ItemP> l, bool audioOnly) {
    if (audioOnly) for (auto& i : items) if (i->group != G::Mic && i->group != G::Out) l.push_back(i);
    items = l; vector<Prod> ps; struct C { ItemP i; Prod p; }; vector<C> cs; for (auto& i : items) if (realMic(i)) cs.push_back({i, make(i)}); int best = -1; micItem = nullptr;
    for (auto& c : cs) { auto k = c.i->get(L"Principal"); bool on = k && k->val; int v = c.p.own * 4 + on * 2; if (v > best) best = v, micItem = c.i; }
    if (!micItem) { ItemP y = std::make_shared<Item>(); y->group = G::Mic; y->name = micLast.empty() ? wstring(L"Tu micrófono") : micLast; ps.push_back(make(y)); micKey = ps[0].key; } else if (micItem->name != micLast) { micLast = micItem->name; save(); }
    for (auto& i : items) { if (i->group >= G::Disk) continue; Prod n = make(i); if (i == micItem) { for (auto& o : items) if (o->group == G::Cam && make(o).key == n.key) { n = Prod(); n.icon = L"\uE720"; n.key = L"mic:" + make(o).key; n.name = L"Micrófono de la cámara"; break; } micKey = n.key; }   // el de una cámara se maneja aparte de la imagen
        Prod* f = 0; for (auto& p : ps) if (p.key == n.key) f = &p; if (!f) { ps.push_back(n); f = &ps.back(); } f->items.push_back(i); if (i->group >= G::Cam && i->group <= G::Keyboard && !f->solo) { auto l = f->items; *f = n; f->items = l; } }   // un monitor con sonido llega antes como bocina: manda lo que es
    for (auto& p : ps) if (p.gen && !p.get(G::Cam) && !p.get(G::Screen) && !has(p.name, L"mic")) for (auto& i : p.items) if (i->ears && (i->group == G::Out || i->group == G::Mic)) { p.photo = IMG_HEAD; p.h = .72f; p.icon = L"\uE7F6"; p.gen = false; p.solo = true; break; }   // micrófono y salida del mismo aparato: unos audífonos
    isYeti = false; for (auto& p : ps) if (p.key == micKey) { isYeti = p.photo == IMG_YETI; if (p.pic() && !isYeti) if (std::unique_ptr<gx::Bitmap> b{picture(p)}) p.iw = b->GetWidth(), p.ih = b->GetHeight(); }
    std::stable_sort(ps.begin(), ps.end(), [](const Prod& a, const Prod& b) { auto r = [](const Prod& p) { return p.key == micKey ? 0 : p.items[0]->kind == L'b' ? 7 : (!p.photo || p.gen) && !p.solo && !p.get(G::Mouse) && !p.get(G::Keyboard) && !p.get(G::Cam) && !p.get(G::Screen) ? 9 : p.get(G::Cam) ? 2 : p.get(G::Screen) ? 3 : p.get(G::Mouse) ? 4 : p.get(G::Keyboard) ? 5 : p.get(G::Gpu) ? 6 : 1; }; return r(a) < r(b); }); prods = ps; if (!page.empty() && page != L"ajustes" && !prod(page)) page = L"";
    cableId.clear(); for (auto n : {L"voicemeeter input", L"virtual cable", L"cable input"}) for (auto& i : items) if (i->group == G::Out && has(i->name, n)) cableId = i->id;   // gana «CABLE Input»; VB-CABLE trae también una salida de 16 canales
    auto y = mainMic(); wstring id = y ? y->id : L""; bool had = !micId.empty(), isNew = id != micId; static bool first = true; static wstring lastId, lastName; if (isNew && had) { bool gone = true; for (auto& i : items) if (i->id == lastId) gone = false; if (gone && y) { wstring t = lastName + L" se desconectó", m = L"Ahora Dubhub cuida " + micName() + L"."; if (IsWindowVisible(win)) say(t + L". " + m); else notify(t, m); } } if (y) lastId = id, lastName = micName();
    if (id != micId || first) { first = false; eng.stop(); micId = id; resetVoice(); post([id] { watchVolume(id, [] { ui([] { if (auto m = mainMic()) post([m] { readItem(m); ui([] { sync(); inv(); }); }); }); }); });
        if (id.empty()) { if (had && !IsWindowVisible(win)) { NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = win; n.uID = 1; n.uFlags = NIF_INFO; wcsncpy(n.szInfoTitle, (lastName + L" se desconectó").c_str(), 63); wcscpy(n.szInfo, L"Vuelve a conectarlo y se reactivará solo."); n.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &n); } post([] { wstring p = yetiProblem(); ui([p] { problem = p; inv(); }); }); } else problem.clear(); }
    if (isNew && autoMode >= 0 && !micId.empty()) autoApply(autoMode);   // el micrófono llegó con un modo automático en marcha
    filt = filterOn(micId); route(); sync(); inv(); if (!audioOnly) autoPics();
}
static void setFilter(bool on) {
    if (filtBusy || micId.empty()) return; filtBusy = true; eng.stop(); wstring id = micId; inv();
    std::thread([on, id] { int r = filterAsk(on, id); ui([on, r] { filtBusy = false; filt = filterOn(micId); if (filt) save(); say(r == 2 ? L"Sin tu permiso no cambié nada" : r ? L"No se pudo completar. Tu micrófono sigue como antes" : on ? L"Listo. Elige tu micrófono en Discord u OBS" : L"Filtro quitado. Todo quedó como antes"); rescan(false); inv(); }); }).detach();
}
static bool seen() { return win && IsWindowVisible(win) && !IsIconic(win); }
static void rescan(bool audioOnly) { if (scanning) return; scanning = true; inv(); post([audioOnly] { auto l = scan(audioOnly); ui([l, audioOnly] { scanning = false; ready = true; if (!audioOnly) { scanned = GetTickCount64(); fullScan = true; } adopt(l, audioOnly); static bool kept; if (!audioOnly && !kept) { kept = true; save(); } guardRefresh(); pttRefresh(); autoEval(); schedEval(); if (!scanned && seen()) rescan(false); }); }); }
static bool live() { return seen(); }   // el visor enseña tu voz en todas las pantallas
static void route() {                              // en segundo plano no se captura nada, salvo que envíes tu voz al cable virtual
    if (shot) return; { auto q = prod(page); auto c = q ? q->get(G::Cam) : ItemP(); if (!c || !seen()) camOn = false; if (camOn) cam.start(c->id, camFrame); else cam.stop(); auto k = q ? q->get(G::Keyboard) : ItemP(); if (k && k->save && !k->id.empty() && seen()) depth.start(k->id, [] { if (tab == 0) trGo(false); }); else depth.stop(); } bool cab = useCable && !cableId.empty(); if (page != micKey || !seen()) monOn = false; eng.route(monOn ? defaultOut() : L"", cab ? cableId : L""); bool need = !micId.empty() && (live() || cab); if (need && !eng.running && !eng.error) { resetVoice(); eng.start(micId); } else if (!need) { eng.stop(); if (hwMute) { hwMute = false; ui([] { sync(); inv(); }); } }   // sin escuchar no se sabe si sigue callado
    if (live()) SetTimer(win, T_METER, 33, 0); else KillTimer(win, T_METER);
}
static void go(const wstring& p) { page = p; tr.sig = 0; adding = false; openRule.clear(); tab = 0; pop = 0; scrollY = 0; pttPick = false; btnOpen = 0; if (btnPick) btnPick = 0, btnApply(); eng.error = 0; if (take) { eng.record(nullptr); take.reset(); result.clear(); fixDb = 0; stopWav(); } route(); if (auto q = prod(p)) { auto l = q->items; post([l] { for (auto& i : l) readItem(i); ui(inv); }); } inv(); }
static void beat() {
    if (camOn) { HDESK k = OpenInputDesktop(0, 0, DESKTOP_READOBJECTS); bool lock = !k; if (k) CloseDesktop(k); bool dead = cam.state == Camera::Opening && GetTickCount64() - cam.since > 8000; if (lock || dead) { camOn = false; route(); if (dead) cam.state = Camera::Fail; inv(); } else { auto q = prod(page); if (!q || !q->get(G::Cam)) { route(); inv(); } } }
    if (toast.end && GetTickCount64() > toast.end) { if (toast.revert) { settle(false); say(L"Volví a la frecuencia anterior"); } else { toast = Toast(); inv(); } }
    if (!seen() || drag) return; static int n; n++; vector<ItemP> l; if (n % 2 == 0) for (auto& i : items) if (i->group == G::Mic || i->group == G::Out || (i->group == G::Ear && ([&] { auto q = prod(page); return q ? q->get(G::Ear) == i && n % 4 == 0 : page.empty() && n % 20 == 0; }())) || (i->group == G::Gpu && (page == L"gpu" || (page.empty() && n % 10 == 0)))) l.push_back(i);
    auto sig = [] { wstring s; for (auto& i : items) for (auto& c : i->ctls) s += fmt(L"%d%ls|", c->val, c->text.c_str()); return s; };
    if (page.empty() && cat == L"Volumen" && n % 2 == 0) loadApps();
    if (auto q = prod(page)) if (auto r = ctl(q->get(G::Mouse), L"Receptor")) { if (r->val && !scanning) { r->val = 0; rescan(false); } else if (n % 4 == 0) l.push_back(q->get(G::Mouse)); }
    if (auto q = prod(page)) if (auto k = q->get(G::Keyboard)) if (k->save && n % 4 == 0) l.push_back(k);   // el perfil también se cambia con Fn   // el ratón despertó: se lee entero
    if (eng.error && n % 10 == 0) { eng.error = 0; route(); }   // el micrófono estaba ocupado: vuelve a intentarlo
    post([l, sig] { for (auto& i : l) readItem(i); ui([sig] { static wstring last; wstring s = sig(); if (s != last) { last = s; sync(); inv(); } }); });
}
// Con su botón el Yeti no manda silencio total: deja un ruido de -78 a -90 dB. Abierto, ni en silencio baja de -55.
// Se entra con la media de medio segundo y se sale con otro límite, para que el aviso no parpadee
static bool cutOff(float db) { static float mean = -60; static int loud; mean += .2f * (max(db, -100.f) - mean); loud = db > -70 ? loud + 1 : 0; if (loud >= 2) { mean = -60; return false; } return hwMute || mean < -78; }
static void meter() {
    if (eng.fresh.exchange(false)) { ULONGLONG n = GetTickCount64(); level = eng.rms; { auto p = prod(micKey); if (hwMute != (eng.direct && p && p->own && cutOff(level))) { hwMute = !hwMute; sync(); inv(); } } held = max(level, held - 1.2f); if (level > -100) alive = n; if (noise > -1) noise = min(level, -45.f); noise += (level < noise ? .2f : .002f) * (max(level, -90.f) - noise); if (level > max(-55.f, noise + 9)) { said = n; voice = voice < -150 ? level : voice + .08f * (level - voice); } if (eng.peak >= .985f) clipAt = n; }
    if (take && eng.recording()) { static int s; int q = (GetTickCount64() - recAt) / 1000; if (q >= 5) { eng.record(nullptr); Sleep(20); result = grade(*take, PROF[prof], fixDb); if (eqAfter) { eqAfter = false; int g[5]; if (matchVoice(take->raw, g)) eqSet(g, L"Ecualizador ajustado a tu voz"); else say(L"No te oí bien. Habla cerca durante los 5 segundos"); } inv(); } else if (q != s) { s = q; inv(); } }
    hudTick(); wstring s = judge(); if (s != cand) { cand = s; since = GetTickCount64(); } bool fast = s == L"muted" || s == L"button" || vstate == L"button" || s == L"gone" || s == L"fail" || vstate == L"muted" || vstate == L"gone" || vstate.empty(); if (s != vstate && (fast || GetTickCount64() - since > 500)) { vstate = s; inv(); return; }
    { static int last; waveStep(); bool b = hushed() && GetTickCount64() / 600 % 2; int sg = 0; for (float v : wave) sg = sg * 200 + (int)(v * 180); if (pop || IsRectEmpty(&stageV) || stageV.top < headH) return; if (b != blink) { blink = b; part(stageL); } if (sg != last) { last = sg; part(stageV); } }   // en silencio y sin voz no se redibuja nada
}

// ---------- Bandeja ----------
static HICON trayIcon(bool off, bool gone) { int n = GetSystemMetrics(SM_CXSMICON) * 2; gx::Bitmap b(n, n, PixelFormat32bppARGB); gx::Graphics g(&b); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); float k = n / 32.f; DWORD lt = 0, z = 4; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", RRF_RT_REG_DWORD, 0, &lt, &z); gx::Color c = gone ? gc(0x9A9A9A) : off ? gc(0xE8315D) : lt ? gc(0x222222) : gc(0xFFFFFF); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); badge(&g, n, c, gone || off ? c : gc(0xE8315D)); gx::Pen p(c, 3 * k); if (off || gone) { gx::Pen q(gx::Color(255, 0, 0, 0), 7 * k); g.SetCompositingMode(gx::CompositingModeSourceCopy); q.SetColor(gx::Color(0, 0, 0, 0)); g.DrawLine(&q, 4 * k, 3 * k, 28 * k, 29 * k); g.SetCompositingMode(gx::CompositingModeSourceOver); g.DrawLine(&p, 4 * k, 3 * k, 28 * k, 29 * k); } HICON i = 0; b.GetHICON(&i); return i; }
static bool trayOn; static void sync() {
    if (shot || !win) return; static int last = -1; bool gone = micId.empty(), off = hwMute || (pttOn ? !pttTalk : muted()); int k = gone * 2 + off + (pttOn ? 1000 + pttBlock * 1000 + pttKey * 10000 : 0) + prof * 4 + (autoMode + 1) * 16; if (trayOn && k == last) return; last = k; NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = win; n.uID = 1; n.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_SHOWTIP; n.uCallbackMessage = WM_TRAY; n.hIcon = trayIcon(off, gone); wcscpy(n.szTip, gone ? L"Sin micrófono" : pttOn ? (pttBlock ? wstring(L"En silencio") : L"Mantén " + vkName(pttKey) + L" para hablar").c_str() : off ? L"Micrófono en silencio" : autoMode >= 0 ? (wstring(L"Modo ") + MODES[autoMode][0] + L" por " + autoWhy).c_str() : fmt(L"Micrófono activo, perfil %ls", PROF[prof].name).c_str()); if (!trayOn) trayOn = Shell_NotifyIconW(NIM_ADD, &n); else Shell_NotifyIconW(NIM_MODIFY, &n); DestroyIcon(n.hIcon);
}
static void open() { ShowWindow(win, IsIconic(win) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(win); }
static void btnRun(int vk) { auto b = btnOf(vk); if (!b) return; if (b->act == B_Mute) toggleMute(); else if (b->act == B_Open) open(); else if (b->act == B_Mode) { setMode(((autoMode >= 0 ? autoMode : modeNow()) + 1) % 4); if (!seen() && toast.revert) open(); } else if (b->act == B_App && (INT_PTR)ShellExecuteW(0, L"open", b->path.c_str(), 0, 0, SW_SHOWNORMAL) <= 32) say(L"No pude abrir " + b->path.substr(b->path.rfind(L'\\') + 1)); }
static void menu() {
    HMENU m = CreatePopupMenu(), s = CreatePopupMenu(); int md = modeNow(); AppendMenuW(m, 0, 1, L"Abrir Dubhub"); AppendMenuW(m, micId.empty() ? MF_GRAYED : 0, 2, ((hushed() ? L"Activar micrófono" : L"Silenciar") + (hotkey ? L"\t" + keyName : L"")).c_str()); AppendMenuW(m, pttOn ? MF_CHECKED : 0, 5, L"Pulsar para hablar"); for (int i = 0; i < 4; i++) AppendMenuW(s, (autoMode >= 0 ? autoMode : md) == i ? MF_CHECKED : 0, 10 + i, MODES[i][0]); AppendMenuW(s, MF_SEPARATOR, 0, 0); AppendMenuW(s, autoUse ? MF_CHECKED : 0, 4, L"Cambio automático"); AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"Modo"); AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, 3, L"Salir"); SetMenuDefaultItem(m, 1, 0);
    POINT p; GetCursorPos(&p); SetForegroundWindow(win); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, win, 0); DestroyMenu(m); if (c == 1) open(); else if (c == 2) toggleMute(); else if (c == 4) setAutoUse(!autoUse); else if (c == 5) setPtt(!pttOn); else if (c == 3) { quitting = true; DestroyWindow(win); } else if (c >= 10) { setMode(c - 10); if (!seen() && toast.revert) open(); }
}

// ---------- Imagen de cada equipo ----------
static void picDone(bool ok) { dropTiles(); if (ok) { auto l = items; adopt(l, false); } say(ok ? L"Imagen cambiada" : L"No pude usar esa imagen. Prueba con una PNG o JPG, o cópiala y pégala aquí"); inv(); }
static bool picAuto = true, picBusy;
static void autoPics() {                           // la foto de cada modelo llega sola una vez; desde entonces sale del PC
    if (shot || !win || !picAuto || picBusy || photosUrl().empty()) return; vector<std::pair<wstring, wstring>> l; for (auto& p : prods) { wstring f = ownPic(p.key); if (!p.shot.empty() && p.file.empty() && photoMissing(p.shot, shotDir(), f)) l.push_back({p.shot, f}); if (p.photo) for (auto& n : origNames(p)) if (photoMissing(n, shotDir(), L"")) l.push_back({n, L""}); } if (l.empty()) return;
    picBusy = true; CreateDirectoryW((appDir() + L"mis-imagenes").c_str(), 0); wstring d = shotDir(); std::thread([l, d] { bool any = false; for (auto& x : l) any |= photoOnce(x.first, d, x.second); ui([any] { picBusy = false; if (any) { dropTiles(); auto l = items; adopt(l, false); } }); }).detach();
}
static int paintNow(const Prod& p) {                // cuál está puesta: la foto en uso es una copia exacta de la descargada. -1: una imagen tuya
    auto size = [](const wstring& f) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &d) ? (int)d.nFileSizeLow : 0; }; int z = size(ownPic(p.key)); if (!z) return 0; auto l = paints(p); for (int i = 0; i < (int)l.size(); i++) if (size(shotDir() + L"\\" + l[i]->file + L".png") == z) return i; return -1;
}
static void paintSet(const wstring& key, const Paint* c) {
    auto q = prod(key); if (!q || picBusy) return; wstring f = ownPic(key), d = shotDir(), n = c->file; if (n.empty() || q->orig == n) { DeleteFileW(f.c_str()); picDone(true); return; }   // el original vive en su propia carpeta
    if (photosUrl().empty() && !there(d + L"\\" + n + L".png")) { say(L"Las fotos no están disponibles en esta copia"); return; } picBusy = true; say(L"Preparando la foto…"); CreateDirectoryW((appDir() + L"mis-imagenes").c_str(), 0);
    std::thread([d, f, n] { bool ok = photoOnce(n, d, f); ui([ok] { picBusy = false; if (ok) picDone(true); else say(L"No pude descargar su foto. Prueba más tarde"); }); }).detach();
}
static void picMenu(const wstring& key) {
    auto q = prod(key); if (!q) return; wstring f = ownPic(key), name = q->name, of = origFile(*q); bool own = there(f), orig = !own && !of.empty() && there(of);
    HMENU m = CreatePopupMenu(); wstring web = photosUrl(); if (!web.empty() && !orig && !(q->shot.empty() && of.empty())) AppendMenuW(m, 0, 1, L"Descargar su foto"); AppendMenuW(m, 0, 2, L"Buscar su foto en internet"); AppendMenuW(m, 0, 3, L"Pegar la imagen copiada"); AppendMenuW(m, 0, 4, L"Elegir un archivo…"); if (own || orig) { AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, 5, L"Volver a la imagen de Dubhub"); }
    POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, win, 0); DestroyMenu(m); if (!c) return; CreateDirectoryW((appDir() + L"mis-imagenes").c_str(), 0);
    if (c == 1) { if (picBusy) return; picBusy = true; say(L"Preparando la foto…"); auto l = of.empty() ? vector<wstring>{q->shot} : origNames(*q); wstring d = shotDir(), to = of.empty() ? f : L""; std::thread([l, d, f, to] { bool ok = true; for (auto& n : l) ok &= photoOnce(n, d, to); if (ok && to.empty()) DeleteFileW(f.c_str()); ui([ok] { picBusy = false; if (ok) picDone(true); else say(L"No pude descargar su foto. Prueba más tarde o búscala en internet"); }); }).detach(); }
    if (c == 2) { wstring u = L"https://www.google.com/search?udm=2&q="; for (char x : u8(name)) u += isalnum((BYTE)x) ? wstring(1, x) : fmt(L"%%%02X", (BYTE)x); ShellExecuteW(0, L"open", u.c_str(), 0, 0, SW_SHOWNORMAL); say(L"Copia la foto que te guste y elige aquí «Pegar la imagen copiada»"); }
    if (c == 3) picDone(setPicture(win, L"", f));
    if (c == 4) { wchar_t b[MAX_PATH] = L""; OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = L"Imágenes\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif\0"; o.lpstrFile = b; o.nMaxFile = MAX_PATH; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (GetOpenFileNameW(&o)) picDone(setPicture(win, b, f)); }
    if (c == 5) { DeleteFileW(f.c_str()); if (orig) for (auto& n : origNames(*q)) MoveFileExW((shotDir() + L"\\" + n + L".png").c_str(), (shotDir() + L"\\" + n + L".quitada").c_str(), MOVEFILE_REPLACE_EXISTING);   // no se borra: si la vuelve a pedir no hace falta internet
        dropTiles(); auto l = items; adopt(l, false); inv(); }
}
// ---------- Versiones nuevas ----------
static bool upOn = true, upBusy; static long long upLast; static wstring upText; static shared_ptr<Update> upNew;
static bool idle() {                               // nadie está usando Dubhub, ni hay un juego o una presentación en pantalla completa
    QUERY_USER_NOTIFICATION_STATE q = QUNS_BUSY; SHQueryUserNotificationState(&q); return !seen() && !eng.running && !pttOn && !camOn && !filtBusy && !take && !toast.revert && q != QUNS_BUSY && q != QUNS_RUNNING_D3D_FULL_SCREEN && q != QUNS_PRESENTATION_MODE;
}
static void upInstall(bool byHand) {
    if (upBusy || !upNew) return; upBusy = true; upText = L"Descargando…"; inv(); auto u = upNew; if (byHand) upStart(1);
    std::thread([u, byHand] { HANDLE h = updateGet(*u); ui([h, byHand] {
        upBusy = false; if (!h) { upStop(); upNew.reset(); upText = L"No pude comprobar la descarga, así que no cambié nada"; inv(); return; }
        if (!byHand && !idle()) { CloseHandle(h); upText.clear(); return; }   // volviste a usarla: se deja para después
        save(); if (!updateRun(h, byHand)) { upStop(); upNew.reset(); upText = L"Windows no dejó abrir el instalador. Todo sigue igual"; } else upText = L"Actualizando…"; inv(); }); }).detach();
}
static void upCheck(bool byHand) {
    if (upBusy) return; upBusy = true; upText = L"Buscando…"; inv();
    std::thread([byHand] { auto u = std::make_shared<Update>(); Check c = updateCheck(*u); ui([u, c, byHand] {
        upBusy = false; upLast = time(0); save(); upNew = c == Check::New ? u : nullptr; upText = c == Check::New ? L"" : c == Check::Same ? L"Tienes la última versión" : c == Check::Offline ? L"No pude consultar GitHub. Lo intentaré mañana" : L"La respuesta no lleva la firma de Dubhub, así que no cambié nada"; inv(); if (upNew && !byHand && idle()) upInstall(false); }); }).detach();
}
static void upTick() { SetTimer(win, T_UPD, 30 * 60000, 0); if (!upOn || upBusy) return; long long t = time(0); if (upNew) { if (idle()) upInstall(false); } else if (t < upLast || t - upLast >= 86400) upCheck(false); }
static void askForm(bool device) { auto l = items; post([l, device] { wstring s = report(l); ui([s, device] { reportForm(win, device, s, S, [](const wstring& t) { say(t); }); }); }); }
static void tellUs(int x, int yy) {                // solo lleva las versiones; lo demás lo escribe la persona, y lo ve antes de enviarlo
    button(x, yy, L"Reportar un problema", L"bug", [] { if (!server().empty()) { askForm(false); return; } wstring u = L"https://github.com/Dubbxd/dubhub/issues/new?template=bug.yml&windows="; for (char c : u8(versions())) u += isalnum((BYTE)c) ? wstring(1, c) : fmt(L"%%%02X", (BYTE)c); ShellExecuteW(0, L"open", u.c_str(), 0, 0, SW_SHOWNORMAL); });
}
static int picRow(int x, int yy, int ww) {
    if (photosUrl().empty()) return yy; bool h = hit(rc(x, yy, ww, P(44)), L"picauto", [] { picAuto = !picAuto; save(); autoPics(); }); text(rc(x, yy, ww - P(60), P(44)), L"Descargar las fotos de mis equipos", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), picAuto, h); yy += P(46);
    return yy + text(rc(x, yy, ww, P(60)), L"Cada foto se descarga una sola vez y se queda en tu PC.", 14, 400, pal.mut, DT_WORDBREAK) + P(12);
}
static int upCard(int x, int yy, int ww) {
    text(rc(x, yy, ww, P(26)), L"Dubhub " APPVER, 16, 600, pal.ink); yy += P(28); if (!updatable()) { yy += text(rc(x, yy, ww, P(60)), L"Esta copia no se actualiza sola porque no se puso con el instalador.", 14, 400, pal.mut, DT_WORDBREAK) + P(12); yy = picRow(x, yy, ww); tellUs(x, yy); return yy + P(66); }
    wstring s = !upText.empty() ? upText : upNew ? L"Hay una versión nueva: " + upNew->name : upLast ? L"Última revisión: " + [] { time_t t = upLast; wchar_t b[40] = L""; if (auto l = localtime(&t)) wcsftime(b, 40, L"%d/%m/%Y, %H:%M", l); return wstring(b); }() : L"Aún no se ha buscado";
    yy += text(rc(x, yy, ww, P(60)), s, 14, 400, pal.mut, DT_WORDBREAK) + P(8); bool h = hit(rc(x, yy, ww, P(44)), L"updon", [] { upOn = !upOn; save(); }); text(rc(x, yy, ww - P(60), P(44)), L"Actualizar automáticamente", 16, 400, pal.ink, DT_VCENTER); sw(x + ww - P(48), yy + P(8), upOn, h); yy += P(46);
    yy += text(rc(x, yy, ww, P(90)), L"Una vez al día pregunta a GitHub si hay una versión nueva y la instala cuando no estás usando Dubhub. No envía datos de tu equipo.", 14, 400, pal.mut, DT_WORDBREAK) + P(12); yy = picRow(x, yy, ww);
    int b = 0; if (upNew && !upBusy) b = button(x, yy, L"Actualizar ahora", L"updnow", [] { upInstall(true); }, 1); else b = button(x, yy, L"Buscar ahora", L"updnow", [] { upCheck(true); }); tellUs(x + b + P(8), yy); return yy + P(66);
}

// ---------- Configuración ----------
static wstring appDir() { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring s = f; return s.substr(0, s.rfind(L'\\') + 1); }
static wstring cfg() { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring s = f; return s.substr(0, s.rfind(L'\\') + 1) + L"config.txt"; }
static std::string u8(const wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), 0, 0, 0, 0); std::string r(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), &r[0], n, 0, 0); return r; }
static void save() {
#ifdef PRUEBA
    if (!_wgetenv(L"GUARDA")) return;   // las pruebas nunca tocan tus ajustes
#endif
   
    if (shot) return; sheet(); int p = baseProf >= 0 && prof == autoMode ? baseProf : prof; if (FILE* f = _wfopen(cfg().c_str(), L"w")) { fprintf(f, "perfil=%d\ncolor=%d\ntema=%d\ncable=%d\naviso=%d\nauto=%d\nsilencio=%d\npulsar=%d\ntecla=%d\n", p, skin, theme, useCable, told, autoUse, autoHush, pttOn, pttKey); fprintf(f, "actualizar=%d\nrevisado=%lld\nfotos=%d\n", upOn, upLast, picAuto); if (!upFresh) fprintf(f, "version=%s\n", u8(APPVER).c_str()); for (auto& b : btns) fprintf(f, "boton=%d|%d|%d|%s\n", b.vk, b.act, b.key, u8(b.path).c_str()); if (tema.on) fprintf(f, "colores=%d,%d,%d,%d,%d,%d,%d\n", tema.tres, tema.h[0], tema.s[0], tema.h[1], tema.s[1], tema.h[2], tema.s[2]); fprintf(f, "ecualizador=%d\nruido=%d\n", eqOn, noiseCut); if (ml.mode >= 0) fprintf(f, "micluz=%d,%d,%d,%d,%d,%d\n", ml.mode, ml.hue[0], ml.sat[0], ml.hue[1], ml.sat[1], ml.lv); { bool any = brandMem[7] != 345100; for (int i = 0; i < 9; i++) any |= i != 7 && brandMem[i] >= 0; if (any) { fprintf(f, "marcas="); for (int i = 0; i < 9; i++) fprintf(f, i ? ",%d" : "%d", brandMem[i].load()); fprintf(f, "\n"); } } for (auto& m : recalled()) fprintf(f, "recuerda=%s|%d\n", u8(m.first).c_str(), m.second); if (lzFx >= 0) fprintf(f, "luz=%d\nluztono=%d\nluzcolor=%d\nluznivel=%d\n", lzFx, lzHue, lzSat, lzLv); for (int i = 0; i < 3; i++) fprintf(f, "eq%d=%d,%d,%d,%d,%d\n", i, eqv[i][0], eqv[i][1], eqv[i][2], eqv[i][3], eqv[i][4]); if (schedLv(0)->val >= 0) fprintf(f, "horario=%d\ndia=%d,%d\nnoche=%d,%d\nturno=%d\n", sched, schedAt[0], schedLv(0)->val, schedAt[1], schedLv(1)->val, schedDone); for (auto& o : pttOpen) fprintf(f, "abrir=%s\n", u8(o).c_str()); for (auto& i : items) if (i->group == G::Screen) { auto c = screenCaps(i->name); if (!c.empty() && c.size() < 850) fprintf(f, "pantalla=%s|%s\n", u8(i->name).c_str(), c.c_str()); } if (!micLast.empty()) fprintf(f, "ultimo=%s\n", u8(micLast).c_str()); for (auto& r : rules) fprintf(f, "%s=%d%s\n", u8((r.custom ? L"app|" : L"regla|") + r.key).c_str(), r.mode, r.custom ? ("|" + u8(r.label)).c_str() : ""); fclose(f); }
}
void brandNote() { ui([] { save(); }); }
static void load() {
    if (FILE* f = _wfopen(cfg().c_str(), L"r")) { upFresh = updatable(); char b[1024]; vector<Rule> mine; while (fgets(b, 1024, f)) {
        wchar_t w[1024]; if (!MultiByteToWideChar(CP_UTF8, 0, b, -1, w, 1024)) continue; wstring l = w; while (!l.empty() && l.back() < 32) l.pop_back(); size_t e = l.find(L'='); if (e == wstring::npos) continue; wstring k = l.substr(0, e); int v = _wtoi(l.c_str() + e + 1);
        if (k == L"perfil") prof = max(0, min(2, v)); if (k == L"color") skin = max(0, min(2, v)); if (k == L"tema") theme = v == 1; if (k == L"cable") useCable = v; if (k == L"aviso") told = v; if (k == L"auto") autoUse = v; if (k == L"silencio") autoHush = v; if (k == L"actualizar") upOn = v; if (k == L"fotos") picAuto = v; if (k == L"version") upFresh = l.substr(e + 1) != APPVER; if (k == L"revisado") upLast = _wtoi64(l.c_str() + e + 1); if (k == L"ecualizador") eqOn = v; if (k == L"ruido") noiseCut = max(0, min(2, v)); if (k.size() == 3 && k[0] == 'e' && k[1] == 'q' && k[2] >= '0' && k[2] < '3') { const wchar_t* q = l.c_str() + e + 1; for (int i = 0; i < 5; i++) { eqv[k[2] - '0'][i] = max(-12, min(12, _wtoi(q))); while (*q && *q != L',') q++; if (*q) q++; } } if (k == L"micluz") { int q[6]; if (swscanf(l.c_str() + e + 1, L"%d,%d,%d,%d,%d,%d", q, q + 1, q + 2, q + 3, q + 4, q + 5) == 6) { ml.mode = max(0, min(2, q[0])); for (int z = 0; z < 2; z++) ml.hue[z] = max(0, min(359, q[1 + 2 * z])), ml.sat[z] = q[2 + 2 * z] ? 100 : 0; ml.lv = max(5, min(100, q[5])); } } if (k == L"colores") { int q[7]; if (swscanf(l.c_str() + e + 1, L"%d,%d,%d,%d,%d,%d,%d", q, q + 1, q + 2, q + 3, q + 4, q + 5, q + 6) == 7) { tema.on = true; tema.tres = q[0]; for (int z = 0; z < 3; z++) tema.h[z] = max(0, min(359, q[1 + 2 * z])), tema.s[z] = q[2 + 2 * z] ? 100 : 0; } } if (k == L"marcas") { static const int TOP[9] = {2, 100, 3, 20, 60, 0x84, 5, 359100, 359100}; const wchar_t* q = l.c_str() + e + 1; for (int i = 0; i < 9 && *q; i++) { brandMem[i] = max(i == 7 ? 0 : -1, min(TOP[i], _wtoi(q))); while (*q && *q != L',') q++; if (*q) q++; } } if (k == L"recuerda") { size_t q = l.rfind(L'|'); if (q != wstring::npos && q > e) recall(l.substr(e + 1, q - e - 1), max(-1, min(360000, _wtoi(l.c_str() + q + 1))), false); } if (k == L"luz") lzFx = max(0, min(4, v)); if (k == L"luztono") lzHue = max(0, min(359, v)); if (k == L"luzcolor") lzSat = v ? 100 : 0; if (k == L"luznivel") lzLv = max(5, min(100, v)); if (k == L"pantalla") { size_t q = l.find(L'|'); if (q != wstring::npos) knowScreen(l.substr(e + 1, q - e - 1), u8(l.substr(q + 1))); } if (k == L"pulsar") pttOn = v; if (k == L"horario") sched = v; if (k == L"turno") schedDone = v; if (k == L"dia" || k == L"noche") { size_t q = l.find(L','); if (q != wstring::npos) { int i = k == L"noche"; schedAt[i] = max(0, min(1439, v)); schedLv(i)->val = max(0, min(100, _wtoi(l.c_str() + q + 1))); } } if (k == L"tecla" && v > 2 && v < 255) pttKey = v; if (k == L"abrir") pttOpen.push_back(l.substr(e + 1)); if (k == L"ultimo") micLast = l.substr(e + 1); v = max(-1, min(3, v));
        if (k == L"boton") { Btn q; int n = 0; if (swscanf(l.c_str() + e + 1, L"%d|%d|%d|%n", &q.vk, &q.act, &q.key, &n) == 3 && n && btnTrigger(q.vk) && q.act > 0 && q.act <= B_Key && (q.act != B_Key || btnTarget(q.key)) && !btnOf(q.vk)) { q.path = l.substr(e + 1 + n); if (q.act != B_App || !q.path.empty()) btns.push_back(q); } }
        if (k.find(L"regla|") == 0) for (auto& r : rules) if (r.key == k.substr(6)) r.mode = v; if (k.find(L"app|") == 0) { size_t q = l.find(L'|', e); k = k.substr(4); mine.push_back({k, k + L";", q == wstring::npos ? k : l.substr(q + 1), v, true}); } }
        fclose(f); rules.insert(rules.begin(), mine.begin(), mine.end()); }
    eqLoad(); eng.prof = prof; eng.clean = noiseCut; sheet();
}

// ---------- Ventana ----------
static Hot* at(int x, int y) { POINT p = {x, y}; for (int i = hots.size() - 1; i >= 0; i--) if (PtInRect(&hots[i].r, p) && (hots[i].top || y >= headH)) return &hots[i]; return 0; }
static void turn(int x, int y, bool first) {        // girar: el valor sigue el ángulo del ratón alrededor de la rueda
    float dx = x - dialC.x, dy = y - dialC.y, a = atan2f(dy, dx) * 57.2958f; if (first) { dialV = drag->val; dialA = a; return; } if (hypotf(dx, dy) < P(6)) return; float d = a - dialA; if (d > 180) d -= 360; if (d < -180) d += 360; dialA = a; dialV = max((float)drag->min, min((float)drag->max, dialV + d * (drag->max - drag->min) / 270)); int v = (int)lroundf(dialV); if (v != drag->val) { put(drag, v); inv(); }
}
static bool dialOn; static void slide(int x, int y) { if (drag->name == L"Teclas") { brush(x, y); return; } if (dialOn) { turn(x, y, false); return; } bool up = dragR.bottom - dragR.top > dragR.right - dragR.left; float f = up ? (dragR.bottom - P(14) - y) / (float)max(1L, dragR.bottom - dragR.top - P(28)) : (x - dragR.left - P(14)) / (float)max(1L, dragR.right - dragR.left - P(28)); f = max(0.f, min(1.f, f)); auto c = drag; int v = c->min + (int)lroundf(f * (c->max - c->min) / c->step) * c->step; v = max(c->min, min(c->max, v)); if (c->name == L"Balance" && abs(v) < 5) v = 0; if (v != c->val) { put(c, v); inv(); } }
static CtlP autoOf(const CtlP& c) { auto n = c->name == L"Balance de blancos" ? L"Balance de blancos automático" : c->name == L"Exposición" ? L"Exposición automática" : nullptr; if (n) for (auto& i : items) if (i->get(c->name.c_str()) == c) return i->get(n); return nullptr; }
static void slid(const CtlP& c, int old) { if (c == tmCtl()) { save(); return; } if (c->name == L"Teclas") { painted(L"Teclas pintadas"); return; } if (c == lzCtl(0) || c == lzCtl(1) || c == mlCtl(0) || c == mlCtl(1) || c == kcCtl(0) || c == kcCtl(1)) return; if (auto a = c->val != old ? autoOf(c) : nullptr) if (a->val) { a->val = 0; say(c->name + L": " + rangeText(c), [c, a, old] { put(c, old); put(a, 1); inv(); }); return; }   // moverlo a mano apaga el automático; deshacer lo devuelve
    if (c->val != old) say(c->name + L": " + rangeText(c), [c, old] { put(c, old); inv(); }); }
static void trim() { dropIcons(); dropTiles(); dropFonts(); hots.clear(); hots.shrink_to_fit(); SetTimer(win, T_TRIM, 800, 0); }
// ---------- Aviso "estás en silencio": flota sobre la app o el juego sin quitarle el teclado ----------
static HWND bar; static wstring barMic, barApp; static ULONGLONG barAt; static int barHot;
static void barDraw(HDC d, int w, int h) {
    HDC od = dc; auto* og = gp; dc = d; { gx::Graphics g(d); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gp = &g; box(rc(0, 0, w, h), 0, 0x222222); box(rc(P(16), P(16), P(44), P(44)), P(22), 0xE0214F); icon(rc(P(16), P(16), P(44), P(44)), L"\uE720", 20, 0xFFFFFF);
    gx::Pen q(gc(0xE0214F), 6 * S), p(gc(0xFFFFFF), 2 * S); g.DrawLine(&q, P(28), P(28), P(49), P(49)); g.DrawLine(&p, P(28), P(28), P(49), P(49));
    text(rc(P(74), P(15), P(190), P(24)), L"Estás en silencio", 17, 600, 0xFFFFFF); text(rc(P(74), P(39), P(190), P(20)), barApp == L"otra app" ? wstring(L"Hablas, pero no te oyen") : barApp + L" no te oye", 14, 400, 0xC4C4C4);
    RECT b = rc(w - P(210), P(16), P(150), P(44)); box(b, P(12), barHot == 1 ? 0xE4E4E4 : 0xFFFFFF); text(b, L"Activar micrófono", 15, 600, 0x222222, DT_CENTER | DT_VCENTER); if (barHot == 2) box(rc(w - P(52), P(18), P(40), P(40)), P(20), 0x444444); icon(rc(w - P(52), P(18), P(40), P(40)), L"\uE711", 13, 0xFFFFFF); g.Flush(gx::FlushIntentionSync); } dc = od; gp = og;
}
static void barHide() { if (!bar) return; HWND b = bar; bar = 0; DestroyWindow(b); if (!seen()) trim(); }
static LRESULT CALLBACK barProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    RECT r; GetClientRect(h, &r); int x = (short)LOWORD(l), on = x > r.right - P(56) ? 2 : x > r.right - P(214) ? 1 : 0;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_SETCURSOR: SetCursor(LoadCursorW(0, barHot ? IDC_HAND : IDC_ARROW)); return 1;
    case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(h, &p), md = CreateCompatibleDC(d); HBITMAP b = CreateCompatibleBitmap(d, r.right, r.bottom); HGDIOBJ o = SelectObject(md, b); barDraw(md, r.right, r.bottom); BitBlt(d, 0, 0, r.right, r.bottom, md, 0, 0, SRCCOPY); SelectObject(md, o); DeleteObject(b); DeleteDC(md); EndPaint(h, &p); return 0; }
    case WM_MOUSEMOVE: if (on != barHot) { barHot = on; InvalidateRect(h, 0, 0); TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: barHot = 0; InvalidateRect(h, 0, 0); return 0;
    case WM_TIMER: if (!barHot) barHide(); return 0;
    case WM_LBUTTONUP: if (on == 1) { for (auto& i : items) if (i->id == barMic) if (auto c = i->get(L"Silenciado")) { put(c, 0); sync(); inv(); } } else if (on == 2) barAt = 0, guardHush(); if (on) barHide(); return 0;   // la X calla el aviso hasta que actives el micrófono
    }
    return DefWindowProcW(h, m, w, l);
}
static void barShow(const wstring& mic, const wstring& app) {
    if (bar || (barAt && GetTickCount64() - barAt < 30000)) return; barAt = GetTickCount64(); barMic = mic; barApp = app; barHot = 0; static bool reg = false; if (!reg) { reg = true; WNDCLASSW c = {}; c.lpfnWndProc = barProc; c.hInstance = inst; c.lpszClassName = L"DubhuvAviso"; RegisterClassW(&c); }
    HWND f = GetForegroundWindow(); MONITORINFO mi = {}; mi.cbSize = sizeof mi; GetMonitorInfoW(MonitorFromWindow(f ? f : win, MONITOR_DEFAULTTOPRIMARY), &mi); int w = P(490), h = P(76); RECT a = mi.rcWork;
    bar = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"DubhuvAviso", L"Estás en silencio", WS_POPUP, (a.left + a.right - w) / 2, a.top + P(24), w, h, 0, 0, inst, 0); int round2 = 2; DwmSetWindowAttribute(bar, 33, &round2, 4); ShowWindow(bar, SW_SHOWNOACTIVATE); SetTimer(bar, 1, 7000, 0);
}
static void barWatch() { guard(autoHush && !pttOn, [](wstring mic, wstring app) { ui([=] { if (!mic.empty()) barShow(mic, app); else { barHide(); for (auto& i : items) if (i->id == barMic) if (auto c = i->get(L"Silenciado")) post([c] { bool off = true; try { off = c->read().v; } catch (Err&) {} if (!off) ui([] { barAt = 0; }); }); } }); }); if (!autoHush || pttOn) barHide(); }
static void pttRun() { ptt(pttKey, pttOpen, [](bool t, vector<wstring> o) { ui([=] { if (!pttOn) return; pttTalk = t; if (o != pttOpen) { pttOpen = o; save(); } if (auto m = mainMic()) if (auto c = m->get(L"Silenciado")) c->val = !t; sync(); inv(); }); }); }
static void setPtt(bool on) {
    if (on == pttOn) return; pttTalk = false; pttPick = false; if (on) { for (auto& s : snaps) if (s.name == L"Silenciado") s.name.clear(); pttBlock = false; pttOn = true; pttRun(); say(L"Mantén " + vkName(pttKey) + L" para hablar"); }
    else { ptt(0, {}, nullptr); pttOn = false; pttOpen.clear(); say(pttBlock ? L"Pulsar para hablar desactivado. Sigues en silencio" : L"Pulsar para hablar desactivado. Tus micrófonos vuelven a estar como antes"); for (auto& i : items) if (i->group == G::Mic) post([i] { readItem(i); ui([] { sync(); inv(); }); }); }
    save(); barWatch(); sync(); inv();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (pttPick && (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_XBUTTONDOWN || m == WM_MBUTTONDOWN)) {
        int k = m == WM_MBUTTONDOWN ? VK_MBUTTON : m == WM_XBUTTONDOWN ? (HIWORD(w) == 1 ? VK_XBUTTON1 : VK_XBUTTON2) : (int)w; bool ext = l >> 24 & 1; if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) { if (k == VK_CONTROL) k = ext ? VK_RCONTROL : VK_LCONTROL; if (k == VK_MENU) k = ext ? VK_RMENU : VK_LMENU; if (k == VK_SHIFT) k = MapVirtualKeyW(l >> 16 & 0xFF, MAPVK_VSC_TO_VK_EX); }
        pttPick = false; if (k != VK_ESCAPE && k != VK_LWIN && k != VK_RWIN) { if (btnOf(k)) { say(L"Esa tecla ya tiene otra función en Botones"); inv(); return 0; } pttKey = k; save(); if (pttOn) pttRun(); say(L"Tu tecla para hablar es " + vkName(k)); } sync(); inv(); return 0;
    }
    if ((btnPick || btnSeen) && !pttPick && (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_XBUTTONDOWN || m == WM_MBUTTONDOWN)) {
        int k = m == WM_MBUTTONDOWN ? VK_MBUTTON : m == WM_XBUTTONDOWN ? (HIWORD(w) == 1 ? VK_XBUTTON1 : VK_XBUTTON2) : (int)w; if (btnKey(k)) return 0;
    }
    switch (m) {
    case WM_UI: { std::unique_ptr<std::function<void()>> f((std::function<void()>*)l); (*f)(); return 0; }
    case WM_ERASEBKGND: return 1;
    // sin barra de Windows: se quita solo el borde de arriba y se conservan sombra, bordes para estirar y acoplar a los lados
    case WM_NCCALCSIZE: if (w) { auto& r = ((NCCALCSIZE_PARAMS*)l)->rgrc[0]; LONG top = r.top; LRESULT q = DefWindowProcW(h, m, w, l); if (q) return q; UINT dpi = GetDpiForWindow(h); r.top = top + (IsZoomed(h) ? GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi) : 0); return 0; } break;
    case WM_NCHITTEST: { LRESULT q = DefWindowProcW(h, m, w, l); if (q != HTCLIENT) return q; POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &p); Hot* k = at(p.x, p.y); if (k && k->id == L"wmax") return HTMAXBUTTON; if (!IsZoomed(h) && p.y < P(6)) return p.x < P(12) ? HTTOPLEFT : p.x > W - P(12) ? HTTOPRIGHT : HTTOP; return !k && !pop && p.y < headH ? HTCAPTION : HTCLIENT; }
    case WM_NCMOUSEMOVE: { wstring n = w == HTMAXBUTTON ? L"wmax" : L""; if (n != hover) { hover = n; inv(); } if (!n.empty()) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE | TME_NONCLIENT, h, 0}; TrackMouseEvent(&t); } break; }
    case WM_NCMOUSELEAVE: if (hover == L"wmax") { hover.clear(); inv(); } break;
    case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK: if (w == HTMAXBUTTON) return 0; break;
    case WM_NCLBUTTONUP: if (w == HTMAXBUTTON) { ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE); return 0; } break;
    case WM_SIZE: if (w != SIZE_MINIMIZED) { W = LOWORD(l); H = HIWORD(l); inv(); } route(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = {P(420), P(520)}; return 0;
    case WM_DPICHANGED: { S = LOWORD(w) / 96.f; dropFonts(); dropTiles(); RECT* r = (RECT*)l; SetWindowPos(h, 0, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_PAINT: {
        PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT r = p.rcPaint; bool sb = !IsRectEmpty(&stageV) && EqualRect(&r, &stageV) && !pop, st = sb || (!IsRectEmpty(&stageL) && EqualRect(&r, &stageL) && !pop), part = st, sc = !IsRectEmpty(&stageC) && EqualRect(&r, &stageC) && !pop && stageC.top >= headH, sk = !IsRectEmpty(&stageK) && EqualRect(&r, &stageK) && !pop && stageK.top >= headH, sh = !IsRectEmpty(&hudV) && EqualRect(&r, &hudV); if (sc || sk || sh) part = true; int bw = part ? r.right - r.left : W, bh = part ? r.bottom - r.top : H;
        if (bw > 0 && bh > 0) { HDC md = CreateCompatibleDC(d); HBITMAP b = CreateCompatibleBitmap(d, bw, bh); HGDIOBJ o = SelectObject(md, b); if (sc) { RECT q = {0, 0, bw, bh}; HBRUSH k = CreateSolidBrush(cr(pal.bg)); FillRect(md, &q, k); DeleteObject(k); drawCam(md, q); if (!IsRectEmpty(&toastR)) ExcludeClipRect(d, toastR.left, toastR.top, toastR.right, toastR.bottom); BitBlt(d, r.left, r.top, bw, bh, md, 0, 0, SRCCOPY); } else if (sk || sh) { dc = md; gx::Graphics g(md); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gp = &g; RECT q = {0, 0, bw, bh}; HBRUSH k = CreateSolidBrush(cr(pal.bg)); FillRect(md, &q, k); DeleteObject(k); if (sh) hudVoice(q); else drawTrig(q); g.Flush(gx::FlushIntentionSync); if (!IsRectEmpty(&toastR)) ExcludeClipRect(d, toastR.left, toastR.top, toastR.right, toastR.bottom); BitBlt(d, r.left, r.top, bw, bh, md, 0, 0, SRCCOPY); } else if (part) { dc = md; gx::Graphics g(md); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gp = &g; { RECT q = {0, 0, bw, bh}; HBRUSH k = CreateSolidBrush(cr(pal.bg)); FillRect(md, &q, k); DeleteObject(k); drawStage({stage.left - r.left, stage.top - r.top, stage.right - r.left, stage.bottom - r.top}, false, sb); if (sb && !theme) { int c = (stage.left + stage.right) / 2; ExcludeClipRect(d, c - stageIn, r.top, c + stageIn, r.bottom); } } gp = 0; if (!IsRectEmpty(&toastR)) ExcludeClipRect(d, toastR.left, toastR.top, toastR.right, toastR.bottom); BitBlt(d, r.left, r.top, bw, bh, md, 0, 0, SRCCOPY); } else { draw(md); BitBlt(d, 0, 0, W, H, md, 0, 0, SRCCOPY); } SelectObject(md, o); DeleteObject(b); DeleteDC(md); } EndPaint(h, &p); return 0; }
    case WM_MOUSEMOVE: { int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l); if (drag) { slide(x, y); return 0; } Hot* k = at(x, y); wstring n = k ? k->id : L""; if (n != hover) { hover = n; inv(); TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: if (!hover.empty()) { hover.clear(); inv(); } return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); Hot* k = at(p.x, p.y); SetCursor(LoadCursorW(0, (LPCWSTR)(k && (k->act || k->slide) ? IDC_HAND : IDC_ARROW))); return 1; } break;
    case WM_LBUTTONDOWN: { if (upShow > 1) { upStop(); return 0; } keys = false; int x = GET_X_LPARAM(l); Hot* k = at(x, GET_Y_LPARAM(l)); if (k && k->slide) { drag = k->slide; dragR = k->r; dragOld = drag->val; SetCapture(h); dialOn = k->id == L"ydial"; focus = k->id; if (dialOn) turn(x, GET_Y_LPARAM(l), true); else slide(x, GET_Y_LPARAM(l)); } else if (k && k->act) { focus = k->id; auto f = k->act; bool seg = k->id.find(L"seg") == 0; if (pop && !k->top && !seg) pop = 0; else f(); } else if (pop && !(k && k->id == L"pop")) pop = 0; inv(); return 0; }
    case WM_LBUTTONUP: case WM_CAPTURECHANGED: if (drag) { auto c = drag; drag.reset(); if (m == WM_LBUTTONUP) ReleaseCapture(); slid(c, dragOld); } return 0;
    case WM_MOUSEWHEEL: { POINT q = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &q); Hot* k = at(q.x, q.y); if (k && k->id == L"ydial" && !drag) { if (auto c = ctl(mainMic(), L"Volumen")) { put(c, max(c->min, min(c->max, c->val + GET_WHEEL_DELTA_WPARAM(w) * 2 / 120))); inv(); } return 0; } scrollY = max(0, min(max(0, contentH - H), scrollY - GET_WHEEL_DELTA_WPARAM(w) * P(90) / 120)); inv(); return 0; }
    case WM_KEYDOWN: {
        int i = -1; for (size_t k = 0; k < hots.size(); k++) if (hots[k].id == focus) i = k;
        if (w == VK_ESCAPE) { if (pop) pop = 0; else if (!page.empty()) go(L""); } else if (w == VK_TAB && !hots.empty()) { bool back = GetKeyState(VK_SHIFT) < 0; int n = hots.size(); keys = true; if (i < 0) i = back ? 0 : n - 1; for (int t = 0; t < n; t++) { i = (i + (back ? n - 1 : 1)) % n; if (hots[i].act || hots[i].slide) break; } focus = hots[i].id; RECT r = hots[i].r; if (!hots[i].top) { if (r.top < headH + P(20)) scrollY = max(0L, scrollY + r.top - headH - P(20)); else if (r.bottom > H - P(20)) scrollY += r.bottom - H + P(20); } }
        else if ((w == VK_RETURN || w == VK_SPACE) && i >= 0 && hots[i].act) { keys = true; auto f = hots[i].act; f(); } else if (i >= 0 && hots[i].slide && (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN)) { auto c = hots[i].slide; int o = c->val, st = max(c->step, (c->max - c->min) / 50); put(c, max(c->min, min(c->max, o + (w == VK_RIGHT || w == VK_UP ? st : -st)))); slid(c, o); }
        else if (w == VK_NEXT || w == VK_PRIOR || w == VK_DOWN || w == VK_UP) scrollY = max(0, min(max(0, contentH - H), scrollY + (w == VK_NEXT ? H - headH - P(40) : w == VK_PRIOR ? headH + P(40) - H : w == VK_DOWN ? P(60) : -P(60)))); inv(); return 0; }
    case WM_TIMER: if (w == T_METER) meter(); else if (w == T_BEAT) beat(); else if (w == T_SCAN) { if (toast.revert) return 0; KillTimer(h, T_SCAN); scanned = 0; rescan(true); } else if (w == T_DAY) schedEval(); else if (w == T_UPD) upTick(); else if (w == T_ANIM) { if (upShow > 1 && GetTickCount64() - upAt >= (ULONGLONG)upEnd()) upStop(); else inv(); } else if (w == T_RAMP) ramp(); else if (w == T_LUZ) { if (!drag) lzSend(); } else if (w == T_TRAZO) trTick(); else if (w == T_TECLA) { if (!drag) { KillTimer(h, T_TECLA); keySave(); } } else if (w == T_TRIM) { KillTimer(h, T_TRIM); if (!seen()) { HeapCompact(GetProcessHeap(), 0); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); } } return 0;
    case WM_SHOWWINDOW: if (w) { if (upFresh && !shot) { upFresh = false; save(); upStart(2); } else if (!shot) upStart(3); SetTimer(h, T_BEAT, 1000, 0); if (!shot && (!scanned || GetTickCount64() - scanned > 60000)) PostMessageW(h, WM_TIMER, T_SCAN, 0); } else { if (toast.revert) settle(false); toast = Toast(); KillTimer(h, T_BEAT); eng.record(nullptr); take.reset(); result.clear(); stopWav(); trim(); } ui([] { route(); }); return 0;
    case WM_DEVICECHANGE: if (w == DBT_DEVNODES_CHANGED) SetTimer(h, T_SCAN, 900, 0); return 1;
    case WM_TIMECHANGE: schedEval(); break;
    case WM_POWERBROADCAST: if (w == PBT_APMSUSPEND) { camOn = false; route(); inv(); } if (w == PBT_APMRESUMEAUTOMATIC && sched) SetTimer(h, T_DAY, 8000, 0); return 1;   // tras suspender, espera a que la pantalla responda
    case WM_DISPLAYCHANGE: SetTimer(h, T_SCAN, 2500, 0); break;
    case WM_HOTKEY: toggleMute(); return 0;
    case WM_TRAY: if (LOWORD(l) == WM_LBUTTONUP) { if (seen() && GetForegroundWindow() == h) ShowWindow(h, SW_HIDE); else open(); } else if (LOWORD(l) == WM_RBUTTONUP) menu(); else if (LOWORD(l) == WM_MBUTTONUP) toggleMute(); return 0;
    case WM_CLOSE: if (!quitting) { ShowWindow(h, SW_HIDE); if (!told) { told = true; save(); NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = h; n.uID = 1; n.uFlags = NIF_INFO; wcscpy(n.szInfoTitle, L"Sigo en segundo plano"); wcscpy(n.szInfo, (L"Clic en el icono para abrir el panel." + (hotkey ? L" " + keyName + L" silencia el micrófono." : wstring())).c_str()); Shell_NotifyIconW(NIM_MODIFY, &n); } return 0; } break;
    case WM_DESTROY: { buttons({}, nullptr); if (toast.revert) settle(false); guard(false, nullptr); if (pttOn) { ptt(0, {}, nullptr); pttOpen.clear(); save(); } watchApps(nullptr, autoEval); if (autoMode >= 0) autoApply(-1); eng.stop(); cam.stop(true); depth.stop(); keySave(); HANDLE e = CreateEventW(0, 1, 0, 0); post([e] { SetEvent(e); }); WaitForSingleObject(e, 2500); NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = h; n.uID = 1; Shell_NotifyIconW(NIM_DELETE, &n); UnregisterHotKey(h, 1); PostQuitMessage(0); return 0; }
    case WM_ENDSESSION: if (w) DestroyWindow(h); return 0;
    }
    if (m == showMsg && m) { open(); return 0; } if (m == taskMsg && m) { trayOn = false; sync(); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// ---------- Comprobaciones: --scan, --selftest y --shot ----------
static void dump(FILE* f, const vector<ItemP>& l) { for (auto& i : l) { fprintf(f, "## %d %s %s\n", (int)i->group, u8(i->name).c_str(), u8(i->note).c_str()); for (auto& c : i->ctls) fprintf(f, "   %s: %s\n", u8(c->name).c_str(), u8((c->kind == Kind::Info ? c->text : fmt(L"%d%ls [%d..%d paso %d def %d]", c->val, c->unit.c_str(), c->min, c->max, c->step, c->def == INT_MIN ? -999 : c->def)) + (c->err.empty() ? L"" : L" ERROR " + c->err)).c_str()); } }
static void selftest(FILE* f, const vector<ItemP>& l) { // cambia un paso cada función segura, la comprueba y la deja como estaba
    for (auto& i : l) { vector<std::pair<CtlP, int>> was; if (i->group == G::Screen) for (int k = 0; k < 2; k++) for (auto& c : i->ctls) if (c->write && c->read && !c->confirm && (c->kind == Kind::Choice) == !k) try { was.push_back({c, c->read().v}); } catch (Err&) {} for (auto& c : i->ctls) {
        if (!c->write || !c->read || c->confirm || c->name == L"Teclas") continue; bool def = c->name == L"Principal"; if (def && !c->val) continue; if (i->group == G::Mic && c->kind == Kind::Toggle && !def) continue; if (i->group == G::Ear || (i->group == G::Out && !def && !has(i->name, L"digital"))) continue; if (has(c->name, L"autom") || c->name == L"Exposición" || c->name == L"Balance de blancos") continue;
        wstring s; int a = 0; bool rd = false; try { a = c->read().v; rd = true; int to = def ? 1 : !c->opts.empty() ? c->opts[c->opts[0] == a] : c->kind == Kind::Toggle ? 1 - a : a + c->step <= c->max ? a + c->step : a - c->step; c->write(to); int b = c->read().v; s = b == to ? L"cambia" : fmt(L"NO cambia (%d a %d, quedó %d)", a, to, b); } catch (Err& e) { s = L"ERROR " + e.msg; }
        if (rd) try { c->write(a); s += c->read().v == a ? L", restaurado" : L", NO RESTAURADO"; } catch (Err& e) { s += L", NO RESTAURADO " + e.msg; } fprintf(f, "%s / %s: %s\n", u8(i->name).c_str(), u8(c->name).c_str(), u8(s).c_str());
    }
        // Un ajuste puede mover otros (los colores sacan al monitor de sRGB): al final se comprueba el conjunto
        int bad = 0; if (i->group == G::Screen) for (int pass = 0; pass < 3; pass++) { bad = 0; for (auto& w : was) try { if (w.first->read().v == w.second) continue; bad++; w.first->write(w.second); if (w.first->kind == Kind::Choice) Sleep(3000); } catch (Err&) { bad++; Sleep(500); } if (!bad) break; }
        if (!was.empty() && i->group == G::Screen) fprintf(f, "%s: %s\n", u8(i->name).c_str(), bad ? "NO QUEDO COMO ESTABA" : "todo quedo como estaba"); }
    for (auto& p : PROF) { auto out = [&](float hz, float db) { Dsp d(p); float a = powf(10, db / 20), pk = 0; for (int i = 0; i < 96000; i++) { float y = fabsf(d.run(a * sinf(2 * 3.14159265f * hz * (i % 48000) / 48000))); if (i > 48000) pk = max(pk, y); } return 20 * log10f(max(pk, 1e-6f)); }; float mx = -99; for (int k = -60; k <= 0; k += 3) mx = max(mx, out(1000, k)); fprintf(f, "%s: -30 -> %.1f | -6 -> %.1f | -55 -> %.1f | 25 Hz -> %.1f | maximo %.1f (limite %.0f)\n", u8(p.name).c_str(), out(1000, -30), out(1000, -6), out(1000, -55), out(25, -30), mx, p.limit); }
    for (auto& i : l) if (i->group == G::Mic && has(i->name, L"yeti")) { auto t = std::make_shared<Take>(); eng.start(i->id); eng.record(t); Sleep(2000); float r = eng.rms, pk = eng.peak; eng.stop(); fprintf(f, "Captura Yeti: %d muestras en 2 s, nivel %.1f dB, pico %.3f, error 0x%lX, directa %d\n", (int)t->raw.size(), r, pk, (long)eng.error, (int)eng.direct); }
}
static void findKey() {
    for (UINT k : {(UINT)'M', (UINT)'Y', (UINT)VK_F9}) if (!hotkey && RegisterHotKey(win, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, k)) { hotkey = true; keyName = k == VK_F9 ? L"Ctrl + Alt + F9" : fmt(L"Ctrl + Alt + %c", (wchar_t)k); }   // si otra app usa Ctrl+Alt+M, prueba el siguiente
}
static void takeShot(int c, wchar_t** a) { // --shot archivo página ancho alto [oscuro] [+] [a|b|c] [scroll]
    findKey(); shot = true; page = wcscmp(a[3], L"inicio") ? a[3] : L""; W = _wtoi(a[4]); H = _wtoi(a[5]); int sc = 0; for (int i = 6; i < c; i++) { wstring s = a[i]; if (s == L"oscuro") setTheme(1); else if (s[0] == 't' && s.size() == 2) tab = s[1] - '0'; else if (s == L"ptt") pttOn = true; else if (s == L"horario") { sched = true; schedLv(0)->val = 85; schedLv(1)->val = 40; } else if (s == L"tecla") pttPick = true; else if (s.size() == 1) pop = s[0]; else if (s[0] == 'c') cat = s.substr(1); else if (s[0] == 'r') openRule = s.substr(1); else if (s[0] == 's') sc = _wtoi(a[i] + 1); else if (s == L"aviso") say(L"Pantalla a 144 Hz. ¿La pantalla se ve bien?", [] {}), toast.keep = [] {}; }
#ifdef PRUEBA
    if (auto q = _wgetenv(L"TEMA")) { auto& m = MEZCLA[_wtoi(q)]; tema.on = true; tema.tres = m.tres; for (int k = 0; k < 3; k++) tema.h[k] = m.h[k], tema.s[k] = m.s[k]; if (auto z = _wgetenv(L"TONO")) tmPick(_wtoi(z), 100, false); setTheme(theme); }
#endif
    HANDLE e = CreateEventW(0, 1, 0, 0); vector<ItemP> l; post([&] { l = scan(false); apps = scanApps(); SetEvent(e); }); WaitForSingleObject(e, 30000);
#ifdef PRUEBA
    if (auto q = _wgetenv(L"FINGE")) { wstring t = q; for (size_t a = 0; a < t.size();) { size_t e = t.find(L'=', a), z = t.find(L';', e); if (z == wstring::npos) z = t.size(); wstring o = t.substr(a, e - a), n = t.substr(e + 1, z - e - 1); for (auto& i : l) if (has(i->name, o.c_str())) { i->name = n; if (n == L"-") i->group = G::Disk; } a = z + 1; } }   // cambia el nombre de tus aparatos para ver el equipo de otra persona
    if (_wgetenv(L"ASUSGPU")) for (auto& i : l) if (i->group == G::Gpu) if (auto c = i->get(L"Fabricante")) c->text = L"ASUS", i->name = L"RTX 4070 Ti";
    if (auto q = _wgetenv(L"MICLUZ")) { auto it = std::make_shared<Item>(); it->group = G::Ear; it->kind = L'm'; it->name = L"HyperX QuadCast S"; it->add(L"Luz de abajo", Kind::Choice); it->add(L"Luz del micrófono", Kind::Choice); l.push_back(it); ml.mode = _wtoi(q); ml.zone = 1; }
    if (_wgetenv(L"TECLA")) { depth.now = 150; for (auto& i : l) if (i->restore) { i->get(L"Rapid Trigger")->val = 1; i->get(L"Sensibilidad al pulsar")->val = 15; i->get(L"Sensibilidad al soltar")->val = 30; i->get(L"Efecto")->val = 0; for (int k = 0; k < 126; k++) i->cells->px[k] = hsv(k % 21 * 9 + 180, .9f, 1); } }
    if (auto q = _wgetenv(L"CETRA")) { for (auto& i : l) if (i->group == G::Ear) { auto s = [&](const wchar_t* n, int v, const wchar_t* t) { auto c = i->get(n); if (!c) return; c->val = v; c->text = t; c->err.clear(); }; if (!i->get(L"Luz")) i->add(L"Luz", Kind::Choice); s(L"Estado", 0x11, L"Puestos en marcha"); s(L"Batería", 75, L"Izquierdo 80 %, derecho 75 %"); s(L"Estuche", 60, L"Estuche 60 %"); s(L"Ruido exterior", 1, L""); s(L"Fuerza", 2, L""); } lzFx = _wtoi(q); if (auto t = wcschr(q, L',')) lzHue = _wtoi(t + 1); }   // audífonos encendidos de mentira
#endif
    adopt(l, false); vstate = L"ok"; level = -22; held = -17; { static const float A[3] = {.86f, .7f, .52f}; for (int i = 0; i < 3; i++) wave[i] = A[i]; }
#ifdef PRUEBA
    if (_wgetenv(L"BOTONES")) { btns = {{VK_XBUTTON1, B_Mute, 0, L""}, {VK_XBUTTON2, B_Key, VK_F13, L""}, {VK_PAUSE, B_Mode, 0, L""}, {VK_MEDIA_NEXT_TRACK, B_Open, 0, L""}}; btnOpen = _wtoi(_wgetenv(L"BOTONES")); }
    if (_wgetenv(L"JUEGO")) gearTema(); if (_wgetenv(L"TECLA")) trDemo(); if (auto q = _wgetenv(L"MUDO"); q && *q == L'b') { hwMute = true; vstate = L"button"; wave[0] = wave[1] = wave[2] = 0; } else if (q) { if (auto c = ctl(mainMic(), L"Silenciado")) c->val = 1; vstate = L"muted"; wave[0] = wave[1] = wave[2] = 0; } if (_wgetenv(L"SIN")) { vector<ItemP> z; for (auto& i : l) if (!has(i->name, L"yeti")) z.push_back(i); adopt(z, false); vstate = L"gone"; } if (auto q = _wgetenv(L"HOV")) hover = q; if (auto q = _wgetenv(L"QUITA")) { vector<ItemP> z; for (auto& i : l) if (!wcschr(q, L'0' + (int)i->group)) z.push_back(i); adopt(z, false); } if (_wgetenv(L"CAMFALSA")) { camOn = true; if (*_wgetenv(L"CAMFALSA") == L'1') cam.fake(); else cam.state = Camera::Opening; } if (auto q = _wgetenv(L"CAMMAL")) cam.state = _wtoi(q); if (_wgetenv(L"PIEL")) skin = _wtoi(_wgetenv(L"PIEL")); if (_wgetenv(L"RES")) result = L"Se te escucha claro. Tu voz queda a −16 dB, buen nivel para Discord."; if (_wgetenv(L"ESC")) { S = _wtof(_wgetenv(L"ESC")); dropFonts(); dropTiles(); }
#endif
    gx::Bitmap b(W, H, PixelFormat32bppRGB); for (int k = 0; k < 3; k++) { HDC sd = GetDC(0), d = CreateCompatibleDC(sd); HBITMAP h = CreateCompatibleBitmap(sd, W, H); SelectObject(d, h); scrollY = k ? sc : 0;
#ifdef PRUEBA
        if (auto q = _wgetenv(L"ANIMA")) { upShow = q[0] - L'0'; upAt = GetTickCount64() - _wtoi(q + 2); }
#endif
        draw(d); 
#ifdef PRUEBA
        if (auto z = k == 2 && !IsRectEmpty(&stageK) ? _wgetenv(L"TRAZO") : nullptr) { RECT r = stageK, q = {0, 0, r.right - r.left, r.bottom - r.top}; HDC m = CreateCompatibleDC(d); HBITMAP h2 = CreateCompatibleBitmap(d, q.right, q.bottom); SelectObject(m, h2); LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); for (int n = 0; n < 100; n++) { dc = m; gx::Graphics g(m); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gp = &g; HBRUSH br = CreateSolidBrush(cr(pal.bg)); FillRect(m, &q, br); DeleteObject(br); drawTrig(q); g.Flush(gx::FlushIntentionSync); gp = 0; } QueryPerformanceCounter(&t1); dc = d; int bad = 0; for (int y = 0; y < q.bottom; y++) for (int x = 0; x < q.right; x++) bad += GetPixel(m, x, y) != GetPixel(d, r.left + x, r.top + y); if (FILE* o = _wfopen(z, L"w")) { fprintf(o, "distintos %d, dibujo %.2f ms\n", bad, (t1.QuadPart - t0.QuadPart) * 10. / f.QuadPart); fclose(o); } DeleteDC(m); DeleteObject(h2); }
        if (k == 2 && _wgetenv(L"PARCIAL")) for (int j = 0; j < 2; j++) { RECT r = j ? stageL : stageV; int bw = r.right - r.left, bh = r.bottom - r.top, bad = 0; HDC m = CreateCompatibleDC(d); HBITMAP q = CreateCompatibleBitmap(d, bw, bh); SelectObject(m, q); RECT z = {0, 0, bw, bh}; HBRUSH br = CreateSolidBrush(cr(pal.bg)); FillRect(m, &z, br); DeleteObject(br); { dc = m; gx::Graphics g(m); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gp = &g; drawStage({stage.left - r.left, stage.top - r.top, stage.right - r.left, stage.bottom - r.top}, false, !j); gp = 0; } dc = d; int c = (stage.left + stage.right) / 2; for (int yy = 0; yy < bh; yy++) for (int xx = 0; xx < bw; xx++) { if (!j && !theme && abs(r.left + xx - c) <= stageIn) continue; if (GetPixel(m, xx, yy) != GetPixel(d, r.left + xx, r.top + yy)) bad++; } if (FILE* f = _wfopen(_wgetenv(L"PARCIAL"), j ? L"a" : L"w")) { fprintf(f, "%s %dx%d distintos %d\n", j ? "luz" : "barras", bw, bh, bad); fclose(f); } DeleteDC(m); DeleteObject(q); }
#endif
        if (k == 2) { gx::Bitmap o(h, (HPALETTE)0); CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}}; o.Save(a[2], &png, (gx::EncoderParameters*)0); } DeleteDC(d); DeleteObject(h); ReleaseDC(0, sd); }
}
int WINAPI wWinMain(HINSTANCE n, HINSTANCE, LPWSTR, int) {
    memcpy(eqv, EQDEF, sizeof eqv); eqLoad(); inst = n; int c; wchar_t** a = CommandLineToArgvW(GetCommandLineW(), &c); wstring arg = c > 1 ? a[1] : L""; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(0, COINIT_APARTMENTTHREADED); gx::GdiplusStartupInput gi; ULONG_PTR gt; gx::GdiplusStartup(&gt, &gi, 0);
    for (int i = 0; i < 3; i++) { HRSRC r = FindResourceW(n, MAKEINTRESOURCEW(FONT_1 + i), (LPCWSTR)RT_RCDATA); DWORD k; if (r) AddFontMemResourceEx(LockResource(LoadResource(n, r)), SizeofResource(n, r), 0, &k); }
#ifdef PRUEBA
    if (arg == L"--trazo" && c > 2) {   // ventana fuera de la vista: comprueba que la animación corre, se para sola y cuánto gasta
        S = 1; WNDCLASSEXW wc = {}; wc.cbSize = sizeof wc; wc.lpfnWndProc = proc; wc.hInstance = n; wc.lpszClassName = L"DubhuvPrueba"; RegisterClassExW(&wc); win = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT, wc.lpszClassName, L"", WS_POPUP, 0, 0, 1200, 900, 0, 0, n, 0); SetLayeredWindowAttributes(win, 0, 1, LWA_ALPHA); SetWindowPos(win, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); scanned = GetTickCount64(); findKey(); adopt(scan(false), false); ShowWindow(win, SW_SHOWNOACTIVATE); go(L"teclado"); FILE* f = _wfopen(a[2], L"wb");
        auto cpu = [] { FILETIME q, k, u; GetProcessTimes(GetCurrentProcess(), &q, &q, &k, &u); return (((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime)) / 10000.; }; auto run = [&](int ms) { ULONGLONG t = GetTickCount64() + ms; MSG m; while (GetTickCount64() < t) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } MsgWaitForMultipleObjects(0, 0, 0, 20, QS_ALLINPUT); } };
        run(1500); for (int k = 0; k < 4; k++) { int at = tr.at; double z = cpu(); if (k == 3) tab = 1, inv(); run(k == 1 ? 7000 : 4000); fprintf(f, "tramo %d: animando %d, avance %d, CPU %.1f %%\n", k, (int)tr.run, (tr.at - at + 96) % 96, (cpu() - z) / (k == 1 ? 70 : 40)); } fclose(f); depth.stop(); eng.stop(); _exit(0); }
    if (arg == L"--deshacer" && c > 2) { HANDLE e = CreateEventW(0, 1, 0, 0); vector<ItemP> l; auto run = [&](std::function<void()> f) { ResetEvent(e); post([&] { f(); SetEvent(e); }); WaitForSingleObject(e, 20000); }; shot = true; run([&] { l = scan(false); }); items = l; auto s = screen(); FILE* f = _wfopen(a[2], L"wb"); auto all = [&](const char* n) { run([&] { fprintf(f, "%s:", n); for (auto& c : s->ctls) if (c->read) { try { c->val = c->read().v; } catch (Err&) { c->val = -1; } fprintf(f, " %d", c->val); } fprintf(f, "\n"); }); }; all("antes"); setTemp(s, 4); all("calida"); if (toast.undo) toast.undo(); all("deshecho"); fclose(f); return 0; }
    if (arg == L"--monitor" && c > 2) { const wchar_t* c3 = c > 3 ? a[3] : 0;   // mueve cada ajuste del monitor, comprueba que queda y lo devuelve
        HANDLE e = CreateEventW(0, 1, 0, 0); post([&] { FILE* f = _wfopen(a[2], L"wb"); ULONGLONG t0 = GetTickCount64(); for (auto& i : scan(false)) if (i->group == G::Screen) { fprintf(f, "%s, escaneo %llu ms\n", u8(i->name).c_str(), GetTickCount64() - t0); auto all = [&] { vector<int> r; for (auto& c : i->ctls) if (c->read) { try { r.push_back(c->read().v); } catch (Err&) { r.push_back(-999); } } return r; }; auto show = [&](const vector<int>& v) { for (int x : v) fprintf(f, " %d", x); fprintf(f, "\n"); }; for (auto& c : i->ctls) if (c->read) fprintf(f, "%s; ", u8(c->name).c_str()); fprintf(f, "\nantes  "); auto b = all(); show(b);
            for (auto& c : i->ctls) { if (!c->write || c->confirm || (c3 && (c->name == L"Modo de imagen") != (*c3 == L'm'))) continue; int o = c->read().v; fprintf(f, "%s (%d):", u8(c->name).c_str(), o); vector<int> l = c->kind == Kind::Choice ? c->opts : c->kind == Kind::Toggle ? vector<int>{!o} : vector<int>{o + (c->max - o > 5 ? 5 : -5)}; bool md = c->name == L"Modo de imagen"; for (int v : l) { if (v == o) continue; try { c->write(v); ULONGLONG tt = GetTickCount64(); if (!md) Sleep(200); int r = c->read().v; (void)tt; fprintf(f, " %d %s", v, r == v ? "bien" : "NO"); if (md) { fprintf(f, " ["); show(all()); } } catch (Err& x) { fprintf(f, " %d %s", v, u8(x.msg).c_str()); } } c->write(o); Sleep(300); fprintf(f, " | vuelve a %d\n", c->read().v); }
            auto z = all(); fprintf(f, "despues"); show(z); fprintf(f, z == b ? "TODO IGUAL\n" : "HAY DIFERENCIAS\n"); } fclose(f); SetEvent(e); }); WaitForSingleObject(e, 90000); return 0; }
    if (arg == L"--teclado" && c > 2) {   // prueba cada ajuste, lo devuelve a su valor y comprueba lo grabado
        HANDLE e = CreateEventW(0, 1, 0, 0); FILE* f = _wfopen(a[2], L"wb"); shot = true; post([&] {
            items = scan(false); for (auto& i : items) if (c > 3 ? i->group == G::Mic || i->group == G::Out || i->group == G::Cam : i->group == G::Keyboard) for (auto& c : i->ctls) if (c->write && !(c->kind == Kind::Choice && c->opts.empty()) && c->name != L"Principal" && c->name != L"Silenciado") { if (c->name == L"Perfil" && c->opts.size() < 2) continue; try {
                if (i->save) i->get(L"Perfil")->read(); int o = c->read().v, v = c->kind == Kind::Toggle ? !o : c->kind == Kind::Choice ? c->opts[c->opts[0] == o ? 1 : 0] : o - 2 * c->step >= c->min ? o - 2 * c->step : o + 2 * c->step; auto rd = [&] { if (i->save) { i->save(); i->get(L"Perfil")->read(); } return c->read().v; };
                ULONGLONG t = GetTickCount64(); auto m = autoOf(c); int was = m ? m->read().v : 0; c->write(v); int r = rd(); t = GetTickCount64() - t; c->write(o); int z = rd(); if (m) m->write(was); fprintf(f, "%s %s > %s: %x, pide %x lee %x (%d ms), vuelve a %x\n", (r == v || false) && z == o ? "BIEN " : "FALLO", u8(i->name).c_str(), u8(c->name).c_str(), o, v, r, (int)t, z);
            } catch (Err& x) { fprintf(f, "ERROR %s: %s\n", u8(c->name).c_str(), u8(x.msg).c_str()); } }
            if (c > 3) for (auto& i : items) if (i->group == G::Cam) for (auto n : {L"Exposición", L"Balance de blancos"}) if (auto k = i->get(n)) if (auto m = autoOf(k)) { if (c > 4) m->write(1); int o = m->read().v; m->val = o; k->val = k->read().v; int was = k->val; k->write(was + k->step <= k->max ? was + k->step : was - k->step); int mid = m->read().v; k->write(was); m->write(o); fprintf(f, "%s: automatico %d, al mover %d, al deshacer %d\n", u8(n).c_str(), o, mid, m->read().v); }
            if (c <= 3) for (auto& i : items) if (i->restore) { try { for (auto n : {L"Punto de activación", L"Rapid Trigger", L"Brillo de las teclas"}) { auto c = i->get(n); c->write(c->kind == Kind::Toggle ? 1 : 50); } for (int fx : {0, 3, 1, 2, 4, 14, 15}) { auto c = i->get(L"Efecto"), s = i->get(L"Velocidad"); c->write(fx); if (fx) s->write(24); i->save(); i->get(L"Perfil")->read(); fprintf(f, "%s efecto %d: lee %d, velocidad %d\n", c->read().v == fx && (!fx || s->read().v == 24) ? "BIEN " : "FALLO", fx, c->read().v, s->read().v); }
                i->get(L"Color A")->write(1 << 24 | 0xFF0000); i->get(L"Color B")->write(1 << 24 | 0x0000FF); i->save(); i->get(L"Perfil")->read(); fprintf(f, "colores %x %x\n", i->get(L"Color A")->read().v, i->get(L"Color B")->read().v); i->get(L"Efecto")->write(0);
                int want[126]; for (int k = 0; k < 126; k++) want[k] = i->cells->px[k] = (k * 7 % 32 * 8) << 16 | (k * 5 % 64 * 4) << 8 | (k % 32 * 8); i->get(L"Teclas")->write(1); i->save(); i->get(L"Perfil")->read(); i->get(L"Teclas")->read(); int bad = 0; for (int k = 0; k < 126; k++) bad += (i->cells->px[k] & 0xF8FCF8) != want[k]; fprintf(f, "%s 126 teclas pintadas, distintas %d\n", bad ? "FALLO" : "BIEN ", bad); i->save(); i->restore(); fprintf(f, "restaurado\n"); } catch (Err& x) { fprintf(f, "ERROR restaurar: %s\n", u8(x.msg).c_str()); } }
            fclose(f); SetEvent(e); }); WaitForSingleObject(e, 60000); return 0; }
    if (arg == L"--puntero" && c > 2) { HANDLE e = CreateEventW(0, 1, 0, 0); post([&] { FILE* f = _wfopen(a[2], L"wb"); for (auto& i : scan(false)) if (i->group == G::Mouse) { for (auto& c : i->ctls) if (isPointer(c)) { int o = c->read().v, v = c->name == L"Botones para zurdos" ? o : c->kind == Kind::Toggle ? !o : o + c->step; c->write(v); int r = c->read().v; c->write(o); fprintf(f, "%s: %d, pide %d lee %d, vuelve a %d\n", u8(c->name).c_str(), o, v, r, c->read().v); } break; } fclose(f); SetEvent(e); }); WaitForSingleObject(e, 30000); return 0; }
    if (arg == L"--balance" && c > 2) { HANDLE e = CreateEventW(0, 1, 0, 0); post([&] { FILE* f = _wfopen(a[2], L"wb"); for (auto& i : scan(true)) if (auto b = i->get(L"Balance")) { auto v = i->get(L"Volumen"); int b0 = b->read().v, v0 = v->read().v; fprintf(f, "%s: balance %d, volumen %d\n", u8(i->name).c_str(), b0, v0); for (int x : {-100, -40, 30, 100, 0}) { b->write(x); int r = b->read().v, w = v->read().v; v->write(max(10, v0 - 10)); int r2 = b->read().v; v->write(v0); fprintf(f, "  pide %d: lee %d, volumen %d; al mover el volumen lee %d\n", x, r, w, r2); } b->write(b0); fprintf(f, "  al final: balance %d, volumen %d\n", b->read().v, v->read().v); } fclose(f); SetEvent(e); }); WaitForSingleObject(e, 20000); return 0; }
#endif
    if ((arg == L"--scan" || arg == L"--selftest") && c > 2) { HANDLE e = CreateEventW(0, 1, 0, 0); post([&] { if (FILE* f = _wfopen(a[2], L"wb")) { ULONGLONG t = GetTickCount64(); auto l = scan(false); for (auto& i : scanApps()) l.push_back(i); if (arg == L"--scan") { fprintf(f, "Escaneo %llu ms\n", GetTickCount64() - t); dump(f, l); } else selftest(f, l); fclose(f); } SetEvent(e); }); WaitForSingleObject(e, INFINITE); return 0; }
    if (arg == L"--set" && c > 4) { HANDLE e = CreateEventW(0, 1, 0, 0); post([&] { try { for (auto& i : scan(true)) if (has(i->name, a[2])) if (auto k = i->get(a[3])) if (k->write && i->group == G::Mic) k->write(_wtoi(a[4])); } catch (Err&) {} SetEvent(e); }); WaitForSingleObject(e, INFINITE); return 0; }   // --set aparato función valor, solo micrófonos
    if (arg == L"--informe" && c > 2) { HANDLE e = CreateEventW(0, 1, 0, 0); bool ok = false; post([&] { ok = saveText(a[2], report(scan(false))); SetEvent(e); }); WaitForSingleObject(e, 60000); return !ok; }
    if (arg == L"--perfiles" && c > 2) return checkProfiles(a[2]);   // revisa los archivos de dispositivos
    if (arg == L"--oir" && c > 3) { FILE* q = _wfopen(a[2], L"rb"); FILE* f = _wfopen(a[3], L"w"); if (!q || !f) return 1; Hear r; float x[480]; int n = 0, on = -1; while (fread(x, 4, 480, q) == 480) { r.feed(x, 480, false); n++; if (r.speaking != (on >= 0)) { if (on < 0) on = n; else { fprintf(f, "voz %.2f-%.2f s\n", on / 100.f, n / 100.f); on = -1; } } } if (on >= 0) fprintf(f, "voz %.2f-fin\n", on / 100.f); fclose(f); return 0; }   // --oir sonido.f32 resultado
    if (arg == L"--eq" && c > 3) { FILE* f = _wfopen(a[3], L"w"); int g[5]; for (int k = 0; k < 3; k++) { fprintf(f, "%s:", u8(PROF[k].name).c_str()); for (float hz : {60.f, 120.f, 300.f, 1000.f, 3500.f, 8000.f, 14000.f}) { float v[2]; for (int m = 0; m < 2; m++) { static const int Z[5] = {}; Profile p = PROF[k]; p.gate = 0; Dsp d(p); d.tune(m ? EQDEF[k] : Z); float pk = 0; for (int i = 0; i < 48000; i++) { float y = fabsf(d.run(.002f * sinf(6.2831853f * hz * i / 48000))); if (i > 24000) pk = max(pk, y); } v[m] = 20 * log10f(pk); } float t = 0; for (int i = 0; i < 5; i++) { Biquad b; b.set(EQ[i], EQDEF[k][i]); t += b.db(hz); } fprintf(f, " %.0fHz %+.1f(%+.1f)", hz, v[1] - v[0], t); } fprintf(f, "\n"); }
        if (FILE* q = _wfopen(a[2], L"rb")) { vector<float> x(480000); x.resize(fread(x.data(), 4, x.size(), q)); fclose(q); auto pr = [&](const char* n, const vector<float>& z) { if (matchVoice(z, g)) fprintf(f, "%s: %+d %+d %+d %+d %+d\n", n, g[0], g[1], g[2], g[3], g[4]); else fprintf(f, "%s: sin voz\n", n); }; pr("voz", x); int T[5][5] = {{0, 9, 0, 0, 0}, {0, 0, 0, -9, 0}, {0, 0, 0, 0, 9}, {9, 0, 0, 0, 0}, {0, 0, 9, 0, 0}}; const char* N[5] = {"con +9 en caja", "con -9 en claridad", "con +9 en aire", "con +9 en graves", "con +9 en medios"}; for (int k = 0; k < 5; k++) { Biquad b[5]; for (int i = 0; i < 5; i++) b[i].set(EQ[i], T[k][i]); auto y = x; for (auto& s : y) for (auto& z : b) s = z.run(s); pr(N[k], y); } } fclose(f); return 0; }   // --eq voz.f32 resultado
#ifdef PRUEBA
    if (arg == L"--raton" && c > 3) { int restoreMouse(const wchar_t*, const wchar_t*); return restoreMouse(a[2], a[3]); }
#ifdef PRUEBA
    if (arg == L"--botones" && c > 2) {
        int bad = 0; if (_wgetenv(L"GUARDA")) {      // lo asignado sobrevive a un reinicio, y un archivo tocado no cuela nada raro
            btns = {{VK_XBUTTON1, B_Key, VK_F13, L""}, {VK_PAUSE, B_App, 0, L"C:\\Añadidos\\mi app.exe"}, {VK_MEDIA_NEXT_TRACK, B_Mute, 0, L""}}; auto was = btns; save(); if (FILE* f = _wfopen(cfg().c_str(), L"a")) { fputs("boton=1|1|0|\nboton=65|1|0|\nboton=19|1|0|\nboton=120|99|0|\nboton=121|13|91|\nboton=122|4|0|\nboton=\n", f); fclose(f); }
            btns.clear(); load(); bad = btns.size() != was.size(); for (size_t i = 0; !bad && i < was.size(); i++) bad = btns[i].vk != was[i].vk || btns[i].act != was[i].act || btns[i].key != was[i].key || btns[i].path != was[i].path; }
        return bad * 10 + checkButtons(a[2], c > 3); }
#endif
    if (arg == L"--modelos" && c > 2) { int checkMouse(const wchar_t*, bool); return checkNames(a[2]) + checkBrands(a[2]) + checkMouse(a[2], c > 3); }
    if (arg == L"--reporta" && c > 3) { int r = sendReport(a[2], a[3], report({})); return r > 0 ? 0 : 1 - r; }
    if (arg == L"--formulario" && c > 2) {          // dibuja el formulario sin enseñarlo
        HWND w = reportForm(0, c > 3, L"x", 1.5f, [](const wstring&) {}); RECT r; GetWindowRect(w, &r); int cw = r.right - r.left, ch = r.bottom - r.top; SetWindowPos(w, HWND_BOTTOM, -4000, 0, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); for (int k = 0; k < 30; k++) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(20); } HDC s = GetDC(0), d = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, cw, ch); SelectObject(d, b); PrintWindow(w, d, 2); gx::Bitmap o(b, (HPALETTE)0); CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}}; o.Save(a[2], &png, (gx::EncoderParameters*)0); return 0; }
    if (arg == L"--foto" && c > 3) return !setPicture(0, a[2], a[3]);
    if (arg == L"--fotos") {                       // recibe solo las fotos de dos equipos inventados, como al arrancar; el tercero no tiene foto
        win = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, n, 0); SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc); vector<ItemP> l; for (auto s : {L"Logitech G305", L"Logitech G203", L"Logitech G903"}) { auto i = std::make_shared<Item>(); i->group = G::Mouse; i->name = s; l.push_back(i); } adopt(l, false);
        ULONGLONG z = GetTickCount64() + 40000; MSG m; while (picBusy && GetTickCount64() < z) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } int k = 0; for (auto& p : prods) k += p.key.find(L"Logitech") == 0 && !p.file.empty(); return k; }
    if (arg == L"--animado") {                     // tras actualizar se enseña una vez, termina sola y queda anotada
        win = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, n, 0); SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc); load(); int r = upFresh ? 0 : 1; SendMessageW(win, WM_SHOWWINDOW, 1, 0); if (upShow == 2) r += 10; if (upShow == 3) r += 20; ULONGLONG t0 = GetTickCount64();
        ULONGLONG z = GetTickCount64() + 4500; MSG m; while (upShow && GetTickCount64() < z) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } int ms = GetTickCount64() - t0; if (r == 21 && ms > 1300) r += 40; return r + (upShow ? 100 : 0) + (upFresh ? 200 : 0); }
    if (arg == L"--pinta") {                       // cada color se baja una vez, queda marcado y se puede volver al original
        win = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, n, 0); SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc); picAuto = false; vector<ItemP> l; for (auto s : {L"Logitech G305", L"G Pro X Superlight 2"}) { auto i = std::make_shared<Item>(); i->group = G::Mouse; i->name = s; l.push_back(i); } for (auto g : {std::pair(L"NVIDIA GeForce RTX 4070", L"ASUS"), std::pair(L"NVIDIA GeForce RTX 4070 SUPER", L"MSI"), std::pair(L"RTX 2070 SUPER", L"ASUS"), std::pair(L"NVIDIA GeForce RTX 5070 Laptop GPU", L"ASUS")}) { auto i = std::make_shared<Item>(); i->group = G::Gpu; i->name = g.first; i->info(L"Fabricante", g.second); l.push_back(i); } adopt(l, false); int bad = 0;
        auto wait = [] { ULONGLONG z = GetTickCount64() + 20000; MSG m; while (picBusy && GetTickCount64() < z) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }; vector<wstring> keys; for (auto& p : prods) if (!paints(p).empty()) keys.push_back(p.key); if (keys.size() != 4) return 90; if (gpuModel(L"NVIDIA GeForce RTX 4070 Ti SUPER") != L"4070tis" || gpuModel(L"AMD Radeon RX 7800 XT") != L"7800xt" || gpuModel(L"RTX 3060 Ti") != L"3060ti" || !gpuModel(L"NVIDIA GeForce GTX 1660 SUPER").empty()) return 92; for (auto& p : prods) if (p.get(G::Gpu) && !p.orig.empty()) return 91;
        for (auto& k : keys) { int z = paints(*prod(k)).size(); for (int i : {1, z - 1, 0, 1}) { paintSet(k, paints(*prod(k))[i]); wait(); bad += paintNow(*prod(k)) != i; } } return bad; }
    if (arg == L"--sola" && c > 4) return !photoMissing(a[2], a[3], a[4]) ? 2 : !photoOnce(a[2], a[3], a[4]);
    if (arg == L"--unavez" && c > 4) return !photoOnce(a[2], a[3], a[4]);
    if (arg == L"--baja" && c > 3) return !getPicture(photosUrl() + a[2] + L".png", a[3]);
    if (arg == L"--actualiza") { Update u; Check k = updateCheck(u); if (k != Check::New) return 10 + (int)k; HANDLE h = updateGet(u); return !h ? 20 : updateRun(h, c > 2) ? 0 : 21; }
    if (arg == L"--colores" && c > 2) {            // cualquier color elegido se tiene que poder leer
        FILE* f = _wfopen(a[2], L"wb"); int bad = 0, n = 0; float low = 99; for (int d = 0; d < 2; d++) for (int h0 = 0; h0 <= 360; h0 += 6) for (int h1 = 0; h1 <= 360; h1 += 12) { Tema t; t.on = t.tres = true; t.h[0] = h0 % 360; t.s[0] = h0 < 360 ? 100 : 0; t.h[1] = h1 % 360; t.s[1] = h1 < 360 ? 100 : 0; t.h[2] = (h0 + 120) % 360; Pal p = paletteOf(t, d); using tono::contrast; float v[] = {contrast(p.ink, p.bg) / 7, contrast(p.ink, p.soft) / 7, contrast(p.mut, p.bg) / 4.5f, contrast(p.mut, p.soft) / 4.5f, contrast(p.mut, p.card) / 4.5f, contrast(p.hot, p.bg) / 4.5f, contrast(p.hotInk, p.hot) / 4.5f, contrast(p.act, p.bg) / 4.5f, contrast(p.actInk, p.act) / 4.5f, contrast(p.warn, p.bg) / 4.5f}; for (float q : v) low = min(low, q), bad += q < 1; n++; }
        Tema o; bool same; Pal l = paletteOf(o, false), k = paletteOf(o, true); same = !memcmp(&l, &LIGHT, sizeof l) && !memcmp(&k, &DARK, sizeof k); bad += !same; int h = -1, H[][2] = {{0xFF0000, 0}, {0x00FF00, 120}, {0x0000FF, 240}, {0xA9AEDB, 234}, {0x1C1C1C, -1}, {0xF1F1F1, -1}}; for (auto& q : H) { h = -1; if (!toneOf(q[0], h)) h = -1; bad += h != q[1]; }
        tema = Tema(); tmSlot = 0; tmPick(200, 100, false); bad += !(tema.on && tema.h[0] == 200 && tema.h[1] == 200 && tema.s[1] == 100); tmSlot = 1; tmPick(40, 100, false); tmSlot = 0; tmPick(300, 100, false); bad += tema.h[1] != 40 || tema.h[0] != 300; tmPick(0, 0, false); bad += tema.s[0] || tema.h[1] != 40; tmSlot = 2; tema.tres = true; tmPick(90, 100, false); bad += tema.h[2] != 90;   // el fondo acompaña al principal hasta que eliges otro
        if (_wgetenv(L"GUARDA")) { theme = 1; Tema w = tema; save(); tema = Tema(); theme = 0; load(); bad += !theme || !tema.on || !tema.tres || memcmp(w.h, tema.h, sizeof w.h) || memcmp(w.s, tema.s, sizeof w.s); tema = Tema(); save(); tema.on = true; tema = Tema(); load(); bad += tema.on; fprintf(f, "guardar y leer: fallos %d\n", bad); }
        fprintf(f, "%s %d combinaciones, minimo %.2f, original igual %d, fallos %d\n", bad ? "FALLO" : "bien ", n, low, same, bad); fclose(f); return bad; }
    if (arg == L"--nombres" && c > 2) {            // el informe no debe decir de quién es cada equipo
        vector<wstring> w = {L"Ana López", L"Ana", L"López", L"PC-CASA", L"yo"}; const wchar_t* T[][2] = {{L"Audífonos de Ana", L"Audífonos de [nombre]"}, {L"ANA LÓPEZ Buds", L"[nombre] Buds"}, {L"Auriculares (Luis's AirPods)", L"Auriculares ([nombre]'s AirPods)"}, {L"Luis’s Buds", L"[nombre]’s Buds"}, {L"pc-casa mouse", L"[nombre] mouse"}, {L"Auriculares de diadema", L"Auriculares de diadema"}, {L"Yeti Stereo Microphone", L"Yeti Stereo Microphone"}, {L"0123456789ABCDEF0123456789ABCDEF", L"[código]"}, {L"Auriculares (A1B2C3D4E5F6)", L"Auriculares ([código])"}, {L"Buds 00:1A:7D:da:71:13", L"Buds [código]"}, {L"WG400 USB 2.0 HD1080P PC Camera", L"WG400 USB 2.0 HD1080P PC Camera"}, {L"ROG CETRA TRUE WIRELESS SPEEDNOVA", L"ROG CETRA TRUE WIRELESS SPEEDNOVA"}, {L"EVGA RTX 2070 SUPER  10DE:1E84, fabricante 3842:3277", L"EVGA RTX 2070 SUPER  10DE:1E84, fabricante 3842:3277"}, {L"ASUS PRIME Z690M-PLUS D4", L"ASUS PRIME Z690M-PLUS D4"}, {L"LG ULTRAGEAR: FALCON", L"LG ULTRAGEAR: FALCON"}};
        FILE* f = _wfopen(a[2], L"wb"); int bad = 0; for (auto& t : T) { wstring r = withoutNames(t[0], w); bad += r != t[1]; fprintf(f, "%s %s -> %s\n", r == t[1] ? "bien " : "FALLO", u8(t[0]).c_str(), u8(r).c_str()); } fclose(f); return bad; }
    if (arg == L"--guia") { newProfile(false); return 0; }
    if (arg == L"--camara" && c > 2) {             // mide sin guardar ninguna imagen: tiempo de encendido, fotogramas, luz y efecto del brillo
        win = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, n, 0); SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc); shot = true; HANDLE e = CreateEventW(0, 1, 0, 0); vector<ItemP> l; post([&] { l = scan(false); SetEvent(e); }); WaitForSingleObject(e, 30000); ItemP k; for (auto& i : l) if (i->group == G::Cam) k = i; FILE* f = _wfopen(a[2], L"w"); if (!k) { fputs("sin camara\n", f); fclose(f); return 1; }
        auto pump = [](DWORD ms) { ULONGLONG z = GetTickCount64() + ms; MSG m; while (GetTickCount64() < z) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }; auto setv = [&](const wchar_t* w, int v) { ResetEvent(e); post([&, w, v] { try { k->get(w)->write(v); } catch (Err&) {} SetEvent(e); }); WaitForSingleObject(e, 5000); }; static int told; for (int t = 0; t < 3; t++) { cam.frames = 0; ULONGLONG z = GetTickCount64(); cam.start(k->id, [] { told++; }); while (cam.state == Camera::Opening && GetTickCount64() - z < 9000) pump(10); int up = GetTickCount64() - z, w, h; cam.size(w, h); pump(1500); int f0 = cam.frames, t0 = told; pump(2000); fprintf(f, "vez %d: estado %d error %lX, enciende en %d ms, %dx%d, %.1f fps, avisos %d, luz %d\n", t, (int)cam.state, cam.error, up, w, h, (cam.frames - f0) / 2., told - t0, cam.light());
            if (!t && cam.state == Camera::Live) { auto b = k->get(L"Brillo"), x = k->get(L"Contraste"); int o = b->val; setv(L"Brillo", max(b->min, o - 40)); pump(900); int lo = cam.light(); setv(L"Brillo", min(b->max, o + 40)); pump(900); int hi = cam.light(); setv(L"Brillo", o); pump(900); fprintf(f, "brillo %d: menos %d, mas %d, vuelve %d\n", o, lo, hi, cam.light()); vector<DWORD> q(490 * 275); LARGE_INTEGER p, u, v; QueryPerformanceFrequency(&p); QueryPerformanceCounter(&u); for (int i = 0; i < 100; i++) cam.paint(q.data(), 490, 275); QueryPerformanceCounter(&v); fprintf(f, "pintar %.2f ms\n", 10. * (v.QuadPart - u.QuadPart) / p.QuadPart); }
            z = GetTickCount64(); cam.stop(t != 1); fprintf(f, "apaga en %d ms\n", (int)(GetTickCount64() - z)); } fclose(f); return 0; }
    if (arg == L"--camajustes" && c > 2) {         // mueve cada ajuste y mide lo que verías; no guarda imágenes y deja todo como estaba
        win = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, n, 0); SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc); shot = true; HANDLE e = CreateEventW(0, 1, 0, 0); vector<ItemP> l; auto find = [&] { ResetEvent(e); post([&] { l = scan(false); SetEvent(e); }); WaitForSingleObject(e, 30000); for (auto& i : l) if (i->group == G::Cam) return i; return ItemP(); }; ItemP k = find(); FILE* f = _wfopen(a[2], L"w"); if (!k) { fputs("sin camara\n", f); fclose(f); return 1; }
        auto pump = [](DWORD ms) { ULONGLONG z = GetTickCount64() + ms; MSG m; while (GetTickCount64() < z) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }; auto setv = [&](CtlP q, int v) { bool ok = true; ResetEvent(e); post([&, q, v] { try { q->write(v); } catch (Err&) { ok = false; } SetEvent(e); }); WaitForSingleObject(e, 5000); return ok; };
        auto see = [&](const char* n) { const int A = 480, B = 270; vector<DWORD> q(A * B); double s[3] = {}, y2 = 0, sh = 0, sa = 0; int hi = 0, lo = 0; vector<float> y(A * B); const int N = 6; for (int r = 0; r < N; r++) { pump(60); if (!cam.paint(q.data(), A, B)) { fprintf(f, "%-26s sin imagen\n", n); return; } for (int i = 0; i < A * B; i++) { int R = q[i] >> 16 & 255, G = q[i] >> 8 & 255, U = q[i] & 255, M = max(R, max(G, U)), m = min(R, min(G, U)); s[0] += R; s[1] += G; s[2] += U; y[i] = .299f * R + .587f * G + .114f * U; y2 += y[i] * y[i]; sa += M - m; hi += M > 250; lo += M < 6; } for (int j = 1; j < B - 1; j++) for (int i = 1; i < A - 1; i++) sh += fabs(4 * y[j * A + i] - y[j * A + i - 1] - y[j * A + i + 1] - y[(j - 1) * A + i] - y[(j + 1) * A + i]); } double z = N * A * B; for (auto& v : s) v /= z; double Y = .299 * s[0] + .587 * s[1] + .114 * s[2]; fprintf(f, "%-26s luz %5.1f contraste %5.1f R/V/A %5.1f %5.1f %5.1f color %5.1f nitidez %5.2f quemado %.1f%% negro %.1f%%\n", n, Y, sqrt(max(0., y2 / z - Y * Y)), s[0], s[1], s[2], sa / z, sh / z, 100. * hi / z, 100. * lo / z); fflush(f); };
        cam.start(k->id, [] {}); ULONGLONG z = GetTickCount64(); while (cam.state == Camera::Opening && GetTickCount64() - z < 9000) pump(10); if (cam.state != Camera::Live) { fprintf(f, "estado %d error %lX\n", (int)cam.state, cam.error); fclose(f); return 1; } pump(2500); see("como esta"); auto K = k->ctls; vector<int> old; for (auto& q : K) old.push_back(q->val);
        for (size_t i = 0; i < K.size(); i++) if (K[i]->write && K[i]->name.find(L"autom") == wstring::npos) { std::string nm = u8(K[i]->name); bool o1 = setv(K[i], K[i]->min); pump(1100); see((nm + " min").c_str()); bool o2 = setv(K[i], K[i]->max); pump(1100); see((nm + " max").c_str()); bool o3 = setv(K[i], old[i]); if (!o1 || !o2 || !o3) fprintf(f, "   %s: rechazado %d%d%d\n", nm.c_str(), o1, o2, o3); for (size_t j = 0; j < K.size(); j++) if (K[j]->write && K[j]->name.find(L"autom") != wstring::npos) setv(K[j], old[j]); }
        pump(2000); see("al final"); cam.stop(true); k = find(); int bad = 0; if (k) for (size_t i = 0; i < K.size(); i++) for (auto& q : k->ctls) if (q->name == K[i]->name && q->val != old[i]) bad++, fprintf(f, "NO VOLVIO %s: %d, era %d\n", u8(q->name).c_str(), q->val, old[i]); fprintf(f, "ajustes distintos al terminar: %d\n", bad); fclose(f); return 0; }
    if (arg == L"--ritmo" && c > 2) {              // cuánto tarda en dibujar cada pantalla: la primera vez y las siguientes
        shot = true; W = 1200; H = 830; HANDLE e = CreateEventW(0, 1, 0, 0); vector<ItemP> l; LARGE_INTEGER q, t0, t1; QueryPerformanceFrequency(&q); auto ms = [&] { return 1e3 * (t1.QuadPart - t0.QuadPart) / q.QuadPart; }; QueryPerformanceCounter(&t0); post([&] { l = scan(true); SetEvent(e); }); WaitForSingleObject(e, 30000); QueryPerformanceCounter(&t1); FILE* f = _wfopen(a[2], L"w"); fprintf(f, "buscar audio %.0f ms\n", ms()); ResetEvent(e); QueryPerformanceCounter(&t0); post([&] { l = scan(false); SetEvent(e); }); WaitForSingleObject(e, 30000); QueryPerformanceCounter(&t1); fprintf(f, "buscar todo %.0f ms\n", ms());
        adopt(l, false); vstate = L"ok"; level = -22; held = -17; { static const float A[3] = {.86f, .7f, .52f}; for (int i = 0; i < 3; i++) wave[i] = A[i]; } HDC sd = GetDC(0), d = CreateCompatibleDC(sd); SelectObject(d, CreateCompatibleBitmap(sd, W, H)); for (auto pg : {L"", L"yeti", L"cam", L"monitor", L"ajustes", L""}) { page = pg; tab = 0; double first = 0; vector<double> v; for (int i = 0; i < 24; i++) { QueryPerformanceCounter(&t0); draw(d); GdiFlush(); QueryPerformanceCounter(&t1); if (!i) first = ms(); else v.push_back(ms()); } std::sort(v.begin(), v.end()); fprintf(f, "%-8s primera %6.1f ms, siguientes %5.1f ms\n", *pg ? u8(pg).c_str() : "inicio", first, v[v.size() / 2]); }
        for (auto pg : {L"", L"yeti"}) { page = pg; draw(d); QueryPerformanceCounter(&t0); { gx::Graphics g(d); g.SetSmoothingMode(gx::SmoothingModeAntiAlias); gp = &g; for (int i = 0; i < 50; i++) drawStage(stage, false, true); gp = 0; } GdiFlush(); QueryPerformanceCounter(&t1); fprintf(f, "barras %s %.2f ms\n", *pg ? "yeti" : "inicio", ms() / 50); } fclose(f); return 0; }
#endif
    if (arg == L"--filtro" && c > 3) return filterSetup(a[2], a[3], c > 4 ? a[4] : nullptr);
    if (arg == L"--shot" && c > 5) { takeShot(c, a); return 0; }
    showMsg = RegisterWindowMessageW(L"DubhuvShow"); taskMsg = RegisterWindowMessageW(L"TaskbarCreated"); CreateMutexW(0, 1, L"DubhuvApp"); if (GetLastError() == ERROR_ALREADY_EXISTS) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(HWND_BROADCAST, showMsg, 0, 0); return 0; }
    if (!RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, L"PanelYeti")) setAuto(true);   // nombre anterior de la app
    load(); WNDCLASSEXW wc = {}; wc.cbSize = sizeof wc; wc.lpfnWndProc = proc; wc.hInstance = n; wc.lpszClassName = L"Dubhuv"; wc.hIcon = LoadIconW(n, MAKEINTRESOURCEW(1)); wc.hIconSm = (HICON)LoadImageW(n, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); RegisterClassExW(&wc);
    S = GetDpiForSystem() / 96.f; RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); int ww = min((int)(wa.right - wa.left), P(1216)), wh = min((int)(wa.bottom - wa.top), P(930)); win = CreateWindowExW(0, L"Dubhuv", L"Dubhub", WS_OVERLAPPEDWINDOW, wa.left + (wa.right - wa.left - ww) / 2, wa.top + (wa.bottom - wa.top - wh) / 2, ww, wh, 0, 0, n, 0); SetWindowPos(win, 0, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); setTheme(theme);
    findKey();
    adopt({}, false); if (arg == L"--tray") { rescan(true); SetTimer(win, T_TRIM, 5000, 0); } else ShowWindow(win, SW_SHOW); autoStart(); btnApply(); if (pttOn) pttRun(); else if (!pttOpen.empty()) { ptt(pttKey, pttOpen, [](bool, vector<wstring>) {}); ptt(0, {}, nullptr); pttOpen.clear(); save(); } barWatch(); updateClean(); if (updatable()) SetTimer(win, T_UPD, 120000, 0);
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { if (formKey(m)) continue; TranslateMessage(&m); DispatchMessageW(&m); } _exit(0);
}
