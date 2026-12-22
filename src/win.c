/* Saturn 48 - Windows front end. GPL v2 or later (see LICENSE). */
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wininet.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include "engine.h"
#include "unzip.h"

#define APP L"Saturn 48"
#define VER L"1.0"
#define ROM_URL L"https://www.hpcalc.org/hp48/pc/emulators/gxrom-r.zip"
#define ROM_PAGE L"https://www.hpcalc.org/details/4368"
#define ROM_CRC 0x8a759934u

/* ---------- GDI+ flat API ---------- */
typedef struct { UINT32 v; void *cb; BOOL a, b; } GdipIn;
typedef struct { float x, y, w, h; } RF;
typedef struct { float x, y; } PF;
#define G(n) int WINAPI n
G(GdiplusStartup)(ULONG_PTR *, GdipIn *, void *);
G(GdipCreateFromHDC)(HDC, void **); G(GdipDeleteGraphics)(void *);
G(GdipSetSmoothingMode)(void *, int); G(GdipSetTextRenderingHint)(void *, int); G(GdipSetPixelOffsetMode)(void *, int);
G(GdipCreateSolidFill)(UINT32, void **); G(GdipDeleteBrush)(void *);
G(GdipCreateLineBrush)(const PF *, const PF *, UINT32, UINT32, int, void **);
G(GdipCreatePen1)(UINT32, float, int, void **); G(GdipDeletePen)(void *);
G(GdipCreatePath)(int, void **); G(GdipDeletePath)(void *); G(GdipClosePathFigure)(void *);
G(GdipAddPathArc)(void *, float, float, float, float, float, float);
G(GdipFillPath)(void *, void *, void *); G(GdipDrawPath)(void *, void *, void *);
G(GdipFillPolygon)(void *, void *, const PF *, int, int); G(GdipDrawLines)(void *, void *, const PF *, int);
G(GdipCreateFontFamilyFromName)(const WCHAR *, void *, void **); G(GdipDeleteFontFamily)(void *);
G(GdipCreateFont)(void *, float, int, int, void **); G(GdipDeleteFont)(void *);
G(GdipCreateStringFormat)(int, LANGID, void **); G(GdipDeleteStringFormat)(void *);
G(GdipSetStringFormatAlign)(void *, int); G(GdipSetStringFormatLineAlign)(void *, int);
G(GdipDrawString)(void *, const WCHAR *, int, void *, const RF *, void *, void *);
G(GdipMeasureString)(void *, const WCHAR *, int, void *, const RF *, void *, RF *, int *, int *);

/* ---------- key table ---------- */
#define DW 440.f
#define DH 818.f
#define KY 300.f
#define KP 56.f
enum { SY_NONE, SY_UP, SY_DOWN, SY_LEFT, SY_RIGHT, SY_BS, SY_SHL, SY_SHR };
typedef struct { const WCHAR *t; int sym; const WCHAR *l, *r, *a; } Key;
static const Key K[NUM_KEYS] = {
    {L"", 0, 0, 0, L"A"}, {L"", 0, 0, 0, L"B"}, {L"", 0, 0, 0, L"C"}, {L"", 0, 0, 0, L"D"}, {L"", 0, 0, 0, L"E"}, {L"", 0, 0, 0, L"F"},
    {L"MTH", 0, L"RAD", L"POLAR", L"G"}, {L"PRG", 0, L"CHARS", 0, L"H"}, {L"CST", 0, L"MODES", 0, L"I"},
    {L"VAR", 0, L"MEMORY", 0, L"J"}, {0, SY_UP, L"STACK", 0, L"K"}, {L"NXT", 0, L"PREV", L"MENU", L"L"},
    {L"'", 0, L"UP", L"HOME", L"M"}, {L"STO", 0, L"DEF", L"RCL", L"N"}, {L"EVAL", 0, L"\x2192NUM", L"UNDO", L"O"},
    {0, SY_LEFT, L"PICTURE", 0, L"P"}, {0, SY_DOWN, L"VIEW", 0, L"Q"}, {0, SY_RIGHT, L"SWAP", 0, L"R"},
    {L"SIN", 0, L"ASIN", L"\x2202", L"S"}, {L"COS", 0, L"ACOS", L"\x222B", L"T"}, {L"TAN", 0, L"ATAN", L"\x03A3", L"U"},
    {L"\x221Ax", 0, L"x\x00B2", L"\x02E3\x221Ay", L"V"}, {L"y\x02E3", 0, L"10\x02E3", L"LOG", L"W"}, {L"1/x", 0, L"e\x02E3", L"LN", L"X"},
    {L"ENTER", 0, L"EQUATION", L"MATRIX", 0}, {L"+/\x2212", 0, L"EDIT", L"CMD", L"Y"}, {L"EEX", 0, L"PURG", L"ARG", L"Z"},
    {L"DEL", 0, L"CLEAR", 0, 0}, {0, SY_BS, L"DROP", 0, 0},
    {L"\x03B1", 0, L"USER", L"ENTRY", 0}, {L"7", 0, 0, L"SOLVE", 0}, {L"8", 0, 0, L"PLOT", 0}, {L"9", 0, 0, L"SYMBOLIC", 0}, {L"\x00F7", 0, L"( )", L"#", 0},
    {0, SY_SHL, 0, 0, 0}, {L"4", 0, 0, L"TIME", 0}, {L"5", 0, 0, L"STAT", 0}, {L"6", 0, 0, L"UNITS", 0}, {L"\x00D7", 0, L"[ ]", L"_", 0},
    {0, SY_SHR, 0, 0, 0}, {L"1", 0, 0, L"I/O", 0}, {L"2", 0, 0, L"LIBRARY", 0}, {L"3", 0, 0, L"EQ LIB", 0}, {L"\x2212", 0, L"\x00AB \x00BB", L"\" \"", 0},
    {L"ON", 0, L"CONT", L"OFF", 0}, {L"0", 0, L"=", L"\x2192", 0}, {L".", 0, L",", L"\x21B5", 0}, {L"SPC", 0, L"\x03C0", L"\x2220", 0}, {L"+", 0, L"{ }", L": :", 0}};
static RF kr[NUM_KEYS];
static void layout_keys(void)
{
    int i = 0;
    for (int r = 0; r < 9; r++) {
        float y = KY + r * KP;
        if (r < 4) for (int c = 0; c < 6; c++) kr[i++] = (RF){24 + c * 67.2f, y + (r ? 0 : 6), 56, r ? 33 : 24};
        else if (r == 4) {
            kr[i++] = (RF){24, y, 123.2f, 33};
            for (int c = 2; c < 6; c++) kr[i++] = (RF){24 + c * 67.2f, y, 56, 33};
        } else for (int c = 0; c < 5; c++) kr[i++] = (RF){24 + c * 82.f, y, 64, 34};
    }
}
#define C_L 0xFFC3A2F2u
#define C_R 0xFF55D6B4u

/* ---------- state ---------- */
static HWND wnd;
static HINSTANCE inst;
static CRITICAL_SECTION lock;
static volatile bool running = true;
static volatile LONG speed = 1;
static bool sound = true, topmost;
static int lcd_theme, view_pct;
static bool latched[NUM_KEYS], kdown[NUM_KEYS];
static uint8_t lcd[LCD_W * LCD_H];
static bool lcd_on;
static unsigned ann;
static int contrast = 12, mouse_key = -1, cw, ch;
static WCHAR dir[MAX_PATH];
static HDC face_dc; static HBITMAP face_bm;
enum { WM_LCD = WM_APP + 1, WM_COPYTEXT, WM_FIRSTRUN, WM_NOTE };
static WCHAR toast[200]; static DWORD toast_until;

static void path_of(WCHAR *o, const WCHAR *f) { swprintf(o, MAX_PATH, L"%ls\\%ls", dir, f); }
static void note(const WCHAR *s) { lstrcpynW(toast, s, 200); DWORD d = 1200 + 45 * lstrlenW(s); toast_until = GetTickCount() + d; SetTimer(wnd, 1, d + 50, NULL); InvalidateRect(wnd, NULL, FALSE); }
static void note_a(const char *s) { WCHAR w[200]; MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 200); note(w); }

