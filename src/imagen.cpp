// SPDX-License-Identifier: GPL-3.0-only
// La imagen que cada persona pone a su equipo: se recorta, se le quita el fondo blanco y se guarda solo en su PC
#include "core.h"
#include <objidl.h>
#include <shellapi.h>
using std::max; using std::min;
#include <gdiplus.h>
namespace gx = Gdiplus; typedef std::unique_ptr<gx::Bitmap> Bmp;
wstring photosUrl() { wstring s = server(); return s.empty() ? s : s + L"fotos/"; }   // cada foto se llama como dice src/catalogo.txt
static Bmp good(gx::Bitmap* b) { Bmp r(b); if (r && (r->GetLastStatus() != gx::Ok || !r->GetWidth() || r->GetWidth() > 16000 || r->GetHeight() > 16000)) r.reset(); return r; }
static Bmp copied(HWND w) {                        // lo que se copió en el navegador o en el Explorador
    Bmp r; if (!OpenClipboard(w)) return r;
    if (HGLOBAL g = GetClipboardData(RegisterClipboardFormatW(L"PNG"))) { if (void* p = GlobalLock(g)) { SIZE_T n = GlobalSize(g); if (HGLOBAL c = GlobalAlloc(GMEM_MOVEABLE, n)) { memcpy(GlobalLock(c), p, n); GlobalUnlock(c); IStream* s = 0; if (SUCCEEDED(CreateStreamOnHGlobal(c, TRUE, &s))) { Bmp t = good(new gx::Bitmap(s)); if (t) r = good(t->Clone(0, 0, t->GetWidth(), t->GetHeight(), PixelFormat32bppARGB)); t.reset(); s->Release(); } } GlobalUnlock(g); } }
    if (!r) if (HANDLE d = GetClipboardData(CF_HDROP)) { wchar_t f[MAX_PATH]; if (DragQueryFileW((HDROP)d, 0, f, MAX_PATH)) r = good(new gx::Bitmap(f)); }
    if (!r) if (HANDLE b = GetClipboardData(CF_BITMAP)) r = good(new gx::Bitmap((HBITMAP)b, 0));
    CloseClipboard(); return r;
}
static void cutout(BYTE* p, int w, int h) {        // quita el blanco que toca el borde; el blanco de dentro del producto se queda
    auto at = [&](int i) { return p + 4 * i; }; int n = w * h, edge = 0, light = 0; for (int i = 0; i < n; i++) if (at(i)[3] < 250) return; auto pale = [&](int i, int k) { auto q = at(i); return q[0] >= k && q[1] >= k && q[2] >= k; };
    vector<int> l; vector<char> out(n); auto add = [&](int i) { if (!out[i] && pale(i, 246)) out[i] = 1, l.push_back(i); }; for (int i = 0; i < n; i++) { int x = i % w, y = i / w; if (x && y && x < w - 1 && y < h - 1) continue; edge++; light += pale(i, 246); } if (light * 10 < edge * 8) return;   // no es una foto con fondo blanco
    for (int i = 0; i < n; i++) { int x = i % w, y = i / w; if (!x || !y || x == w - 1 || y == h - 1) add(i); } for (size_t k = 0; k < l.size(); k++) { int i = l[k], x = i % w; if (x) add(i - 1); if (x < w - 1) add(i + 1); if (i >= w) add(i - w); if (i < n - w) add(i + w); }
    if ((int)l.size() > n / 100 * 97) return;
    for (int i : l) at(i)[3] = 0; for (int i = 0; i < n; i++) { int x = i % w; if (out[i] || !((x && out[i - 1]) || (x < w - 1 && out[i + 1]) || (i >= w && out[i - w]) || (i < n - w && out[i + w]))) continue; auto q = at(i); int d = min(q[0], min(q[1], q[2])), a = max(40, min(255, (255 - d) * 3)); for (int c = 0; c < 3; c++) q[c] = max(0, min(255, 255 - (255 - q[c]) * 255 / a)); q[3] = a; }   // contorno sin halo
}
bool setPicture(HWND w, const wstring& from, const wstring& to) {   // from vacío: lo copiado
    Bmp a = from.empty() ? copied(w) : good(new gx::Bitmap(from.c_str())); if (!a) return false; const int M = 900; float z = min(1.f, (float)M / max(a->GetWidth(), a->GetHeight())); int iw = max(1, (int)(a->GetWidth() * z)), ih = max(1, (int)(a->GetHeight() * z)); gx::Bitmap b(iw, ih, PixelFormat32bppARGB);
    { gx::Graphics g(&b); g.SetInterpolationMode(gx::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gx::ImageAttributes at; at.SetWrapMode(gx::WrapModeTileFlipXY); g.DrawImage(a.get(), gx::Rect(0, 0, iw, ih), 0, 0, a->GetWidth(), a->GetHeight(), gx::UnitPixel, &at); } a.reset();
    gx::BitmapData d; gx::Rect all(0, 0, iw, ih); if (b.LockBits(&all, gx::ImageLockModeRead | gx::ImageLockModeWrite, PixelFormat32bppARGB, &d) != gx::Ok) return false; auto p = (BYTE*)d.Scan0; if (d.Stride == iw * 4) cutout(p, iw, ih); int x0 = iw, y0 = ih, x1 = -1, y1 = -1; for (int y = 0; y < ih; y++) for (int x = 0; x < iw; x++) if (p[y * d.Stride + x * 4 + 3] > 8) x0 = min(x0, x), x1 = max(x1, x), y0 = min(y0, y), y1 = max(y1, y); b.UnlockBits(&d); if (x1 - x0 < 8 || y1 - y0 < 8) return false;
    int cw = x1 - x0 + 1, ch = y1 - y0 + 1; gx::Bitmap o(cw + 52, ch + 52, PixelFormat32bppARGB); { gx::Graphics g(&o); g.SetInterpolationMode(gx::InterpolationModeNearestNeighbor); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); g.DrawImage(&b, gx::Rect(26, 26, cw, ch), x0, y0, cw, ch, gx::UnitPixel); }   // el mismo margen que los modelos 3D
    static const CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}}; wstring t = to + L".tmp"; if (o.Save(t.c_str(), &png, 0) != gx::Ok) { DeleteFileW(t.c_str()); return false; } return MoveFileExW(t.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
}
bool screenPicture(const wstring& from, int w, int h, bool fill, vector<DWORD>& px) {   // para la pantallita de un teclado: llenándola o entera, sobre negro
    Bmp a = good(new gx::Bitmap(from.c_str())); if (!a) return false; if (UINT n = a->GetPropertyItemSize(PropertyTagOrientation)) { vector<BYTE> b(n); auto p = (gx::PropertyItem*)b.data(); if (a->GetPropertyItem(PropertyTagOrientation, n, p) == gx::Ok && p->type == PropertyTagTypeShort) { static const gx::RotateFlipType R[] = {gx::RotateNoneFlipNone, gx::RotateNoneFlipX, gx::Rotate180FlipNone, gx::Rotate180FlipX, gx::Rotate90FlipX, gx::Rotate90FlipNone, gx::Rotate270FlipX, gx::Rotate270FlipNone}; int o = *(WORD*)p->value; if (o > 1 && o < 9) a->RotateFlip(R[o - 1]); } }
    int iw = a->GetWidth(), ih = a->GetHeight(); double z = fill ? max((double)w / iw, (double)h / ih) : min((double)w / iw, (double)h / ih); int nw = max(1, (int)ceil(iw * z)), nh = max(1, (int)ceil(ih * z)); vector<DWORD> o(w * h); gx::Bitmap b(w, h, w * 4, PixelFormat32bppRGB, (BYTE*)o.data());
    { gx::Graphics g(&b); g.Clear(gx::Color(0, 0, 0)); g.SetInterpolationMode(gx::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(gx::PixelOffsetModeHalf); gx::ImageAttributes at; at.SetWrapMode(gx::WrapModeTileFlipXY); if (g.DrawImage(a.get(), gx::Rect((w - nw) / 2, (h - nh) / 2, nw, nh), 0, 0, iw, ih, gx::UnitPixel, &at) != gx::Ok) return false; } px = std::move(o); return true;
}
bool getPicture(const wstring& url, const wstring& to) {
    wstring t = to + L".baja"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; int c = fetch(url, 8 << 20, [&](const BYTE* p, DWORD n) { DWORD k; return WriteFile(h, p, n, &k, 0) && k == n; }); CloseHandle(h); bool ok = c == 200 && setPicture(0, t, to); DeleteFileW(t.c_str()); return ok;
}
static bool there(const wstring& f) { return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool photoMissing(const wstring& shot, const wstring& dir, const wstring& to) {   // ni la tiene, ni la quitó, ni acaba de fallar: tras un fallo se espera una hora
    wstring s = dir + L"\\" + shot; if ((!to.empty() && there(to)) || there(s + L".png") || there(s + L".quitada")) return false; WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW((s + L".txt").c_str(), GetFileExInfoStandard, &d)) return true;
    FILETIME n; GetSystemTimeAsFileTime(&n); auto v = [](FILETIME t) { return (long long)t.dwHighDateTime << 32 | t.dwLowDateTime; }; long long e = v(n) - v(d.ftLastWriteTime); return e < 0 || e > 36000000000LL;
}
static bool getRaw(const wstring& url, const wstring& to) {   // sin recortar: su tamaño ya coincide con el modelo 3D
    wstring t = to + L".baja"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; int c = fetch(url, 8 << 20, [&](const BYTE* p, DWORD n) { DWORD k; return WriteFile(h, p, n, &k, 0) && k == n; }); CloseHandle(h); bool ok = false; if (c == 200) { Gdiplus::Bitmap b(t.c_str()); ok = b.GetLastStatus() == Gdiplus::Ok; }
    if (ok) ok = MoveFileExW(t.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING); if (!ok) DeleteFileW(t.c_str()); return ok;
}
bool photoOnce(const wstring& shot, const wstring& dir, const wstring& to) {   // cada foto se baja una sola vez: si la persona la quita y la vuelve a pedir, sale de esta carpeta
    CreateDirectoryW(dir.c_str(), 0); wstring s = dir + L"\\" + shot; if (!there(s + L".png")) MoveFileW((s + L".quitada").c_str(), (s + L".png").c_str()); if (!there(s + L".png") && !(to.empty() ? getRaw : getPicture)(photosUrl() + shot + L".png", s + L".png")) { saveText(s + L".txt", L"No se pudo descargar. Dubhub espera una hora antes de volver a intentarlo.\n"); return false; }
    DeleteFileW((s + L".txt").c_str()); return to.empty() || CopyFileW((s + L".png").c_str(), to.c_str(), 0);
}
