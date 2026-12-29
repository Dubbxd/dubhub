// SPDX-License-Identifier: GPL-3.0-only
// Audífonos de los que solo se conoce la batería: Astro A50, HyperX Cloud Flight y Alpha 2, Arctis GameBuds, Corsair (protocolo Bragi), Audeze Maxwell, Sony INZONE y PULSE 3D.
// Órdenes documentadas por HeadsetControl, GPL-3.0. Aquí solo se pregunta el nivel y si están cargando: no se cambia nada en el aparato.
#include "canal.h"
#include <algorithm>
#include <cmath>
#include <map>
using std::make_shared; using std::max; using std::min;
namespace {
typedef vector<BYTE> B; typedef std::function<bool(const B&)> Is;
struct Port { std::function<bool(B)> put; std::function<bool(B&, DWORD)> get; std::function<void()> flush; };
enum Way { A50_4, A50_5, FLIGHT, ALPHA2, BUDS, PULSE, INZONE, INBUDS, BRAGI, VIRTUOSO, WIRED, MAXWELL };
// Página 0: el fabricante no la documenta, así que se busca por el número de informe que usa la orden
struct Spec { const wchar_t *id, *name; Way way; USHORT page, usage; };
const Spec SPECS[] = {
    {L"9886:002c", L"Astro A50", A50_4, 0xFF32, 0x74}, {L"046d:0b1c", L"Astro A50", A50_5, 0xFF32, 0x74}, {L"0951:16c4", L"HyperX Cloud Flight", FLIGHT, 0, 0}, {L"0951:1723", L"HyperX Cloud Flight", FLIGHT, 0, 0}, {L"03f0:08be", L"HyperX Cloud Alpha 2 Wireless", ALPHA2, 0xFF13, 0xFF00},
    {L"1038:230a", L"SteelSeries Arctis GameBuds", BUDS, 0xFFC0, 1}, {L"1b1c:2a08", L"Corsair Void Wireless V2", BRAGI, 0, 0}, {L"1b1c:2a02", L"Corsair Virtuoso Max", BRAGI, 0, 0}, {L"1b1c:0a97", L"Corsair HS80 Max", BRAGI, 0, 0}, {L"1b1c:0a64", L"Corsair Virtuoso XT", VIRTUOSO, 0xFF42, 1}, {L"1b1c:0a3e", L"Corsair Virtuoso SE", VIRTUOSO, 0xFF42, 1}, {L"1b1c:0a62", L"Corsair Virtuoso XT", WIRED, 0xFF42, 1}, {L"1b1c:0a3d", L"Corsair Virtuoso SE", WIRED, 0xFF42, 1},
    {L"3329:4b19", L"Audeze Maxwell", MAXWELL, 0xFF13, 1}, {L"3329:4b18", L"Audeze Maxwell", MAXWELL, 0xFF13, 1}, {L"3329:4b29", L"Audeze Maxwell 2", MAXWELL, 0xFF13, 1}, {L"3329:4b28", L"Audeze Maxwell 2", MAXWELL, 0xFF13, 1}, {L"3329:4ba9", L"Audeze Maxwell 2", MAXWELL, 0xFF13, 1},
    {L"054c:0ebf", L"Sony INZONE H5", INZONE, 0xFF04, 2}, {L"054c:0fa8", L"Sony INZONE H9 II", INZONE, 0xFF04, 1}, {L"054c:0ec2", L"Sony INZONE Buds", INBUDS, 0, 0}, {L"054c:0d5e", L"Sony PULSE 3D", PULSE, 0xFF01, 0x20}};
struct Cell { int pct = -1; bool chg = false, off = false; };   // off: el receptor dice que están apagados

struct Pila {
    Port p; Way way; bool bare = false; WORD turn = 1; Cell now; bool known = false, bad = false; ULONGLONG at = 0;   // bare: sus informes no llevan número, así que Windows pone un cero delante
    bool wait(Is ok, B& r, DWORD ms) { ULONGLONG end = GetTickCount64() + ms; for (ULONGLONG t; (t = GetTickCount64()) < end;) { if (!p.get(r, end - t)) return false; if (bare && !r.empty()) r.erase(r.begin()); if (r.size() < 20) r.resize(20); if (ok(r)) return true; } return false; }
    bool ask(B q, Is ok, B& r, DWORD ms = 400) { p.flush(); if (bare) q.insert(q.begin(), 0); return p.put(q) && wait(ok, r, ms); }
    static int level(int v) { return v >= 0 && v <= 100 ? v : -1; }
    bool bragi(Cell& c) {                          // el nivel viene en décimas; «cargando» solo cuenta si después no llega «descargando»
        BYTE to = way == WIRED ? 8 : 9, from = way == WIRED ? 0 : 1; B r; auto mine = [from](const B& x) { return x[0] == 1 && x[1] == from && x[2] == 2; };
        if (way == BRAGI) { B q = {2, 8, 2, 0x12}; if (bare) q.insert(q.begin(), 0); p.put(q); Sleep(20); if (!ask({2, 9, 2, 0x12}, mine, r)) { c.off = true; return true; } }
        auto tenths = [](const B& x) { return x[4] | x[5] << 8; }; for (int k = 0; k < 3 && c.pct < 0; k++) if (!ask({2, to, 2, 0x0F}, [&](const B& x) { return mine(x) && !x[3] && tenths(x) >= 10 && tenths(x) <= 1000; }, r)) { if (k == 2) return false; } else c.pct = tenths(r) / 10;
        if (ask({2, to, 2, 0x10}, [&](const B& x) { return mine(x) && !x[3] && !x[5] && (x[4] == 1 || x[4] == 2); }, r)) { c.chg = r[4] == 1; if (c.chg && wait([&](const B& x) { return mine(x) && !x[3] && !x[5] && x[4] == 2; }, r, 60)) c.chg = false; } return true;
    }
    bool sony(Cell& c) {
        if (++turn < 2) turn = 2; B q = {2, 12, 1, 0, 0xFC, 8, 0x96, 0xC3, 0x41, 4, 1, (BYTE)turn, (BYTE)(turn >> 8)}; BYTE s = 0; for (int i = 6; i < 13; i++) s += q[i]; q.push_back(s); B r;
        if (!ask(q, [&](const B& x) { if (x[0] != 2 || x[1] < 14 || x[1] + 1u >= x.size() || x[2] != 4 || x[3] != 0xFF || x[5] || x[6] != 0x96 || x[7] != 0xC3 || x[8] >> 4 != 1 || x[9] != 4 || (x[10] != 0x10 && x[10] != 0xA0) || (x[11] | x[12] << 8) != turn) return false; BYTE t = 0; for (int i = 5; i <= x[1]; i++) t += x[i]; return t == x[x[1] + 1]; }, r, 600)) return false;
        if (r[14] == 0xFF) c.off = true; else c.pct = level(r[14]), c.chg = r[13] != 0; return true;
    }
    bool maxwell(Cell& c) {                        // las respuestas llegan en trozos: se juntan y se busca la del nivel
        if (!p.put({6, 7, 0x80, 5, 0x5A, 3, 0, 0xD6, 0x0C, 0})) return false; B all, r; static const BYTE head[] = {5, 0x5D, 5, 0, 0xD6, 0x0C, 0, 0};
        for (int k = 0; k < 14; k++) { if (!p.get(r, 50) || r.size() < 4 || r[0] != 7) continue; size_t n = min<size_t>(r[1], r.size() - 3); all.insert(all.end(), r.begin() + 3, r.begin() + 3 + n); auto i = std::search(all.begin(), all.end(), head, head + 8); if (all.end() - i > 8) { c.pct = level(i[8]); return true; } } c.off = true; return true;
    }
    static int flight(int mv) { if (mv <= 3648) return (int)std::lround(.00125 * mv); if (mv > 3975) return 100; double v = mv; return max(0, min(100, (int)std::lround(.00000002547505 * pow(v, 4) - .0003900299 * pow(v, 3) + 2.238321 * v * v - 5706.256 * v + 5452299.))); }
    bool fetch(Cell& c) {
        B r; switch (way) {
        case A50_4: { auto ok = [](const B& x) { return x[0] == 2 && x[1] < 3; }; if (!ask({2, 0x54}, ok, r) || r[1] != 2) return false; if (!(r[3] & 2)) { c.off = true; return true; } if (!ask({2, 0x7C}, ok, r) || r[1] != 2) return false; c.pct = level(r[3] & 127); c.chg = r[3] >> 7; return true; }   // apagados, la base sigue dando el último nivel: por eso se pregunta antes
        case A50_5: if (!ask({2, 12, 3, 0, 6, 12}, [](const B& x) { return x[0] == 2 && x[1] == 12 && x[4] == 6; }, r)) return false; c.pct = level(r[6]); c.chg = r[8]; return true;
        case FLIGHT: { if (!ask({0x21, 0xFF, 5}, [](const B& x) { int v = x[3] << 8 | x[4]; return x[1] == 0xFF && x[2] == 5 && v > 2500 && v < 5500; }, r, 700)) return false; int v = r[3] << 8 | r[4]; if (v > 0x100B) c.chg = true; else c.pct = flight(v); return true; }
        case ALPHA2: if (!ask({0x52, 1}, [](const B& x) { return x[0] == 0x53 && x[1] == 1; }, r)) return false; if (!r[2]) { c.off = true; return true; } if (!ask({0x50, 2}, [](const B& x) { return x[0] == 0x51 && x[1] == 2; }, r)) return false; c.pct = level(r[2]); c.chg = r[3] == 1; return true;
        case BUDS: { if (!ask({0, 0xB0}, [](const B& x) { return x[1] == 0xB0; }, r)) return false; for (int i : {0, 1}) if (r[4 + i] == 3) { int v = level(r[6 + i]); if (v >= 0) c.pct = c.pct < 0 ? v : min(c.pct, v); } c.off = c.pct < 0; return true; }   // el que está en el estuche dice 0 %: no cuenta
        case PULSE: { bool any = false; for (int k = 0; k < 64 && p.get(r, 3); k++) if (r.size() > 4 && r[0] == 0xB0) { any = true; c = {}; if (!(r[4] & 8)) c.off = true; else if (r[3] == 0x80) c.chg = true; else c.pct = level(r[3]); } if (!any) c = now; return any || known; }
        case INBUDS: { bool any = false; for (int k = 0; k < 64 && p.get(r, 3); k++) if (r.size() > 16 && r[0] == 2 && r[1] == 0x12 && r[2] == 4 && r[14] <= 100 && r[16] <= 100) any = true, c = {}, c.pct = min(r[14], r[16]); if (!any) c = now; return any || known; }
        case INZONE: return sony(c); case MAXWELL: return maxwell(c); default: return bragi(c); }
    }
    bool shy() { return way == PULSE || way == INBUDS; }   // no contestan preguntas: solo avisan cuando algo cambia
    Val read() {
        ULONGLONG t = GetTickCount64(), keep = shy() ? 0 : bad || now.off ? 25000 : 11000; if (!at || t - at >= keep) { Cell c; bad = !fetch(c); at = GetTickCount64(); if (!bad) now = c, known = true; }
        if (shy() && !known) return {-1, L"Sin leer"}; if (bad) throw Err{L"No responden. Enciéndelos y vuelve a intentarlo"}; if (now.off) return {-1, L"Apagados"}; if (now.pct < 0) return {-1, now.chg ? L"Cargando" : L"Sin leer"}; return {now.pct, fmt(L"%d %%%ls", now.pct, now.chg ? L", cargando" : L"")};
    }
};
ItemP make(shared_ptr<Pila> k, const Spec& m) {
    auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'a'; it->name = m.name; it->usb = it->hid = m.id; it->note = wstring(UNTESTED) + (k->shy() ? L"Ellos avisan de su batería cuando cambia: si no aparece, apágalos y enciéndelos." : L"De este modelo Dubhub lee la batería."); it->info(L"Batería", L"")->read = [k] { return k->read(); }; return it;
}
bool speaks(HANDLE h, BYTE id, bool in, int& first) {   // ¿usa ese número de informe? También dice cuál es el primero
    PHIDP_PREPARSED_DATA pp; if (!HidD_GetPreparsedData(h, &pp)) return false; HIDP_CAPS c; bool ok = false; first = -1; if (HidP_GetCaps(pp, &c) == HIDP_STATUS_SUCCESS) { auto kind = in ? HidP_Input : HidP_Output; USHORT n = in ? c.NumberInputValueCaps : c.NumberOutputValueCaps, m = in ? c.NumberInputButtonCaps : c.NumberOutputButtonCaps; vector<HIDP_VALUE_CAPS> v(n + 1); vector<HIDP_BUTTON_CAPS> b(m + 1);
        auto see = [&](BYTE x) { if (first < 0) first = x; ok |= x == id; }; if (n && HidP_GetValueCaps(kind, v.data(), &n, pp) == HIDP_STATUS_SUCCESS) for (int i = 0; i < n; i++) see(v[i].ReportID); if (m && HidP_GetButtonCaps(kind, b.data(), &m, pp) == HIDP_STATUS_SUCCESS) for (int i = 0; i < m; i++) see(b[i].ReportID); } HidD_FreePreparsedData(pp); return ok;
}
shared_ptr<Hid> seek(const vector<wstring>& ps, const Spec& m, bool& bare) {
    if (m.page) return openHid(ps, m.id, m.page, m.usage);
    for (auto& p : ps) if (usbId(p) == m.id && (m.way != BRAGI || p.find(L"mi_04") != wstring::npos)) {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue; auto k = make_shared<Hid>(h); PHIDP_PREPARSED_DATA pp; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &k->c); HidD_FreePreparsedData(pp); } if (k->c.UsagePage < 0xFF00) continue;
        int first = -1; bool ok = speaks(h, m.way == FLIGHT ? 0x21 : 2, m.way == INBUDS, first); if (m.way == BRAGI && !ok && first == 0) ok = bare = true; if (ok) return k;
    } return nullptr;
}
struct Live { shared_ptr<Pila> k; wstring path; }; std::map<wstring, Live> live;   // siguen abiertos al buscar de nuevo: así no se pierde lo que avisaron
}
void batteries(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (auto q = _wgetenv(L"PILA")) { for (auto& m : SPECS) if (!wcscmp(q, m.id)) { auto k = make_shared<Pila>(); k->way = A50_4; auto was = make_shared<BYTE>(0); k->p = {[was](B b) { *was = b[1]; return true; }, [was](B& b, DWORD) { b = *was == 0x54 ? B{2, 2, 1, 2} : B{2, 2, 1, 0x80 | 62}; return true; }, [] {}}; r.push_back(make(k, m)); } return; } if (_wgetenv(L"OTROS")) return;
#endif
    for (auto& m : SPECS) {
        wstring all; for (auto& p : ps) if (usbId(p) == m.id) all += p; auto& l = live[m.id]; if (all.empty()) { l = {}; continue; } if (l.path != all) l = {};
        if (!l.k) { bool bare = false; auto d = seek(ps, m, bare); bool deaf = m.way == PULSE || m.way == INBUDS; if (!d || d->c.InputReportByteLength < 5 || (!deaf && d->c.OutputReportByteLength < 14)) continue; HidD_SetNumInputBuffers(d->h, 64); auto k = make_shared<Pila>(); k->way = m.way; k->bare = bare;
            k->p = {[d](B b) { if (b.size() > d->c.OutputReportByteLength) return false; b.resize(d->c.OutputReportByteLength); return d->io(true, b, 400); }, [d](B& b, DWORD ms) { b.assign(d->c.InputReportByteLength, 0); return d->io(false, b, ms); }, [d] { HidD_FlushQueue(d->h); }};
            if (m.way == MAXWELL) k->p.get = [d](B& b, DWORD ms) { Sleep(ms); b.assign(d->c.InputReportByteLength, 0); b[0] = 7; return (bool)HidD_GetInputReport(d->h, b.data(), b.size()); }; l = {k, all}; }
        r.push_back(make(l.k, m));
    }
}
#ifdef PRUEBA
void checkBatteries(std::function<void(const char*, bool)> t) {   // aparatos de mentira que contestan como dicen los documentos
    typedef std::function<vector<B>(const B&)> Says; auto dev = [](Way w, Says says, vector<B>* log = nullptr, bool bare = false) { auto k = make_shared<Pila>(); auto q = make_shared<vector<B>>(); k->way = w; k->bare = bare; k->p = {[=](B b) { if (log) log->push_back(b); for (auto& x : says(b)) q->push_back(x); return true; }, [=](B& b, DWORD) { if (q->empty()) return false; b = q->front(); b.resize(64); q->erase(q->begin()); return true; }, [=] { q->clear(); }}; return k; };
    auto text = [](shared_ptr<Pila> k) { try { return k->read().text; } catch (Err&) { return wstring(L"mal"); } }; vector<B> log;
    auto a4 = [](BYTE st, BYTE v) { return [=](const B& q) { return vector<B>{q[1] == 0x54 ? B{2, 2, 1, st} : B{2, 2, 9, v}}; }; }; t("A50 Gen 4 cargando", text(dev(A50_4, a4(2, 0x80 | 47), &log)) == L"47 %, cargando" && log.size() == 2 && log[0] == B({2, 0x54}) && log[1] == B({2, 0x7C})); t("A50 Gen 4 en uso", text(dev(A50_4, a4(3, 90))) == L"90 %"); t("A50 Gen 4 apagados: no se da el nivel viejo", text(dev(A50_4, a4(1, 90))) == L"Apagados"); t("A50 Gen 4 con error", text(dev(A50_4, [](const B&) { return vector<B>{{2, 1, 0}}; })) == L"mal");
    log.clear(); t("A50 Gen 5", text(dev(A50_5, [](const B&) { return vector<B>{{2, 12, 4, 0, 10, 0, 6}, {2, 12, 6, 0, 6, 0, 81, 81, 1}}; }, &log)) == L"81 %, cargando" && log[0] == B({2, 12, 3, 0, 6, 12}));
    auto fl = [](int mv) { return [=](const B&) { return vector<B>{{0x21, 0xFF, 5, (BYTE)(mv >> 8), (BYTE)mv}}; }; }; t("Cloud Flight llenos y cargando", text(dev(FLIGHT, fl(4000))) == L"100 %" && text(dev(FLIGHT, fl(4200))) == L"Cargando"); { int was = 0; bool up = true; for (int v = 3649; v < 3976; v++) { int x = Pila::flight(v); up &= x + 2 >= was && x <= 100; was = x; } t("Cloud Flight sube con el voltaje", up && was > 90 && Pila::flight(3700) < 40); }
    auto a2 = [](BYTE on, BYTE c) { return [=](const B& q) { return q[0] == 0x52 ? vector<B>{{0x53, 1, on}} : vector<B>{{0xFF, 1}, {0x51, 2, 66, c}}; }; }; t("Alpha 2", text(dev(ALPHA2, a2(1, 1))) == L"66 %, cargando" && text(dev(ALPHA2, a2(1, 0))) == L"66 %" && text(dev(ALPHA2, a2(0, 0))) == L"Apagados");
    auto gb = [](BYTE l, BYTE r) { return [=](const B&) { return vector<B>{{0, 0xB0, 0, 0, l, r, (BYTE)(l == 3 ? 70 : 0), (BYTE)(r == 3 ? 55 : 0)}}; }; }; t("GameBuds", text(dev(BUDS, gb(3, 3))) == L"55 %" && text(dev(BUDS, gb(3, 2))) == L"70 %" && text(dev(BUDS, gb(2, 2))) == L"Apagados");
    { auto q = make_shared<vector<B>>(); auto k = make_shared<Pila>(); k->way = PULSE; k->p = {[](B) { return false; }, [q](B& b, DWORD) { if (q->empty()) return false; b = q->front(); q->erase(q->begin()); return true; }, [] {}}; bool a = text(k) == L"Sin leer"; q->push_back({0xB0, 0, 0, 70, 8, 0, 0, 0}); bool b = text(k) == L"70 %" && text(k) == L"70 %"; q->push_back({0xB0, 0, 0, 0x80, 8, 0, 0, 0}); bool c = text(k) == L"Cargando"; q->push_back({0xB0, 0, 0, 70, 0, 0, 0, 0}); t("PULSE 3D recuerda lo que avisó", a && b && c && text(k) == L"Apagados"); }
    auto sn = [](BYTE chg, BYTE pct, bool good) { return [=](const B& q) { B r = {2, 14, 4, 0xFF, 11, 0, 0x96, 0xC3, 0x14, 4, 0x10, q[11], q[12], chg, pct}; BYTE s = 0; for (int i = 5; i < 15; i++) s += r[i]; r.push_back(good ? s : s + 1); B other = r; other[11] = 1; return vector<B>{other, r}; }; }; log.clear(); t("INZONE", text(dev(INZONE, sn(1, 35, true), &log)) == L"35 %, cargando" && log[0].size() == 14 && log[0][13] == (BYTE)(0x96 + 0xC3 + 0x41 + 4 + 1 + 2)); t("INZONE apagados y suma mala", text(dev(INZONE, sn(0, 0xFF, true))) == L"Apagados" && text(dev(INZONE, sn(0, 35, false))) == L"mal");
    auto co = [](BYTE from, vector<BYTE> st, bool bare) { return [=](const B& q0) { B q = q0; if (bare) q.erase(q.begin()); vector<B> o; if (q[1] == 8 && from) return o; if (q[3] == 0x0F) o = {{1, from, 2, 0, 1, 0}, {1, from, 2, 0, 0xEE, 2}}; else if (q[3] == 0x10) for (BYTE s : st) o.push_back({1, from, 2, 0, s, 0}); else o = {{1, from, 2, 0}}; if (bare) for (auto& x : o) x.insert(x.begin(), 0); return o; }; };
    t("Corsair Bragi", text(dev(BRAGI, co(1, {1}, true), nullptr, true)) == L"75 %, cargando" && text(dev(BRAGI, co(1, {1, 2}, false))) == L"75 %" && text(dev(BRAGI, [](const B&) { return vector<B>{}; })) == L"Apagados"); t("Virtuoso por cable y sin el dato de carga", text(dev(WIRED, co(0, {1}, false))) == L"75 %, cargando" && text(dev(VIRTUOSO, co(1, {}, false))) == L"75 %");
    t("Maxwell en trozos", text(dev(MAXWELL, [](const B&) { return vector<B>{{7, 0, 0x80, 5, 0x5D}, {7, 7, 0x80, 5, 0x5B, 3, 0, 0xD6, 0x0C, 0}, {7, 6, 0x80, 5, 0x5D, 5, 0, 0xD6, 0x0C, 99, 99}, {7, 3, 0x80, 0, 0, 88}}; })) == L"88 %" && text(dev(MAXWELL, [](const B&) { return vector<B>{}; })) == L"Apagados");
    { int n = 0; auto k = dev(A50_5, [&n](const B&) { n++; return vector<B>{{2, 12, 6, 0, 6, 0, 50, 0, 0}}; }); for (int i = 0; i < 20; i++) k->read(); t("no pregunta de más", n == 1); }
}
#endif