/* ---------- files ---------- */
static uint8_t *read_file(const WCHAR *p, size_t *n)
{
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD sz = GetFileSize(h, NULL), got = 0;
    uint8_t *b = sz <= (8u << 20) ? malloc(sz + 1) : NULL;
    if (b && (!ReadFile(h, b, sz, &got, NULL) || got != sz)) { free(b); b = NULL; }
    CloseHandle(h);
    *n = got;
    return b;
}
static bool write_file(const WCHAR *p, const void *b, size_t n)
{
    WCHAR t[MAX_PATH + 8];
    swprintf(t, MAX_PATH + 8, L"%ls.tmp", p);
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    bool ok = WriteFile(h, b, (DWORD)n, &w, NULL) && w == n && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok) ok = MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileW(t);
    return ok;
}
static bool save_state(void)
{
    if (!eng_has_rom()) return true;
    size_t n = eng_save(NULL, 0);
    uint8_t *b = malloc(n);
    if (!b) return false;
    EnterCriticalSection(&lock);
    n = eng_save(b, n);
    LeaveCriticalSection(&lock);
    WCHAR p[MAX_PATH]; path_of(p, L"memory.sav");
    bool ok = n && write_file(p, b, n);
    free(b);
    return ok;
}
static int64_t wall_ticks(void)
{
    SYSTEMTIME st; FILETIME ft; ULARGE_INTEGER u;
    GetLocalTime(&st); SystemTimeToFileTime(&st, &ft);
    u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    int64_t us = (int64_t)(u.QuadPart / 10) - 11644473600000000LL;
    return us / 1000000 * 8192 + us % 1000000 * 8192 / 1000000 + 0x1CF2E8F800000LL;
}

