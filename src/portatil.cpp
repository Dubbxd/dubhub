// SPDX-License-Identifier: GPL-3.0-only
// Laptops (batería, brillo de su pantalla y lo que llevan dentro) y audífonos Bluetooth (modelo y batería). Solo órdenes públicas de Windows; no se leen números de serie.
#include "core.h"
#include <initguid.h>
#include <setupapi.h>
#include <devpkey.h>
#include <winioctl.h>
#include <poclass.h>
#include <wbemidl.h>
#include <cmath>
#include <map>
using std::make_shared; using std::max; using std::min;

// ---------- Laptop ----------
static wstring fake() {
#ifdef PRUEBA
    if (auto q = _wgetenv(L"LAPTOP")) return q;       // una laptop de mentira para las capturas
#endif
    return L"";
}
bool isLaptop() {                                   // lo que el fabricante declara a Windows; un SAI en un PC de mesa no cuenta
    if (!fake().empty()) return true;
    static int is = -1; if (is < 0) { is = 0; if (HMODULE m = LoadLibraryExW(L"powrprof.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { auto f = (int(WINAPI*)(ULONG))(void*)GetProcAddress(m, "PowerDeterminePlatformRoleEx"); int r = f ? f(2) : 0; is = r == 2 || r == 8; FreeLibrary(m); } } return is;
}
static wstring bios(const wchar_t* n) { wchar_t v[128] = L""; DWORD z = sizeof v; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", n, RRF_RT_REG_SZ, 0, v, &z); return v; }
wstring laptopFrom(wstring maker, wstring product, const wstring& family) {   // «HP», «HP ZBook Firefly 14 inch G8 Mobile Workstation PC» → «HP ZBook Firefly 14 G8»
    auto trim = [](wstring& s) { while (!s.empty() && s.back() <= L' ') s.pop_back(); while (!s.empty() && s[0] <= L' ') s.erase(0, 1); };
    for (auto x : {L"Hewlett-Packard", L"HP Inc."}) if (has(maker, x)) maker = L"HP"; if (has(maker, L"LENOVO")) { maker = L"Lenovo"; if (family.find(L' ') != wstring::npos) product = family; } if (has(maker, L"ASUSTeK")) maker = L"ASUS"; if (has(maker, L"Micro-Star")) maker = L"MSI"; for (auto x : {L" Inc.", L" Corporation", L" COMPUTER INC.", L" Co., Ltd.", L",Ltd."}) { size_t a = maker.find(x); if (a != wstring::npos) maker.erase(a); }
    for (auto x : {L"System Product Name", L"To be filled", L"To Be Filled", L"Default string", L"Not Applicable"}) if (has(product, x)) product.clear(); for (auto x : {L" Mobile Workstation PC", L" Mobile Workstation", L" Notebook PC", L" 2-in-1 Laptop PC", L" Laptop PC", L" Laptop", L" Notebook", L" PC"}) { size_t a = product.rfind(x); if (a != wstring::npos && a + wcslen(x) == product.size()) product.erase(a); } { size_t a = product.find(L" inch"); if (a != wstring::npos) product.erase(a, 5); } trim(maker); trim(product);
    if (product.empty()) return maker.empty() ? L"Tu laptop" : L"Laptop " + maker; return maker.empty() || has(product, maker.c_str()) ? product : maker + L" " + product;
}
wstring laptopName() { if (auto q = fake(); q.size() > 1) return q; static wstring n = laptopFrom(bios(L"SystemManufacturer"), bios(L"SystemProductName"), bios(L"SystemFamily")); return n; }

struct Cell { ULONG design = 0, full = 0, cycles = 0; bool ok = false; };
static Cell cell() {                               // lo que la batería guardaba nueva y lo que guarda hoy
    Cell r; HDEVINFO s = SetupDiGetClassDevsW(&GUID_DEVICE_BATTERY, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE); if (s == INVALID_HANDLE_VALUE) return r; SP_DEVICE_INTERFACE_DATA i; i.cbSize = sizeof i;
    for (DWORD k = 0; k < 4 && SetupDiEnumDeviceInterfaces(s, 0, &GUID_DEVICE_BATTERY, k, &i); k++) {
        BYTE b[1024]; auto d = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)b; d->cbSize = sizeof *d; if (!SetupDiGetDeviceInterfaceDetailW(s, &i, d, sizeof b, 0, 0)) continue; HANDLE h = CreateFileW(d->DevicePath, GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue;
        BATTERY_QUERY_INFORMATION q = {}; BATTERY_INFORMATION f = {}; ULONG wait = 0; DWORD n; if (DeviceIoControl(h, IOCTL_BATTERY_QUERY_TAG, &wait, sizeof wait, &q.BatteryTag, sizeof q.BatteryTag, &n, 0) && q.BatteryTag) { q.InformationLevel = BatteryInformation; if (DeviceIoControl(h, IOCTL_BATTERY_QUERY_INFORMATION, &q, sizeof q, &f, sizeof f, &n, 0) && f.Capabilities & BATTERY_SYSTEM_BATTERY && !(f.Capabilities & BATTERY_IS_SHORT_TERM) && f.DesignedCapacity && f.DesignedCapacity != BATTERY_UNKNOWN_CAPACITY && f.FullChargedCapacity != BATTERY_UNKNOWN_CAPACITY) r.design += f.DesignedCapacity, r.full += f.FullChargedCapacity, r.cycles = max(r.cycles, f.CycleCount), r.ok = true; }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(s); return r;
}
static SYSTEM_POWER_STATUS power() { SYSTEM_POWER_STATUS p = {}; GetSystemPowerStatus(&p); if (!fake().empty()) p = {0, 0, 84, 0, 12240, 0}; return p; }
wstring powerText(int line, int flag, int pct, unsigned left) {   // en palabras: enchufada, cargando o cuánto queda
    if (flag & 128) return L"Sin batería"; if (flag & 8) return L"Cargando"; if (line == 1) return pct >= 95 ? L"Enchufada y cargada" : L"Enchufada, sin cargar"; if (left == ~0u || left > 48 * 3600) return L"Con batería"; int m = left / 60; return m < 60 ? fmt(L"Quedan %d min", m) : m % 60 ? fmt(L"Quedan %d h %d min", m / 60, m % 60) : fmt(L"Quedan %d h", m / 60);
}

// Brillo: la vía pública de Windows para la pantalla propia, la misma que usa el Centro de actividades
static const CLSID Locator = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};
struct Str { BSTR s; explicit Str(const wchar_t* t) : s(SysAllocString(t)) {} ~Str() { SysFreeString(s); } Str(const Str&) = delete; };
static bool bright(int set, int& now) {             // set -1: solo leer
    static int pretend = 70; if (!fake().empty()) { if (set >= 0) pretend = set; now = pretend; return true; }
    Com<IWbemLocator> l; Com<IWbemServices> w; if (FAILED(CoCreateInstance(Locator, 0, CLSCTX_INPROC_SERVER, __uuidof(IWbemLocator), (void**)&l)) || FAILED(l->ConnectServer(Str(L"ROOT\\WMI").s, 0, 0, 0, WBEM_FLAG_CONNECT_USE_MAX_WAIT, 0, 0, &w))) return false;
    CoSetProxyBlanket(w.p, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, 0, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE);
    auto first = [&](const wchar_t* cls, Com<IWbemClassObject>& o) { Com<IEnumWbemClassObject> e; if (FAILED(w->ExecQuery(Str(L"WQL").s, Str((wstring(L"SELECT * FROM ") + cls + L" WHERE Active=TRUE").c_str()).s, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, 0, &e))) return false; CoSetProxyBlanket(e.p, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, 0, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE); ULONG n = 0; return e->Next(4000, 1, &o, &n) == WBEM_S_NO_ERROR && n == 1; };
    if (set < 0) { Com<IWbemClassObject> o; if (!first(L"WmiMonitorBrightness", o)) return false; VARIANT v; VariantInit(&v); bool ok = SUCCEEDED(o->Get(L"CurrentBrightness", 0, &v, 0, 0)) && (v.vt == VT_UI1 || v.vt == VT_I4); if (ok) now = v.vt == VT_UI1 ? v.bVal : v.lVal; VariantClear(&v); return ok && now >= 0 && now <= 100; }
    Com<IWbemClassObject> o, c, sig, in, out; if (!first(L"WmiMonitorBrightnessMethods", o)) return false; VARIANT path; VariantInit(&path); if (FAILED(o->Get(L"__PATH", 0, &path, 0, 0)) || path.vt != VT_BSTR) return false; bool ok = false;
    if (SUCCEEDED(w->GetObject(Str(L"WmiMonitorBrightnessMethods").s, 0, 0, &c, 0)) && SUCCEEDED(c->GetMethod(L"WmiSetBrightness", 0, &sig, 0)) && SUCCEEDED(sig->SpawnInstance(0, &in))) { VARIANT t, b; VariantInit(&t); VariantInit(&b); t.vt = VT_I4; t.lVal = 1; b.vt = VT_UI1; b.bVal = (BYTE)set; ok = SUCCEEDED(in->Put(L"Timeout", 0, &t, 0)) && SUCCEEDED(in->Put(L"Brightness", 0, &b, 0)) && SUCCEEDED(w->ExecMethod(path.bstrVal, Str(L"WmiSetBrightness").s, 0, 0, in.p, &out, 0)); }
    VariantClear(&path); now = set; return ok;
}
bool addBrightness(const ItemP& it) {
    int v; if (!bright(-1, v)) return false; auto c = it->add(L"Brillo", Kind::Range); c->unit = L" %"; c->val = v; c->read = [] { int v; if (!bright(-1, v)) throw Err{L"Windows no dice el brillo ahora"}; return Val{v, L""}; }; c->write = [](int x) { int v; if (!bright(x, v)) throw Err{L"Windows no aceptó el cambio de brillo"}; }; return true;
}
bool builtInMic(const wstring& name, const wstring& bus) { if (has(bus, L"USB") || has(bus, L"BTH")) return false; for (auto n : {L"array", L"matriz", L"varios micr", L"smart sound", L"digital mic", L"micrófono interno", L"internal mic"}) if (has(name, n)) return true; return false; }
void laptop(vector<ItemP>& r) {
    if (!isLaptop()) return;
    if (!fake().empty()) { auto s = make_shared<Item>(); s->group = G::Screen; s->name = L"Pantalla de la laptop"; s->built = true; s->info(L"Resolución", L"1920 × 1080"); auto h = s->add(L"Frecuencia", Kind::Choice); h->unit = L" Hz"; h->opts = {48, 60}; h->val = 60; h->read = [] { return Val{60, L""}; }; h->write = [](int) {}; addBrightness(s); r.push_back(s); for (auto& i : r) if (i->group == G::Out && has(i->name, L"High Definition")) i->built = true; }
    { ItemP one; for (auto& i : r) if (i->group == G::Out && i->built) { auto c = i->get(L"Principal"); if (!one || (c && c->read && c->read().v)) one = i; } for (auto& i : r) if (i->group == G::Out) i->built = i == one; }   // unos altavoces, no dos
    auto it = make_shared<Item>(); it->group = G::Pc; it->built = true; it->name = laptopName(); it->id = L"laptop";
    it->info(L"Batería", L"")->read = [] { auto p = power(); if (p.BatteryFlag & 128 || p.BatteryLifePercent > 100) throw Err{L"Sin batería"}; return Val{p.BatteryLifePercent, fmt(L"%d %%", p.BatteryLifePercent)}; };
    it->info(L"Energía", L"")->read = [] { auto p = power(); return Val{p.ACLineStatus, powerText(p.ACLineStatus, p.BatteryFlag, p.BatteryLifePercent, p.BatteryLifeTime)}; };
    Cell c = cell(); if (!fake().empty()) c = {53000, 48200, 212, true}; if (c.ok) { it->info(L"Salud de la batería", fmt(L"%d %%", min(100, (int)lround(100. * c.full / c.design)))); if (c.cycles) it->info(L"Cargas completas", fmt(L"%lu", c.cycles)); }
    wstring g; for (auto& i : r) if (i->group == G::Gpu) { i->built = true; g += (g.empty() ? L"" : L" y ") + i->name; } if (!g.empty()) it->info(L"Gráfica", g); r.push_back(it);
    for (auto& i : r) if (i->group == G::Keyboard && i->built) return;   // ya apareció con sus luces
    auto k = make_shared<Item>(); k->group = G::Keyboard; k->built = true; k->name = L"Teclado de la laptop"; typing(k); r.push_back(k);   // suele ir por dentro (PS/2 o I2C) y no aparece entre los de USB
}

// ---------- Audífonos Bluetooth ----------
// Windows une todas las piezas de un aparato con el mismo contenedor: el sonido, el modelo (Bluetooth SIG) y la batería que él mismo enseña en Configuración.
static const DEVPROPKEY BtBattery = {{0x104EA319, 0x6EE2, 0x4701, {0xBD, 0x47, 0x8D, 0xDB, 0xF4, 0x25, 0xBB, 0xE5}}, 2};
struct Bt { wstring id, name; int pct = -1; };
static std::map<wstring, Bt> btAll() {
    std::map<wstring, Bt> r; for (auto e : {L"BTHENUM", L"BTHLE", L"BTHLEDEVICE", L"BTHHFENUM"}) {
        HDEVINFO s = SetupDiGetClassDevsW(0, e, 0, DIGCF_ALLCLASSES | DIGCF_PRESENT); if (s == INVALID_HANDLE_VALUE) continue; SP_DEVINFO_DATA d; d.cbSize = sizeof d;
        for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) { GUID g; DEVPROPTYPE t; wchar_t b[64], hw[1024] = L"", b2[256] = L""; if (!SetupDiGetDevicePropertyW(s, &d, &DEVPKEY_Device_ContainerId, &t, (BYTE*)&g, sizeof g, 0, 0) || t != DEVPROP_TYPE_GUID || !StringFromGUID2(g, b, 64)) continue; auto& x = r[b];
            if (SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_HARDWAREID, 0, (BYTE*)hw, sizeof hw - 4, 0) && x.id.empty()) x.id = usbId(hw); BYTE p = 0; if (SetupDiGetDevicePropertyW(s, &d, &BtBattery, &t, &p, 1, 0, 0) && t == DEVPROP_TYPE_BYTE && p <= 100) x.pct = p;
            wchar_t q[300] = L""; if (x.name.empty() && SetupDiGetDeviceInstanceIdW(s, &d, q, 300, 0) && has(q, L"\\dev_") && SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_FRIENDLYNAME, 0, (BYTE*)b2, sizeof b2 - 2, 0)) x.name = b2; }
        SetupDiDestroyDeviceInfoList(s); } return r;
}
static wstring btPick(const std::map<wstring, Bt>& all, const wstring& id) { wstring n; for (auto& [box, b] : all) if (b.id == id && !b.name.empty()) { if (!n.empty() && n != b.name) return L""; n = b.name; } return n; }   // el mismo número lo usan marcas distintas: con dos a la vez no se sabe cuál es cuál
wstring btName(const wstring& id) { return noSerial(btPick(btAll(), id)); }   // el nombre con el que se emparejó
void bluetoothRest(vector<ItemP>& r) {             // ratones y teclados por Bluetooth: su batería también la enseña Windows
    bool any = false; auto mine = [](const ItemP& i) { return (i->group == G::Mouse || i->group == G::Keyboard) && !i->built && !i->usb.empty() && !i->get(L"Batería"); }; for (auto& i : r) any |= mine(i); if (!any) return; auto all = btAll();
    for (auto& i : r) if (mine(i)) for (auto& [box, b] : all) if (b.pct >= 0 && b.id == i->usb) { wstring k = box; i->info(L"Batería", L"")->read = [k] { auto l = btAll(); auto a = l.find(k); if (a == l.end() || a->second.pct < 0) throw Err{L"Sin leer"}; return Val{a->second.pct, fmt(L"%d %%", a->second.pct)}; }; break; }
}
void bluetooth(vector<ItemP>& r) {
#ifdef PRUEBA
    if (auto q = _wgetenv(L"BLUETOOTH")) { auto it = make_shared<Item>(); it->group = G::Out; it->ears = true; it->name = L"Auriculares (AirPods de prueba)"; it->id = L"bt"; it->usb = q; auto c = it->add(L"Volumen", Kind::Range); c->unit = L" %"; c->val = 45; it->add(L"Balance", Kind::Range)->min = -100; it->add(L"Silenciado", Kind::Toggle); it->add(L"Principal", Kind::Toggle)->val = 1; c = it->info(L"Batería", L"80 %"); c->val = 80; r.push_back(it); return; }
#endif
    bool any = false; for (auto& i : r) any |= !i->box.empty() && (i->group == G::Mic || i->group == G::Out); if (!any) return; auto all = btAll();
    for (auto& i : r) if (!i->box.empty() && (i->group == G::Mic || i->group == G::Out)) { auto a = all.find(i->box); if (a == all.end()) continue; if (i->usb.empty()) i->usb = a->second.id; if (a->second.pct < 0 || i->group != G::Out) continue; wstring box = i->box;
        i->info(L"Batería", L"")->read = [box] { auto l = btAll(); auto a = l.find(box); if (a == l.end() || a->second.pct < 0) throw Err{L"Sin leer"}; return Val{a->second.pct, fmt(L"%d %%", a->second.pct)}; }; }
}
#ifdef PRUEBA
int checkLaptop(const wchar_t* out) {
    FILE* f = _wfopen(out, L"wb"); int bad = 0; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); };
    t("HP", laptopFrom(L"HP", L"HP ZBook Firefly 14 inch G8 Mobile Workstation PC", L"103C_5336AN HP ZBook") == L"HP ZBook Firefly 14 G8"); t("Lenovo", laptopFrom(L"LENOVO", L"20XW004AUS", L"ThinkPad X1 Carbon Gen 9") == L"Lenovo ThinkPad X1 Carbon Gen 9"); t("Dell", laptopFrom(L"Dell Inc.", L"XPS 15 9520", L"XPS") == L"Dell XPS 15 9520"); t("ASUS", laptopFrom(L"ASUSTeK COMPUTER INC.", L"ROG Zephyrus G14 GA402RJ", L"") == L"ASUS ROG Zephyrus G14 GA402RJ"); t("sin nombre", laptopFrom(L"", L"System Product Name", L"") == L"Tu laptop" && laptopFrom(L"Acer", L"Default string", L"") == L"Laptop Acer");
    t("energia", powerText(0, 0, 84, 12240) == L"Quedan 3 h 24 min" && powerText(0, 0, 9, 1500) == L"Quedan 25 min" && powerText(1, 8, 50, ~0u) == L"Cargando" && powerText(1, 1, 100, ~0u) == L"Enchufada y cargada" && powerText(1, 0, 60, ~0u) == L"Enchufada, sin cargar" && powerText(0, 1, 90, ~0u) == L"Con batería" && powerText(1, 128, 255, ~0u) == L"Sin batería");
    t("microfono propio", builtInMic(L"Varios micrófonos (Intel® Smart Sound Technology for Digital Microphones)", L"INTELAUDIO") && !builtInMic(L"Micrófono (Yeti)", L"USB") && !builtInMic(L"Micrófono (Realtek)", L"HDAUDIO"));
    auto by = [](const wchar_t* id) { auto m = model(L"amcp", L"Auriculares (los de Ana)", id); return m ? m->name : wstring(); }; t("AirPods por su numero", by(L"004c:2013") == L"AirPods 3" && by(L"004c:2024") == L"AirPods Pro 2" && by(L"004c:200e") == L"AirPods Pro" && by(L"004c:201f") == L"AirPods Max" && by(L"004c:ffff").empty()); t("AirPods por su nombre", model(L"a", L"Auriculares (AirPods)", L"")->name == L"AirPods");
    { std::map<wstring, Bt> l; l[L"a"] = {L"32c2:6621", L"HY-BT Mouse"}; l[L"b"] = {L"0c45:fefe", L"AK820 BT"}; t("nombre por Bluetooth", btPick(l, L"0c45:fefe") == L"AK820 BT" && btPick(l, L"ffff:0001").empty()); l[L"c"] = {L"0c45:fefe", L"Otro"}; t("dos con el mismo numero: sin nombre", btPick(l, L"0c45:fefe").empty()); }
    t("numero Bluetooth", usbId(L"BTHENUM\\{0000110b-0000-1000-8000-00805f9b34fb}_VID&0001004c_PID&2013") == L"004c:2013"); int v = 0; bool lap = isLaptop(), b = bright(-1, v); fprintf(f, "aqui: laptop %d, brillo %d, bateria %d, aparatos Bluetooth %d\n", lap, b, cell().ok, (int)btAll().size()); t("un PC de mesa no es laptop", lap || !b); fclose(f); return bad;
}
#endif