/* ---------- sound ---------- */
static uint8_t *wav;
static void beep(int hz, int ms)
{
    enum { SR = 44100 };
    if (!sound) return;
    if (ms > 60000) ms = 60000;
    PlaySoundW(NULL, NULL, 0);
    free(wav);
    uint32_t n = (uint32_t)((int64_t)SR * ms / 1000), d = n * 2;
    if (!(wav = malloc(44 + d))) return;
    uint32_t h[11] = {0x46464952, 36 + d, 0x45564157, 0x20746d66, 16, 0x00010001, SR, SR * 2, 0x00100002, 0x61746164, d};
    memcpy(wav, h, 44);
    int16_t *s = (int16_t *)(wav + 44);
    double ph = 0, lp = 0;
    for (uint32_t i = 0; i < n; i++) {
        ph += (double)hz / SR; ph -= floor(ph);
        lp += ((ph < .5 ? 1 : -1) - lp) * .45; /* take the harsh edge off */
        double env = 1; if (i < 100) env = i / 100.; if (n - i < 100) env = (n - i) / 100.;
        s[i] = (int16_t)(lp * env * 5200);
    }
    PlaySoundW((LPCWSTR)wav, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

/* ---------- copy level 1 (asks the calculator to run ->STR when needed) ---------- */
static volatile int copy_state; /* 0 none, 1 waiting for ->STR */
static char *copy_buf;
static DWORD copy_t0;
static void copy_step(void) /* engine thread, lock held */
{
    if (copy_state != 1) return;
    if (GetTickCount() - copy_t0 > 15000) { copy_state = 0; return; }
    if (eng_queue_len() || !eng_ready() || GetTickCount() - copy_t0 < 300) return;
    int n = eng_level_text(1, copy_buf, 300000);
    eng_queue_tap(28); /* drop the text again */
    copy_state = 0;
    if (n >= 0) PostMessageW(wnd, WM_COPYTEXT, n, 0);
}
static void queue_arrow_str(bool to)
{
    int seq[] = {29, 29};
    for (int i = 0; i < 2; i++) eng_queue_tap(seq[i]);
    if (to) { eng_queue_tap(39); eng_queue_tap(45); }
    eng_queue_tap(18); eng_queue_tap(19); eng_queue_tap(17);
    if (!to) { eng_queue_tap(39); eng_queue_tap(45); }
    eng_queue_tap(24);
}

static void chars_step(void);
/* ---------- engine thread ---------- */
static DWORD WINAPI engine_main(void *u)
{
    (void)u;
    LARGE_INTEGER f, t0, t;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    double done = 0;
    while (running) {
        QueryPerformanceCounter(&t);
        double due = (double)(t.QuadPart - t0.QuadPart) * 8192 / f.QuadPart;
        if (due - done > 8192 * 3) { /* the PC was asleep: resync the clock */
            t0 = t; due = done = 0;
            EnterCriticalSection(&lock);
            if (eng_has_rom() && eng_idle()) eng_set_clock(wall_ticks());
            LeaveCriticalSection(&lock);
        }
        int n = (int)(due - done);
        if (n > 410) { n = 410; if (due - done > 2048) done = due - 410; }
        if (n > 0) {
            uint8_t px[LCD_W * LCD_H];
            EnterCriticalSection(&lock);
            eng_run(n, speed);
            copy_step();
            chars_step();
            memset(px, 0, sizeof px);
            bool on = eng_lcd(px);
            unsigned a = eng_annunciators();
            int c = eng_contrast();
            bool ch_ = on != lcd_on || a != ann || c != contrast || memcmp(px, lcd, sizeof px);
            if (ch_) { memcpy(lcd, px, sizeof px); lcd_on = on; ann = a; contrast = c; }
            LeaveCriticalSection(&lock);
            if (ch_) PostMessageW(wnd, WM_LCD, 0, 0);
            done += n;
        }
        Sleep(8);
    }
    return 0;
}

/* ---------- drawing ---------- */
static float S, OX, OY;
static void *g;
static void *solid(UINT32 c) { void *b; GdipCreateSolidFill(c, &b); return b; }
static void rrect(RF r, float rad, UINT32 c1, UINT32 c2, UINT32 edge, float ew)
{
    void *p, *b; float x = OX + r.x * S, y = OY + r.y * S, w = r.w * S, h = r.h * S, d = rad * 2 * S;
    GdipCreatePath(0, &p);
    GdipAddPathArc(p, x, y, d, d, 180, 90); GdipAddPathArc(p, x + w - d, y, d, d, 270, 90);
    GdipAddPathArc(p, x + w - d, y + h - d, d, d, 0, 90); GdipAddPathArc(p, x, y + h - d, d, d, 90, 90);
    GdipClosePathFigure(p);
    PF a = {x, y - 1}, z = {x, y + h + 1};
    if (c1 == c2) b = solid(c1); else GdipCreateLineBrush(&a, &z, c1, c2, 0, &b);
    GdipFillPath(g, b, p); GdipDeleteBrush(b);
    if (edge) { void *pn; GdipCreatePen1(edge, ew * S, 2, &pn); GdipDrawPath(g, pn, p); GdipDeletePen(pn); }
    GdipDeletePath(p);
}
/* align: 0 left, 1 centre, 2 right */
static float measured; static bool measure_only;
static void text(const WCHAR *t, float x, float y, float w, float h, float sz, int bold, UINT32 c, int al)
{
    void *ff = NULL, *fo, *sf, *b = solid(c);
    if (GdipCreateFontFamilyFromName(bold ? L"Segoe UI Semibold" : L"Segoe UI", NULL, &ff)) bold = bold ? 1 : 0;
    else bold = 0;
    if (!ff && GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &ff) && GdipCreateFontFamilyFromName(L"Arial", NULL, &ff) &&
        GdipCreateFontFamilyFromName(L"DejaVu Sans", NULL, &ff) && GdipCreateFontFamilyFromName(L"Tahoma", NULL, &ff)) { GdipDeleteBrush(b); return; }
    GdipCreateFont(ff, sz * S, bold, 2, &fo);
    GdipCreateStringFormat(t == toast ? 0x4000 : 0x5000, 0, &sf);
    GdipSetStringFormatAlign(sf, al); GdipSetStringFormatLineAlign(sf, 1);
    RF r = {OX + x * S, OY + y * S, w * S, h * S};
    if (measure_only) { RF o = {0, 0, 0, 0}; r.w = 9999; GdipMeasureString(g, t, -1, fo, &r, sf, &o, NULL, NULL); measured = o.w / S - sz * .30f; }
    else GdipDrawString(g, t, -1, fo, &r, sf, b);
    GdipDeleteStringFormat(sf); GdipDeleteFont(fo); GdipDeleteFontFamily(ff); GdipDeleteBrush(b);
}
static void poly(const float *p, int n, float cx, float cy, float k, UINT32 c)
{
    PF q[16]; for (int i = 0; i < n; i++) q[i] = (PF){OX + (cx + p[2 * i] * k) * S, OY + (cy + p[2 * i + 1] * k) * S};
    void *b = solid(c); GdipFillPolygon(g, b, q, n, 0); GdipDeleteBrush(b);
}
static void hook_arrow(float cx, float cy, int dirn, UINT32 c, float k) /* bent shift arrow */
{
    static const float hd[] = {-8, -3, -1, -8.5f, -1, 2.5f};
    static const float st[] = {-3, -4.6f, 7, -4.6f, 7, 8, 3.6f, 8, 3.6f, -1.4f, -3, -1.4f};
    float a[6], b[12];
    for (int i = 0; i < 6; i++) a[i] = i & 1 ? hd[i] : hd[i] * dirn;
    for (int i = 0; i < 12; i++) b[i] = i & 1 ? st[i] : st[i] * dirn;
    poly(a, 3, cx, cy, k, c); poly(b, 6, cx, cy, k, c);
}
static void draw_key(int i, bool dn)
{
    RF r = kr[i]; const Key *k = &K[i];
    UINT32 t = 0xFF565C67, b = 0xFF3A3F48, e = 0xFF14161A, fg = 0xFFF4F5F7;
    bool num = i >= 30 && i != 34 && i != 39 && i != 44;
    if (num) { t = 0xFF6A717D; b = 0xFF4A505B; }
    if (i < 6) { t = 0xFFE3E6EA; b = 0xFFB4BAC3; }
    if (i == 34) { t = 0xFFA583DE; b = 0xFF7B56B8; }
    if (i == 39) { t = 0xFF3FBF9C; b = 0xFF23876C; }
    if (dn) { UINT32 q = t; t = b; b = q; }
    if (!dn) rrect((RF){r.x, r.y + 2.5f, r.w, r.h}, 6, 0xFF0E1013, 0xFF0E1013, 0, 0);
    else r.y += 2;
    rrect(r, 6, t, b, latched[i] ? 0xFFFFC857 : e, latched[i] ? 2.2f : 1);
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    static const float up[] = {0, -7, 8, 5, -8, 5}, dnp[] = {0, 7, 8, -5, -8, -5}, lf[] = {-7, 0, 5, -8, 5, 8}, rt[] = {7, 0, -5, -8, -5, 8},
                       bs[] = {-11, 0, -2, -8, -2, -3, 10, -3, 10, 3, -2, 3, -2, 8};
    switch (k->sym) {
    case SY_UP: poly(up, 3, cx, cy, 1, fg); break;
    case SY_DOWN: poly(dnp, 3, cx, cy, 1, fg); break;
    case SY_LEFT: poly(lf, 3, cx, cy, 1, fg); break;
    case SY_RIGHT: poly(rt, 3, cx, cy, 1, fg); break;
    case SY_BS: poly(bs, 7, cx, cy, 1, fg); break;
    case SY_SHL: hook_arrow(cx, cy, 1, 0xFFFFFFFF, 1.15f); break;
    case SY_SHR: hook_arrow(cx, cy, -1, 0xFFFFFFFF, 1.15f); break;
    default:
        if (*k->t) {
            float sz = num ? 21 : i == 29 ? 21 : i >= 21 && i <= 23 ? 16 : i == 12 ? 22 : 13.5f;
            if (i == 47) sz = 15;
            if (i >= 45 && i <= 46) sz = 22;
            text(k->t, r.x - 6, r.y + (i == 12 ? 5 : -1), r.w + 12, r.h, sz, 1, fg, 1);
        }
    }
}
static void draw_face(HDC dc)
{
    GdipCreateFromHDC(dc, &g);
    GdipSetSmoothingMode(g, 4); GdipSetTextRenderingHint(g, 4); GdipSetPixelOffsetMode(g, 4);
    RECT rc = {0, 0, cw, ch}; HBRUSH br = CreateSolidBrush(RGB(0x15, 0x16, 0x19)); FillRect(dc, &rc, br); DeleteObject(br);
    rrect((RF){3, 3, DW - 6, DH - 6}, 22, 0xFF3B4048, 0xFF23262B, 0xFF0B0C0E, 1.5f);
    text(L"SATURN 48", 26, 10, 200, 26, 15, 1, 0xFFE9EBEE, 0);
    text(L"GRAPHING  \x00B7  128K", 214, 10, 200, 26, 10.5f, 0, 0xFF9AA1AC, 2);
    rrect((RF){14, 40, DW - 28, 238}, 10, 0xFF0C0D0F, 0xFF17191D, 0xFF50565F, 1);
    for (int i = 0; i < NUM_KEYS; i++) {
        RF r = kr[i]; const Key *k = &K[i]; float y = r.y - 17.5f;
        float mid = r.x + r.w / 2;
        if (k->l && k->r) {
            float fs = 10.3f, lw, rw, room = i == 24 ? 130 : i >= 29 ? 80 : 64, gp = i == 24 ? 10 : 6;
            measure_only = true;
            text(k->l, 0, 0, 9, 9, fs, 1, 0, 0); lw = measured; text(k->r, 0, 0, 9, 9, fs, 1, 0, 0); rw = measured;
            measure_only = false;
            float tot = lw + gp + rw;
            if (tot > room) { float q = room / tot; fs *= q; lw *= q; rw *= q; tot = room; }
            float sp = mid - tot / 2 + lw;
            text(k->l, sp - 120 + fs * .15f, y, 120, 16, fs, 1, C_L, 2); text(k->r, sp + gp - fs * .15f, y, 120, 16, fs, 1, C_R, 0);
        } else if (k->l) text(k->l, mid - 50, y, 100, 16, 10.3f, 1, C_L, 1);
        else if (k->r) text(k->r, mid - 50, y, 100, 16, 10.3f, 1, C_R, 1);
        if (k->a) text(k->a, r.x + r.w - 1, r.y + r.h - 14, 14, 16, 10, 1, 0xFFDDE1E6, 0);
        if (i == K_ON) text(L"CANCEL", mid - 50, r.y + r.h + 1, 100, 14, 9, 1, 0xFFC9CED6, 1);
        draw_key(i, false);
    }
    GdipDeleteGraphics(g);
}
static UINT32 mix(UINT32 a, UINT32 b, double t)
{
    UINT32 o = 0xFF000000;
    for (int s = 0; s < 24; s += 8) o |= (UINT32)(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t + .5) << s;
    return o;
}
static const UINT32 TH[3][2] = {{0xFFA9BC9B, 0xFF1A2A33}, {0xFFD3D6D2, 0xFF17191C}, {0xFF10151A, 0xFF7FE3C0}};
static void lcd_colors(UINT32 *bg, UINT32 *fg)
{
    *bg = TH[lcd_theme][0];
    double k = (contrast - 2) / 9.0; if (k < .06) k = .06; if (k > 1) k = 1;
    *fg = mix(*bg, TH[lcd_theme][1], k);
}
static void draw_lcd(HDC dc)
{
    UINT32 bg, fg; lcd_colors(&bg, &fg);
    int x0 = (int)(OX + 22 * S), y0 = (int)(OY + 48 * S), w = (int)(396 * S), h = (int)(222 * S);
    static UINT32 *buf; static int bw, bh; static HBITMAP bm; static HDC mdc;
    if (w < 8 || h < 8) return;
    if (!mdc) mdc = CreateCompatibleDC(dc);
    if (w != bw || h != bh) {
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
        HBITMAP nb = CreateDIBSection(dc, &bi, 0, (void **)&buf, NULL, 0);
        SelectObject(mdc, nb); if (bm) DeleteObject(bm);
        bm = nb; bw = w; bh = h;
    }
    GdiFlush();
    int px = (int)(w / (LCD_W + 1.)); if (px < 1) px = 1;
    int lx = (w - px * LCD_W) / 2, ly = h - px * LCD_H - (int)(5 * S), gap = px >= 3 ? 1 : 0;
    UINT32 dim = mix(bg, fg, .035), edge = mix(fg, bg, .30);
    for (int i = 0; i < w * h; i++) buf[i] = bg;
    if (lcd_on)
        for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
            bool on = lcd[y * LCD_W + x];
            for (int j = 0; j < px; j++) {
                UINT32 *q = buf + (ly + y * px + j) * w + lx + x * px;
                if (ly + y * px + j < 0 || ly + y * px + j >= h) continue;
                for (int i = 0; i < px; i++) q[i] = on ? (gap && (i == px - 1 || j == px - 1) ? edge : fg) : (gap && (i == px - 1 || j == px - 1) ? bg : dim);
            }
        }
    /* annunciators */
    float ox = OX, oy = OY; OX = OY = 0;
    GdipCreateFromHDC(mdc, &g); GdipSetSmoothingMode(g, 4); GdipSetTextRenderingHint(g, 4); GdipSetPixelOffsetMode(g, 4);
    if (ann & 1) hook_arrow(28, 10, 1, fg, .85f);
    if (ann & 2) hook_arrow(94, 10, -1, fg, .85f);
    if (ann & 4) text(L"\x03B1", 150, 0, 20, 18, 17, 1, fg, 1);
    if (ann & 8) text(L"((\x2022))", 210, 1, 40, 18, 12, 1, fg, 1);
    if (ann & 16) { static const float hg[] = {-5, -7, 5, -7, -5, 7, 5, 7}; poly(hg, 4, 298, 10, 1, fg); }
    if (ann & 32) { static const float a1[] = {-9, -4, 3, -4, 3, -8, 9, -3, 3, 2, 3, -1, -9, -1}; poly(a1, 7, 362, 12, 1, fg); }
    if (toast_until && (int)(toast_until - GetTickCount()) > 0) {
        float th = lstrlenW(toast) > 50 ? 46 : 30;
        rrect((RF){10, 4, 376, th}, 8, 0xF5202329, 0xF5202329, 0xFF8890A0, 1);
        text(toast, 18, 4, 360, th, 13, 0, 0xFFFFFFFF, 1);
    }
    GdipDeleteGraphics(g); OX = ox; OY = oy;
    BitBlt(dc, x0, y0, w, h, mdc, 0, 0, SRCCOPY);
}
static void resize(int w, int h)
{
    cw = w; ch = h;
    S = w / DW < h / DH ? w / DW : h / DH;
    OX = (w - DW * S) / 2; OY = (h - DH * S) / 2;
    HDC dc = GetDC(wnd);
    if (!face_dc) face_dc = CreateCompatibleDC(dc);
    HBITMAP nb = CreateCompatibleBitmap(dc, w > 0 ? w : 1, h > 0 ? h : 1);
    SelectObject(face_dc, nb); if (face_bm) DeleteObject(face_bm); face_bm = nb;
    ReleaseDC(wnd, dc);
    draw_face(face_dc);
}
static void paint(HDC out)
{
    static HDC b; static HBITMAP bm; static int bw, bh;
    if (!b) b = CreateCompatibleDC(out);
    if (bw != cw || bh != ch) { HBITMAP n = CreateCompatibleBitmap(out, cw, ch); SelectObject(b, n); if (bm) DeleteObject(bm); bm = n; bw = cw; bh = ch; }
    BitBlt(b, 0, 0, cw, ch, face_dc, 0, 0, SRCCOPY);
    EnterCriticalSection(&lock); draw_lcd(b); LeaveCriticalSection(&lock);
    GdipCreateFromHDC(b, &g); GdipSetSmoothingMode(g, 4); GdipSetTextRenderingHint(g, 4); GdipSetPixelOffsetMode(g, 4);
    for (int i = 0; i < NUM_KEYS; i++) if (kdown[i] || latched[i]) draw_key(i, true);
    GdipDeleteGraphics(g);
    BitBlt(out, 0, 0, cw, ch, b, 0, 0, SRCCOPY);
}
static void redraw_key(int i)
{
    RECT r = {(int)(OX + (kr[i].x - 4) * S), (int)(OY + (kr[i].y - 4) * S), (int)(OX + (kr[i].x + kr[i].w + 4) * S) + 1, (int)(OY + (kr[i].y + kr[i].h + 6) * S) + 1};
    InvalidateRect(wnd, &r, FALSE);
}

/* ---------- input ---------- */
static int openers[64], nopen; /* brackets typed from the PC keyboard */
#define CQ 4096
static uint32_t cq[CQ]; static uint8_t cqs[CQ]; static unsigned cq_r, cq_w;
static void press(int k, bool dn)
{
    if (k < 0 || kdown[k] == dn || !eng_has_rom()) return;
    if (dn && copy_state && k != K_ON) return;
    static bool via_chars[NUM_KEYS];
    kdown[k] = dn;
    EnterCriticalSection(&lock);
    if (k == K_ON && dn) { copy_state = 0; cq_r = cq_w; eng_queue_clear(); }
    if (dn) via_chars[k] = cq_r != cq_w;
    if (!via_chars[k]) { eng_queue_key(k, dn); if (k == 24 || k == K_ON) nopen = 0; }
    else if (dn && cq_w - cq_r < CQ) cq[cq_w++ % CQ] = 0x10000 | k;
    LeaveCriticalSection(&lock);
    if (k == K_ON && dn) PlaySoundW(NULL, NULL, 0);
    redraw_key(k);
}
static void release_latches(void) { for (int i = 0; i < NUM_KEYS; i++) if (latched[i]) { latched[i] = false; press(i, false); redraw_key(i); } }
static void release_all(void) { for (int i = 0; i < NUM_KEYS; i++) { latched[i] = false; press(i, false); } mouse_key = -1; }
static int hit(int mx, int my)
{
    float x = (mx - OX) / S, y = (my - OY) / S;
    for (int i = 0; i < NUM_KEYS; i++) if (x >= kr[i].x - 4 && x < kr[i].x + kr[i].w + 4 && y >= kr[i].y - 5 && y < kr[i].y + kr[i].h + 5) return i;
    return -1;
}
static int vk_key(WPARAM v)
{
    switch (v) {
    case VK_RETURN: return 24; case VK_BACK: return 28; case VK_DELETE: return 27; case VK_ESCAPE: return K_ON;
    case VK_LEFT: return 15; case VK_RIGHT: return 17; case VK_UP: return 10; case VK_DOWN: return 16; case VK_TAB: return 29;
    case VK_PRIOR: return 11; case VK_F7: return 34; case VK_F8: return 39; case VK_F9: return 9;
    }
    return v >= VK_F1 && v <= VK_F6 ? (int)(v - VK_F1) : -1;
}
static const uint8_t letter_key[26] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26};
static bool do_char(WCHAR c, bool shift) /* engine thread, lock held, calculator has caught up */
{
    static const struct { WCHAR c; int8_t pre, key; bool alpha; } T[] = {
        {L'.', 0, 46, 0}, {L'+', 0, 48, 0}, {L'-', 0, 43, 0}, {L'*', 0, 38, 0}, {L'/', 0, 33, 0}, {L' ', 0, 47, 0}, {L'\'', 0, 12, 0},
        {L'(', 34, 33, 0}, {L'[', 34, 38, 0}, {L'{', 34, 48, 0}, {0xAB, 34, 43, 0}, {L'=', 34, 45, 0}, {L',', 34, 46, 0}, {0x3C0, 34, 47, 0},
        {L'#', 39, 33, 0}, {L'_', 39, 38, 0}, {L'"', 39, 43, 0}, {L':', 39, 48, 0}, {0x2220, 39, 47, 0}, {0x2192, 39, 45, 0},
        {L'<', 34, 41, 1}, {L'>', 39, 41, 1}, {0x2264, 34, 42, 1}, {0x2265, 39, 42, 1}, {0x2260, 39, 40, 1}, {L'$', 34, 35, 1}, {0xA3, 34, 36, 1},
        {L'%', 39, 20, 1}, {L'~', 39, 21, 1}, {L'|', 39, 9, 1}, {0xB0, 39, 37, 1}, {0xB5, 39, 13, 1}, {0xB1, 39, 25, 1}};
    bool al = eng_annunciators() & 4, ok = true;
    WCHAR open = nopen ? openers[nopen - 1] : 0;
    static bool unit; /* after _ : unit names are case sensitive */
    bool letter = (c | 32) >= L'a' && (c | 32) <= L'z';
    if (c == L'_') unit = true;
    else if (!letter && c != L'*' && c != L'/' && c != L'^' && c != L'(' && !(c >= L'0' && c <= L'9')) unit = false;
    if (letter && (open == L'"' || unit)) shift = c >= L'a'; /* keep the case as typed */
    if (c >= L'0' && c <= L'9') { static const uint8_t d[] = {45, 40, 41, 42, 35, 36, 37, 30, 31, 32}; eng_queue_tap(d[c - L'0']); }
    else if (letter) {
        if (!al) eng_queue_tap(29);
        if (shift) eng_queue_tap(34);
        eng_queue_tap(letter_key[(c | 32) - L'a']);
    } else if (c == L'^') {
        if (al) eng_queue_tap(29);
        eng_queue_tap(22);
        if (al) { eng_queue_tap(29); eng_queue_tap(29); }
    } else if (open && (c == open)) { nopen--; eng_queue_tap(17); } /* step over the bracket the calculator already added */
    else if (c == L')' || c == L']' || c == L'}' || c == 0xBB) ok = false;
    else {
        ok = false;
        for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (T[i].c == c) {
            /* inside alpha mode ' is an alpha-shifted key */
            if (al && c == L'\'') eng_queue_tap(39);
            if (T[i].alpha && !al) eng_queue_tap(29);
            if (T[i].pre) eng_queue_tap(T[i].pre);
            eng_queue_tap(T[i].key);
            ok = true;
        }
        WCHAR cl = c == L'(' ? L')' : c == L'[' ? L']' : c == L'{' ? L'}' : c == 0xAB ? 0xBB : c == L'\'' || c == L'"' ? c : 0;
        if (cl && nopen < 64) openers[nopen++] = cl;
    }
    return ok;
}
/* Typed characters wait here until the calculator has digested the previous one, so the
 * alpha indicator can be trusted. Values >= 0x10000 are plain key taps (Enter etc.). */
static void chars_step(void)
{
    if (cq_r == cq_w || eng_queue_len() || copy_state) return;
    if (!eng_idle()) return;
    bool sh = cqs[cq_r % CQ];
    uint32_t v = cq[cq_r++ % CQ];
    if (v >= 0x10000) { eng_queue_tap(v & 0xff); if ((v & 0xff) == 24) nopen = 0; }
    else if (!do_char((WCHAR)v, sh)) MessageBeep(MB_OK);
}

/* ---------- text conversion ---------- */
static const WCHAR HPU[32] = {0x2220, 0x0101, 0x2207, 0x221A, 0x222B, 0x03A3, 0x25B6, 0x03C0, 0x2202, 0x2264, 0x2265, 0x2260, 0x03B1, 0x2192, 0x2190, 0x2193,
                              0x2191, 0x03B3, 0x03B4, 0x03B5, 0x03B7, 0x03B8, 0x03BB, 0x03C1, 0x03C3, 0x03C4, 0x03C9, 0x0394, 0x03A0, 0x03A9, 0x25A0, 0x221E};
static int from_hp(const char *s, int n, WCHAR *o)
{
    int k = 0;
    for (int i = 0; i < n; i++) { uint8_t c = s[i]; if (c == '\n') o[k++] = L'\r'; o[k++] = c >= 0x80 && c < 0xA0 ? HPU[c - 0x80] : c; }
    o[k] = 0;
    return k;
}
static int to_hp(const WCHAR *w, uint8_t *o)
{
    int k = 0;
    for (; *w; w++) {
        WCHAR c = *w;
        if (c == L'\r') continue;
        if (c == L'\t') c = L' ';
        if (c == 0x2212) c = L'-';
        if (c == 0x2018 || c == 0x2019) c = L'\'';
        if (c == 0x201C || c == 0x201D) c = L'"';
        if (c >= 0x80) {
            int f = -1;
            for (int i = 0; i < 32; i++) if (HPU[i] == c) f = 0x80 + i;
            if (f < 0 && c >= 0xA0 && c < 0x100) f = c;
            c = f < 0 ? L'?' : f;
        }
        o[k++] = (uint8_t)c;
    }
    return k;
}
static void set_clip(const WCHAR *w)
{
    if (!OpenClipboard(wnd)) { note(L"The clipboard is in use by another program."); return; }
    EmptyClipboard();
    size_t n = (lstrlenW(w) + 1) * sizeof(WCHAR);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    if (h) { memcpy(GlobalLock(h), w, n); GlobalUnlock(h); SetClipboardData(CF_UNICODETEXT, h); }
    CloseClipboard();
}
static void clip_hp(const char *s, int n) { WCHAR *w = malloc((2 * n + 2) * sizeof(WCHAR)); if (w) { from_hp(s, n, w); set_clip(w); free(w); note(L"Copied level 1"); } }
static const WCHAR *BUSY = L"Finish or cancel what the calculator is doing first (press Esc), then try again.";
static void refresh_stack(void) { eng_queue_tap(K_ON); } /* cancel redraws the stack */

static void do_copy(void)
{
    if (!copy_buf && !(copy_buf = malloc(300000))) return;
    EnterCriticalSection(&lock);
    const WCHAR *m = NULL; int n = -1;
    if (copy_state) m = L"Still copying\x2026";
    else if (!eng_at_stack()) m = BUSY;
    else if (!eng_depth()) m = L"The stack is empty.";
    else if ((n = eng_level_text(1, copy_buf, 300000)) < 0) {
        if (eng_dup()) { queue_arrow_str(true); copy_t0 = GetTickCount(); copy_state = 1; }
    }
    LeaveCriticalSection(&lock);
    if (m) note(m); else if (n >= 0) clip_hp(copy_buf, n);
}
static bool parse_number(const WCHAR *w, char *m, int *e, bool *neg)
{
    int nd = 0, exp = 0, pt = -1, cnt = 0, any = 0; *neg = false;
    memset(m, '0', 13); m[13] = 0;
    while (iswspace(*w)) w++;
    if (*w == L'-' || *w == 0x2212) { *neg = true; w++; } else if (*w == L'+') w++;
    for (;; w++) {
        if (*w == L'.' && pt < 0) { pt = cnt; continue; }
        if (*w < L'0' || *w > L'9') break;
        any = 1;
        if (!nd && *w == L'0') { if (pt >= 0) exp--; continue; }
        if (nd < 13) m[nd] = (char)*w;
        nd++; cnt++;
        if (pt < 0) exp++;
    }
    if (!any) return false;
    if (*w == L'e' || *w == L'E') { WCHAR *q; long x = wcstol(w + 1, &q, 10); if (q == w + 1 || labs(x) > 600) return false; exp += x; w = q; }
    while (iswspace(*w)) w++;
    if (*w) return false;
    if (!nd) { *e = 0; *neg = false; return true; }
    if (m[12] >= '5') { int i = 11; while (i >= 0 && m[i] == '9') m[i--] = '0'; if (i >= 0) m[i]++; else { m[0] = '1'; exp++; } }
    *e = exp - 1;
    return *e >= -499 && *e <= 499;
}
static void do_paste(bool eval)
{
    if (!OpenClipboard(wnd)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *w = h ? GlobalLock(h) : NULL; WCHAR *d = w ? _wcsdup(w) : NULL;
    if (h) GlobalUnlock(h);
    CloseClipboard();
    if (!d || !*d) { free(d); note(L"There is no text on the clipboard."); return; }
    uint8_t *o = malloc(lstrlenW(d) + 1); char m[14]; int e; bool neg, ok = false, rdy;
    int n = o ? to_hp(d, o) : 0;
    EnterCriticalSection(&lock);
    if ((rdy = eng_at_stack() && !copy_state) && o && n < 100000) {
        ok = !eval && parse_number(d, m, &e, &neg) ? eng_push_real(m, e, neg) : eng_push_string(o, n);
        if (ok) { refresh_stack(); if (eval) queue_arrow_str(false); }
    }
    LeaveCriticalSection(&lock);
    if (!rdy) note(BUSY); else if (!ok) note(L"There isn't enough free memory in the calculator for that.");
    free(o); free(d);
}
static void copy_image(bool to_file)
{
    enum { Z = 4, B = 16, W = LCD_W * Z + 2 * B, H = LCD_H * Z + 2 * B };
    size_t n = sizeof(BITMAPINFOHEADER) + W * H * 4;
    BITMAPFILEHEADER fh = {0x4D42, (DWORD)(sizeof fh + n), 0, 0, sizeof fh + sizeof(BITMAPINFOHEADER)};
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, n + sizeof fh);
    if (!hg) return;
    uint8_t *p = GlobalLock(hg);
    BITMAPINFOHEADER bh = {sizeof bh, W, H, 1, 32, BI_RGB, W * H * 4, 3780, 3780, 0, 0};
    uint8_t *q = to_file ? p + sizeof fh : p;
    if (to_file) memcpy(p, &fh, sizeof fh);
    memcpy(q, &bh, sizeof bh);
    UINT32 bg, fg, *d = (UINT32 *)(q + sizeof bh); lcd_colors(&bg, &fg);
    EnterCriticalSection(&lock);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int lx = (x - B) >> 2, ly = (H - 1 - y - B) >> 2;
        d[y * W + x] = x >= B && y >= B && lx < LCD_W && ly >= 0 && ly < LCD_H && lcd_on && lcd[ly * LCD_W + lx] ? fg : bg;
    }
    LeaveCriticalSection(&lock);
    if (to_file) {
        WCHAR f[MAX_PATH] = L"screen.bmp";
        OPENFILENAMEW of = {.lStructSize = sizeof of, .hwndOwner = wnd, .lpstrFilter = L"Bitmap image (*.bmp)\0*.bmp\0", .lpstrFile = f, .nMaxFile = MAX_PATH, .Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, .lpstrDefExt = L"bmp"};
        if (GetSaveFileNameW(&of) && !write_file(f, p, n + sizeof fh)) note(L"Couldn't save the picture there.");
        GlobalUnlock(hg); GlobalFree(hg);
    } else {
        GlobalUnlock(hg);
        if (OpenClipboard(wnd)) { EmptyClipboard(); SetClipboardData(CF_DIB, hg); CloseClipboard(); note(L"Copied the screen as a picture"); } else GlobalFree(hg);
    }
}

/* ---------- firmware ---------- */
static bool install_rom(uint8_t *b, size_t n, const WCHAR *why, bool quiet)
{
    char err[200] = ""; size_t rn = n; uint8_t *r = b, *z = NULL;
    (void)why;
    if (n > 4 && b[0] == 'P' && b[1] == 'K') {
        z = zip_find_rom(b, n, &rn);
        if (!z) { if (!quiet) MessageBoxW(wnd, L"There is no HP 48 firmware image in that ZIP file, or the file is damaged.", APP, MB_ICONWARNING); return false; }
        r = z;
    }
    EnterCriticalSection(&lock);
    bool ok = eng_load_rom(r, rn, err, sizeof err);
    LeaveCriticalSection(&lock);
    if (ok) { WCHAR p[MAX_PATH]; path_of(p, L"firmware.rom"); write_file(p, r, rn); }
    else if (!quiet) { WCHAR w[200]; MultiByteToWideChar(CP_UTF8, 0, err, -1, w, 200); MessageBoxW(wnd, w, APP, MB_ICONWARNING); }
    free(z);
    return ok;
}
static bool try_rom_file(const WCHAR *p, bool quiet)
{
    size_t n; uint8_t *b = read_file(p, &n);
    if (!b) return false;
    bool ok = install_rom(b, n, p, quiet);
    free(b);
    return ok;
}
static bool find_rom(void)
{
    static const WCHAR *N[] = {L"gxrom-r.zip", L"gxrom-r", L"rom.48g", L"rom.48gx", L"gxrom-p.zip", L"gxrom-p", L"gxrom-m.zip", L"gxrom-l.zip", L"gxrom-k.zip"};
    WCHAR d[2][MAX_PATH] = {L"", L""}, p[2 * MAX_PATH]; PWSTR dl = NULL;
    GetModuleFileNameW(NULL, d[0], MAX_PATH);
    WCHAR *s = wcsrchr(d[0], L'\\'); if (s) *s = 0;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Downloads, 0, NULL, &dl))) { lstrcpynW(d[1], dl, MAX_PATH); }
    CoTaskMemFree(dl);
    for (int i = 0; i < 2; i++) for (unsigned j = 0; j < sizeof N / sizeof *N; j++) if (*d[i]) {
        swprintf(p, 2 * MAX_PATH, L"%ls\\%ls", d[i], N[j]);
        if (try_rom_file(p, true)) return true;
    }
    return false;
}
static bool download_rom(void)
{
    HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    uint8_t *b = malloc(1 << 20); size_t n = 0; DWORD got = 0, st = 0, l = sizeof st;
    HINTERNET h = InternetOpenW(L"Saturn48/1.0", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0), u = NULL;
    if (h) u = InternetOpenUrlW(h, ROM_URL, NULL, 0, INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_UI | INTERNET_FLAG_NO_COOKIES, 0);
    bool ok = b && u && HttpQueryInfoW(u, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &st, &l, NULL) && st == 200;
    while (ok && n < (1 << 20) && InternetReadFile(u, b + n, (DWORD)((1 << 20) - n), &got) && got) n += got;
    if (u) InternetCloseHandle(u);
    if (h) InternetCloseHandle(h);
    if (ok) { size_t rn; uint8_t *r = zip_find_rom(b, n, &rn); ok = r && crc32_of(r, rn) == ROM_CRC; free(r); }
    if (ok) ok = install_rom(b, n, NULL, false);
    free(b); SetCursor(old);
    return ok;
}
static bool browse_rom(void)
{
    WCHAR f[MAX_PATH] = L"";
    OPENFILENAMEW of = {.lStructSize = sizeof of, .hwndOwner = wnd, .lpstrTitle = L"Choose the HP 48G firmware", .lpstrFilter = L"HP 48G/GX firmware or ZIP\0*.*\0", .lpstrFile = f, .nMaxFile = MAX_PATH, .Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR};
    return GetOpenFileNameW(&of) && try_rom_file(f, false);
}
static bool ask_rom(bool first)
{
    static const TASKDIALOG_BUTTON B[] = {{101, L"Download it for me\nGets gxrom-r.zip (321 KB) from hpcalc.org"}, {102, L"Choose a file\nUse a firmware file already on this PC"}, {103, L"Open the download page\nSee the page on hpcalc.org in your browser"}};
    for (;;) {
        int r = 0;
        TASKDIALOGCONFIG c = {.cbSize = sizeof c, .hwndParent = wnd, .hInstance = inst, .dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW,
            .dwCommonButtons = TDCBF_CANCEL_BUTTON, .pszWindowTitle = APP, .pszMainInstruction = first ? L"One-time setup: calculator firmware" : L"Change the calculator firmware",
            .pszContent = L"This app runs the calculator's original HP firmware, which isn't included. HP has allowed it to be downloaded since 2000.", .cButtons = 3, .pButtons = B};
        if (FAILED(TaskDialogIndirect(&c, &r, NULL, NULL)) || r == IDCANCEL) return false;
        if (r == 101) { if (download_rom()) return true; MessageBoxW(wnd, L"The download didn't work. Check your internet connection, or use \"Open the download page\" and then \"Choose a file\".", APP, MB_ICONWARNING); }
        if (r == 102 && browse_rom()) return true;
        if (r == 103) ShellExecuteW(wnd, L"open", ROM_PAGE, NULL, NULL, SW_SHOWNORMAL);
    }
}
static void fresh_start(void)
{
    EnterCriticalSection(&lock); eng_release_all(); eng_first_boot(wall_ticks()); LeaveCriticalSection(&lock);
    save_state();
}

/* ---------- objects ---------- */
static void load_object(const WCHAR *p)
{
    size_t n; uint8_t *b = read_file(p, &n);
    if (!b) { note(L"Couldn't read that file."); return; }
    bool z = n > 4 && b[0] == 'P' && b[1] == 'K';
    if (z || n == 0x80000 || n == 0x100000) {
        if (z) { size_t rn; uint8_t *r = zip_find_rom(b, n, &rn); if (!r) { note(L"Unzip that file first, then load the program inside it."); free(b); return; } free(r); }
        if (!eng_has_rom() || MessageBoxW(wnd, L"That is a firmware file. Use it and clear the calculator's memory?", APP, MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) == IDOK)
            if (install_rom(b, n, p, false)) fresh_start();
        free(b); return;
    }
    char err[200] = "";
    EnterCriticalSection(&lock);
    bool ok = eng_import(b, n, err, sizeof err);
    if (ok) refresh_stack();
    LeaveCriticalSection(&lock);
    if (ok) note(n > 7 && !memcmp(b, "HPHP48-", 7) ? L"Loaded onto stack level 1. To keep it, type 'NAME' and press STO." : L"Loaded as text onto stack level 1");
    else note_a(err);
    free(b);
}
static void open_object(void)
{
    WCHAR f[MAX_PATH] = L"";
    OPENFILENAMEW of = {.lStructSize = sizeof of, .hwndOwner = wnd, .lpstrTitle = L"Load a program or object", .lpstrFilter = L"HP 48 objects and text\0*.*\0", .lpstrFile = f, .nMaxFile = MAX_PATH, .Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR};
    if (GetOpenFileNameW(&of)) load_object(f);
}
static void save_object(void)
{
    uint8_t *b = malloc(200000); int n = -1; bool rdy;
    if (!b) return;
    EnterCriticalSection(&lock);
    rdy = eng_at_stack();
    if (rdy) n = eng_export(1, b, 200000);
    LeaveCriticalSection(&lock);
    if (n < 0) note(!rdy ? BUSY : L"There is nothing on stack level 1 that can be saved.");
    else {
        WCHAR f[MAX_PATH] = L"object.hp";
        OPENFILENAMEW of = {.lStructSize = sizeof of, .hwndOwner = wnd, .lpstrTitle = L"Save stack level 1", .lpstrFilter = L"HP 48 object (*.hp)\0*.hp\0All files\0*.*\0", .lpstrFile = f, .nMaxFile = MAX_PATH, .Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, .lpstrDefExt = L"hp"};
        if (GetSaveFileNameW(&of)) note(write_file(f, b, n) ? L"Saved" : L"Couldn't save the file there.");
    }
    free(b);
}

/* ---------- menu ---------- */
enum { M_OPEN = 10, M_SAVE, M_SHOT, M_EXIT, M_COPY, M_COPYIMG, M_PASTE, M_PASTEV, M_S1, M_S4, M_S16, M_SOUND, M_WARM, M_CLEAR, M_ROM, M_V75, M_V100, M_V125, M_V150, M_T0, M_T1, M_T2, M_TOP, M_KEYS, M_ABOUT };
static HMENU menu;
static void sync_menu(void)
{
    CheckMenuRadioItem(menu, M_S1, M_S16, speed == 1 ? M_S1 : speed == 4 ? M_S4 : M_S16, MF_BYCOMMAND);
    CheckMenuRadioItem(menu, M_T0, M_T2, M_T0 + lcd_theme, MF_BYCOMMAND);
    CheckMenuItem(menu, M_SOUND, sound ? MF_CHECKED : 0); CheckMenuItem(menu, M_TOP, topmost ? MF_CHECKED : 0);
}
static void build_menu(void)
{
    HMENU f = CreatePopupMenu(), e = CreatePopupMenu(), c = CreatePopupMenu(), v = CreatePopupMenu(), h = CreatePopupMenu(), sp = CreatePopupMenu(), lc = CreatePopupMenu();
    menu = CreateMenu();
#define I(m, id, t) AppendMenuW(m, MF_STRING, id, t)
#define SEP(m) AppendMenuW(m, MF_SEPARATOR, 0, NULL)
    I(f, M_OPEN, L"&Load program or object\x2026\tCtrl+O"); I(f, M_SAVE, L"&Save stack level 1\x2026\tCtrl+S"); I(f, M_SHOT, L"Save screen &picture\x2026"); SEP(f); I(f, M_EXIT, L"E&xit");
    I(e, M_COPY, L"&Copy stack level 1\tCtrl+C"); I(e, M_COPYIMG, L"Copy screen as &picture\tCtrl+Shift+C"); SEP(e); I(e, M_PASTE, L"&Paste to stack\tCtrl+V"); I(e, M_PASTEV, L"Paste and &run\tCtrl+Shift+V");
    I(sp, M_S1, L"&Original (4 MHz)"); I(sp, M_S4, L"&4\x00D7 faster"); I(sp, M_S16, L"&16\x00D7 faster");
    AppendMenuW(c, MF_POPUP, (UINT_PTR)sp, L"&Speed"); I(c, M_SOUND, L"&Beeper"); SEP(c); I(c, M_WARM, L"&Restart (ON+C, keeps variables)"); I(c, M_CLEAR, L"&Clear all memory\x2026"); I(c, M_ROM, L"Change &firmware\x2026");
    I(v, M_V75, L"&Small"); I(v, M_V100, L"&Medium"); I(v, M_V125, L"&Large"); I(v, M_V150, L"Fit screen &height"); SEP(v);
    I(lc, M_T0, L"&Classic green"); I(lc, M_T1, L"&Paper grey"); I(lc, M_T2, L"&Night"); AppendMenuW(v, MF_POPUP, (UINT_PTR)lc, L"&Display colour"); I(v, M_TOP, L"Always on &top");
    I(h, M_KEYS, L"&Keyboard guide"); I(h, M_ABOUT, L"&About");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(menu, MF_POPUP, (UINT_PTR)e, L"&Edit"); AppendMenuW(menu, MF_POPUP, (UINT_PTR)c, L"&Calculator"); AppendMenuW(menu, MF_POPUP, (UINT_PTR)v, L"&View"); AppendMenuW(menu, MF_POPUP, (UINT_PTR)h, L"&Help");
}
static void work_area(RECT *r) { MONITORINFO m = {.cbSize = sizeof m}; GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY), &m); *r = m.rcWork; }
static void frame_extra(int *ew, int *eh) { RECT w, c; GetWindowRect(wnd, &w); GetClientRect(wnd, &c); *ew = w.right - w.left - c.right; *eh = w.bottom - w.top - c.bottom; }
static void set_view(double frac)
{
    RECT wa, w; int ew, eh; work_area(&wa); frame_extra(&ew, &eh); GetWindowRect(wnd, &w);
    int h = (int)((wa.bottom - wa.top) * frac) - eh, cwid = (int)(h * DW / DH);
    int x = w.left, y = w.top;
    if (x + cwid + ew > wa.right) x = wa.right - cwid - ew;
    if (y + h + eh > wa.bottom) y = wa.bottom - h - eh;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    SetWindowPos(wnd, NULL, x, y, cwid + ew, h + eh, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void settings(bool save)
{
    WCHAR p[MAX_PATH], t[32]; path_of(p, L"settings.ini");
#define PUT(k, v) (swprintf(t, 32, L"%d", (int)(v)), WritePrivateProfileStringW(L"Saturn48", k, t, p))
#define GET(k, d) (int)GetPrivateProfileIntW(L"Saturn48", k, d, p)
    if (save) {
        WINDOWPLACEMENT wp = {.length = sizeof wp}; GetWindowPlacement(wnd, &wp); RECT r = wp.rcNormalPosition;
        PUT(L"speed", speed); PUT(L"sound", sound); PUT(L"theme", lcd_theme); PUT(L"top", topmost);
        PUT(L"x", r.left); PUT(L"y", r.top); PUT(L"w", r.right - r.left); PUT(L"h", r.bottom - r.top);
        return;
    }
    int s = GET(L"speed", 1); speed = s == 4 || s == 16 ? s : 1;
    sound = GET(L"sound", 1); lcd_theme = GET(L"theme", 0) % 3; if (lcd_theme < 0) lcd_theme = 0; topmost = GET(L"top", 0);
    RECT r = {GET(L"x", 0), GET(L"y", 0), 0, 0}; int w = GET(L"w", 0), h = GET(L"h", 0); r.right = r.left + w; r.bottom = r.top + h;
    if (w > 150 && h > 250 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) SetWindowPos(wnd, NULL, r.left, r.top, w, h, SWP_NOZORDER);
    else {
        RECT wa; set_view(.86); work_area(&wa); GetWindowRect(wnd, &r);
        SetWindowPos(wnd, NULL, (wa.left + wa.right - (r.right - r.left)) / 2, (wa.top + wa.bottom - (r.bottom - r.top)) / 2, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    }
}
static void command(int id)
{
    switch (id) {
    case M_OPEN: open_object(); break;
    case M_SAVE: save_object(); break;
    case M_SHOT: copy_image(true); break;
    case M_EXIT: SendMessageW(wnd, WM_CLOSE, 0, 0); break;
    case M_COPY: do_copy(); break;
    case M_COPYIMG: copy_image(false); break;
    case M_PASTE: do_paste(false); break;
    case M_PASTEV: do_paste(true); break;
    case M_S1: speed = 1; break; case M_S4: speed = 4; break; case M_S16: speed = 16; break;
    case M_SOUND: sound = !sound; if (!sound) PlaySoundW(NULL, NULL, 0); break;
    case M_WARM:
        release_all();
        EnterCriticalSection(&lock);
        eng_queue_key(K_ON, 1); eng_queue_key(2, 1); eng_queue_key(2, 0); eng_queue_key(K_ON, 0);
        LeaveCriticalSection(&lock);
        break;
    case M_CLEAR:
        if (eng_has_rom() && MessageBoxW(wnd, L"Erase everything stored in the calculator, including all variables and programs?\n\nThis can't be undone.", APP, MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK) { release_all(); fresh_start(); }
        break;
    case M_ROM:
        if (!eng_has_rom()) { if (ask_rom(true)) fresh_start(); }
        else if (MessageBoxW(wnd, L"Changing the firmware also clears the calculator's memory. Continue?", APP, MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK && ask_rom(false)) fresh_start();
        break;
    case M_V75: set_view(.62); break; case M_V100: set_view(.76); break; case M_V125: set_view(.88); break; case M_V150: set_view(1); break;
    case M_T0: case M_T1: case M_T2: lcd_theme = id - M_T0; InvalidateRect(wnd, NULL, FALSE); break;
    case M_TOP: topmost = !topmost; SetWindowPos(wnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); break;
    case M_KEYS:
        MessageBoxW(wnd, L"Numbers, + \x2212 * / and most symbols work as you'd expect.\n\n"
            L"Letters\ttype capital letters (Shift for lower case);\n\tin quotes and units they stay as typed\nEnter\tENTER\nBackspace\t\x2190 / DROP\nDelete\tDEL\nEsc\tON / CANCEL\nArrows\tarrow keys\nPage Up\tNXT (next menu page)\n"
            L"F1 \x2013 F6\tthe six menu keys under the screen\nF7\tpurple shift\nF8\tgreen shift\nF9\tVAR\nTab\t\x03B1 (press twice to lock)\n\n"
            L"Example: type  30 SIN  and press Enter.\n\n"
            L"Right-click a key to hold it down, then click another key. That gives combinations such as ON and + or \x2212 for display contrast.\n\n"
            L"You can drop HP 48 program files onto the window to load them.", L"Keyboard guide", MB_OK);
        break;
    case M_ABOUT: {
        WCHAR t[900];
        swprintf(t, 900, L"Saturn 48 " VER L"\nAn emulator of HP 48G-series hardware with 128 KB of memory. Firmware revision %lc.\n\n"
            L"The processor core is adapted from x48 by Eddie C. Dost and G. Allen Morris III, and x48ng by Gwenhael Le Moine.\n\n"
            L"Free software under the GNU General Public License, version 2 or later, with no warranty. The source code comes with the app.\n\n"
            L"Not made or endorsed by HP. The firmware is copyright Hewlett-Packard and isn't part of this app.\n\nYour calculator's memory is saved in:\n%ls", eng_has_rom() ? eng_rom_rev() : L'-', dir);
        MessageBoxW(wnd, t, L"About " APP, MB_OK);
    } }
    sync_menu();
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    static WPARAM last_vk;
    switch (m) {
    case WM_LCD: { RECT r = {(int)(OX + 14 * S), (int)(OY + 40 * S), (int)(OX + 426 * S), (int)(OY + 280 * S)}; InvalidateRect(h, &r, FALSE); return 0; }
    case WM_TIMER:
        if (w == 1) { KillTimer(h, 1); toast_until = 0; InvalidateRect(h, NULL, FALSE); }
        if (w == 2) save_state();
        return 0;
    case WM_COPYTEXT: clip_hp(copy_buf, (int)w); return 0;
    case WM_FIRSTRUN:
        if (eng_has_rom()) return 0;
        if (find_rom()) { fresh_start(); note(L"Set up with the firmware file found on this PC. Ready to use."); }
        else if (ask_rom(true)) fresh_start();
        else note(L"The calculator needs its firmware. Choose Calculator > Change firmware when you're ready.");
        return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED && LOWORD(l) && HIWORD(l)) { resize(LOWORD(l), HIWORD(l)); InvalidateRect(h, NULL, FALSE); } return 0;
    case WM_SIZING: {
        RECT *r = (RECT *)l; int ew, eh; frame_extra(&ew, &eh);
        int cwid = r->right - r->left - ew, chei = r->bottom - r->top - eh;
        if (w == WMSZ_TOP || w == WMSZ_BOTTOM) r->right = r->left + ew + (int)(chei * DW / DH);
        else { chei = (int)(cwid * DH / DW); if (w == WMSZ_TOPLEFT || w == WMSZ_TOPRIGHT) r->top = r->bottom - eh - chei; else r->bottom = r->top + eh + chei; }
        return TRUE;
    }
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){230, 430}; return 0;
    case WM_DPICHANGED: { RECT *r = (RECT *)l; SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); paint(dc); EndPaint(h, &ps); return 0; }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        int k = hit(GET_X_LPARAM(l), GET_Y_LPARAM(l));
        if (k >= 0 && latched[k]) { latched[k] = false; press(k, false); redraw_key(k); return 0; }
        if (k >= 0) { SetCapture(h); mouse_key = k; press(k, true); }
        return 0; }
    case WM_LBUTTONUP: case WM_CAPTURECHANGED:
        if (mouse_key >= 0) { int k = mouse_key; mouse_key = -1; press(k, false); release_latches(); if (m == WM_LBUTTONUP) ReleaseCapture(); }
        return 0;
    case WM_RBUTTONDOWN: { int k = hit(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (k >= 0 && eng_has_rom()) { latched[k] = !latched[k]; press(k, latched[k]); redraw_key(k); } return 0; }
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); SetCursor(LoadCursor(NULL, hit(p.x, p.y) >= 0 ? IDC_HAND : IDC_ARROW)); return TRUE; }
        break;
    case WM_SYSKEYDOWN: if (w == VK_F10) return 0; break;
    case WM_KEYDOWN: {
        last_vk = w;
        if (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
            bool sh = GetKeyState(VK_SHIFT) < 0;
            if (w == 'C') command(sh ? M_COPYIMG : M_COPY); if (w == 'V') command(sh ? M_PASTEV : M_PASTE);
            if (w == 'O') command(M_OPEN); if (w == 'S') command(M_SAVE);
            return 0;
        }
        int k = vk_key(w); if (k >= 0 && !(l & (1 << 30))) press(k, true);
        return 0; }
    case WM_KEYUP: { int k = vk_key(w); if (k >= 0 && !latched[k]) { press(k, false); } return 0; }
    case WM_CHAR:
        if (w >= 32 && w != 127 && vk_key(last_vk) < 0 && eng_has_rom()) {
            release_latches();
            EnterCriticalSection(&lock);
            if (cq_w - cq_r < CQ) { cqs[cq_w % CQ] = GetKeyState(VK_SHIFT) < 0; cq[cq_w++ % CQ] = (uint32_t)w; }
            LeaveCriticalSection(&lock);
        }
        return 0;
    case WM_KILLFOCUS: release_all(); return 0;
    case WM_DROPFILES: { WCHAR p[MAX_PATH]; if (DragQueryFileW((HDROP)w, 0, p, MAX_PATH)) load_object(p); DragFinish((HDROP)w); return 0; }
    case WM_COPYDATA: {
        COPYDATASTRUCT *c = (COPYDATASTRUCT *)l; WCHAR f[MAX_PATH] = L"";
        if (c->dwData != 48 || c->cbData > sizeof f || c->cbData < 4) return 0;
        memcpy(f, c->lpData, c->cbData); f[MAX_PATH - 1] = 0; load_object(f); return 1; }
    case WM_COMMAND: command(LOWORD(w)); return 0;
    case WM_ENDSESSION: if (w) { settings(true); save_state(); } return 0;
    case WM_CLOSE:
        settings(true);
        if (!save_state() && MessageBoxW(h, L"The calculator's memory couldn't be saved. Close anyway and lose recent changes?", APP, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
        DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void arg_path(const WCHAR *cl, WCHAR *f)
{
    lstrcpynW(f, *cl == L'"' ? cl + 1 : cl, MAX_PATH);
    WCHAR *q = wcschr(f, L'"'); if (q) *q = 0;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR cl, int show)
{
    (void)hp; inst = hi;
    HANDLE mx = CreateMutexW(NULL, FALSE, L"Saturn48-single-instance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { HWND o = FindWindowW(L"Saturn48", NULL); if (o) { if (IsIconic(o)) ShowWindow(o, SW_RESTORE); SetForegroundWindow(o);
            if (cl && *cl) { WCHAR f[MAX_PATH]; arg_path(cl, f); COPYDATASTRUCT cd = {48, (lstrlenW(f) + 1) * sizeof(WCHAR), f}; SendMessageTimeoutW(o, WM_COPYDATA, 0, (LPARAM)&cd, 0, 3000, NULL); } }
        return 0; }
    (void)mx;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic = {sizeof ic, ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
    ULONG_PTR tok; GdipIn gi = {1, 0, 0, 0}; GdiplusStartup(&tok, &gi, NULL);
    InitializeCriticalSection(&lock);
    PWSTR ad = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_RoamingAppData, 0, NULL, &ad))) swprintf(dir, MAX_PATH, L"%ls\\Saturn48", ad); else lstrcpyW(dir, L".");
    CoTaskMemFree(ad);
    CreateDirectoryW(dir, NULL);
    layout_keys(); build_menu();
    WNDCLASSEXW wc = {.cbSize = sizeof wc, .style = CS_DBLCLKS, .lpfnWndProc = proc, .hInstance = hi, .hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)), .lpszClassName = L"Saturn48",
        .hIconSm = LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0)};
    RegisterClassExW(&wc);
    wnd = CreateWindowExW(WS_EX_ACCEPTFILES, L"Saturn48", APP, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 460, 880, NULL, menu, hi, NULL);
    settings(false); sync_menu();
    if (topmost) SetWindowPos(wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    eng_beep_cb = beep;

    WCHAR p[MAX_PATH]; size_t n; uint8_t *b; char err[200];
    path_of(p, L"firmware.rom");
    if ((b = read_file(p, &n))) {
        if (eng_load_rom(b, n, err, sizeof err)) {
            size_t sn; uint8_t *s; path_of(p, L"memory.sav");
            bool ok = false;
            if ((s = read_file(p, &sn))) {
                ok = eng_restore(s, sn);
                if (!ok) { WCHAR q[MAX_PATH]; path_of(q, L"memory-unreadable.sav"); CopyFileW(p, q, FALSE); }
                free(s);
            }
            if (!ok) eng_first_boot(wall_ticks());
            else {
                uint8_t px[LCD_W * LCD_H];
                eng_set_clock(wall_ticks());
                if (!eng_lcd(px)) eng_queue_tap(K_ON); /* it was switched off: turn it on */
            }
        }
        free(b);
    }
    ShowWindow(wnd, show); UpdateWindow(wnd);
    HANDLE th = CreateThread(NULL, 0, engine_main, NULL, 0, NULL);
    SetTimer(wnd, 2, 60000, NULL);
    if (!eng_has_rom()) PostMessageW(wnd, WM_FIRSTRUN, 0, 0);
    else if (cl && *cl) { WCHAR f[MAX_PATH]; arg_path(cl, f); Sleep(400); load_object(f); }
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    running = false;
    WaitForSingleObject(th, 2000);
    PlaySoundW(NULL, NULL, 0);
    return 0;
}
