/* HP 48G hardware engine: memory controller, display, keyboard, timers, state.
 * CPU decoder derived from x48/x48ng, GPL v2 (see saturn_cpu.inc). */
#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t Nibble;
typedef int32_t Address;
#define NB_MCTL 6
#define NB_RSTK 8
#define NB_KROW 9
#define DEC 10
#define HEX 16
#define KEYS_BUFFER_SIZE NB_KROW
#define ROM_SIZE 0x100000
#define RAM_SIZE 0x40000 /* 128 KB */
enum { A, B, C, D };
enum { XM, SB, SR, MP };
enum { M_IO, M_RAM, M_BANK, M_P1, M_P2, M_ROM };

/* Everything here is plain data and is written to the state file as is. */
static struct {
    Nibble reg[4][16], reg_r[5][16];
    Address d[2], pc, rstk[NB_RSTK];
    int32_t rstk_ptr;
    Nibble p, in[4], out[3], st[4], pstat[16];
    uint8_t hexmode, carry, kbd_ien, interruptable, int_pending, sleeping;
    Nibble io[0x40];
    uint16_t crc;
    uint8_t timer1, t1_fired, t2_fired;
    int32_t timer2;
    struct { uint16_t unconfigured; Address config[2]; } mem_cntl[NB_MCTL];
    uint32_t ticks; /* 8192 Hz, free running */
} saturn;

static uint16_t keybuf[NB_KROW];
static Nibble *rom, ram[RAM_SIZE];
static char rom_rev;
static uint32_t cyc;
static int clock_mul = 1;
static uint32_t busy_ticks; /* CPU held inside the beeper routine */
long illegal_count;
void (*eng_beep_cb)(int, int);
static uint64_t now64;

/* ---------- memory ---------- */
static Nibble *rpage[256], *wpage[256]; /* 4096-nibble pages, NULL = slow path */

static inline bool mapped(int m, Address a)
{
    return !saturn.mem_cntl[m].unconfigured &&
           ((a ^ saturn.mem_cntl[m].config[0]) & saturn.mem_cntl[m].config[1] & 0xfffff) == 0;
}
static void remap(void)
{
    for (int i = 0; i < 256; i++) {
        Address a = i << 12;
        rpage[i] = wpage[i] = NULL;
        if (mapped(M_RAM, a))
            rpage[i] = wpage[i] = ram + (a & ~saturn.mem_cntl[M_RAM].config[1] & (RAM_SIZE - 1));
        else if (!mapped(M_BANK, a) && !mapped(M_P1, a) && !mapped(M_P2, a) && rom)
            rpage[i] = rom + a;
    }
}
static Nibble io_read(int r);
static void io_write(int r, Nibble v);
static inline bool is_io(Address a)
{
    return (a & ~0x3f) == (saturn.mem_cntl[M_IO].config[0] & 0xfffc0) && !saturn.mem_cntl[M_IO].unconfigured;
}
static inline Nibble mem_read(Address a)
{
    a &= 0xfffff;
    Nibble *p = rpage[a >> 12];
    if (is_io(a)) return io_read(a & 0x3f);
    if (p) return p[a & 0xfff];
    return mapped(M_BANK, a) ? 7 : 0; /* empty card slots */
}
static inline void bus_write_nibble(Address a, Nibble v)
{
    a &= 0xfffff;
    if (is_io(a)) { io_write(a & 0x3f, v & 15); return; }
    Nibble *p = wpage[a >> 12];
    if (p) p[a & 0xfff] = v & 15;
}
/* instruction stream */
static inline Nibble bus_fetch_nibble(Address a) { cyc++; return mem_read(a); }
/* data reads run through the CRC generator */
static Nibble read_nibble_crc(Address a)
{
    Nibble n = mem_read(a);
    if (!is_io(a & 0xfffff)) saturn.crc = (saturn.crc >> 4) ^ (((saturn.crc ^ n) & 15) * 0x1081);
    return n;
}
static long read_nibbles(Address a, int len)
{
    long v = 0;
    a += len;
    while (len-- > 0) v = (v << 4) | bus_fetch_nibble(--a);
    return v;
}

/* ---------- interrupts and timers ---------- */
static void irq(void)
{
    if (saturn.interruptable) {
        if (++saturn.rstk_ptr >= NB_RSTK) {
            memmove(saturn.rstk, saturn.rstk + 1, sizeof saturn.rstk - sizeof saturn.rstk[0]);
            saturn.rstk_ptr--;
        }
        saturn.rstk[saturn.rstk_ptr] = saturn.pc;
        saturn.pc = 0xf;
        saturn.interruptable = 0;
    } else
        saturn.int_pending = 1;
}
static void do_kbd_int(void) { saturn.sleeping = 0; irq(); }

#define T_SRQ 8
#define T_WKE 4
#define T_INT 2
static void check_timer(bool expired, Nibble *ctl, uint8_t *fired)
{
    if (!expired) { *ctl &= ~T_SRQ; *fired = 0; return; }
    if (*ctl & (T_WKE | T_INT)) *ctl |= T_SRQ;
    bool wake = saturn.sleeping && (*ctl & T_WKE);
    if ((*ctl & T_INT) && !*fired && (!saturn.sleeping || wake)) { *fired = 1; irq(); }
    if (wake) { *ctl &= ~T_WKE; saturn.sleeping = 0; }
}
static void check_timers(void)
{
    check_timer(saturn.timer1 & 8, &saturn.io[0x2e], &saturn.t1_fired);
    check_timer(saturn.timer2 < 0, &saturn.io[0x2f], &saturn.t2_fired);
}
static void enter_shutdown(void)
{
    if (!(saturn.out[0] | saturn.out[1] | saturn.out[2])) {
        saturn.interruptable = 1;
        saturn.int_pending = 0;
    }
    saturn.sleeping = 1;
    saturn.t1_fired = saturn.t2_fired = 0;
    check_timers();
}
static void tick(void)
{
    saturn.ticks++;
    now64++;
    if ((saturn.ticks & 511) == 0) saturn.timer1 = (saturn.timer1 - 1) & 15;
    if (saturn.io[0x2f] & 1) saturn.timer2 = (int32_t)((uint32_t)saturn.timer2 - 1);
    check_timers();
}

static Nibble io_read(int r)
{
    switch (r) {
    case 0x04: case 0x05: case 0x06: case 0x07: return (saturn.crc >> (4 * (r - 4))) & 15;
    case 0x0f: return 0;                    /* no cards fitted */
    case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: return 0;
    case 0x28: case 0x29: {                 /* current display line */
        int line = 63 - ((saturn.ticks >> 1) & 63);
        return (((((saturn.io[0x29] << 4) & 0xc0) | line)) >> (4 * (r - 0x28))) & 15;
    }
    case 0x37: return saturn.timer1;
    }
    if (r >= 0x38) return ((uint32_t)saturn.timer2 >> (4 * (r - 0x38))) & 15;
    return saturn.io[r];
}
static void io_write(int r, Nibble v)
{
    switch (r) {
    case 0x04: case 0x05: case 0x06: case 0x07:
        saturn.crc = (saturn.crc & ~(15 << (4 * (r - 4)))) | (v << (4 * (r - 4)));
        return;
    case 0x0e:
        saturn.io[r] = v;
        if (v & 2) saturn.st[MP] = 1;
        if (v & 1) irq();
        return;
    case 0x17:                              /* no serial cable: byte leaves at once */
        saturn.io[r] = v;
        if (saturn.io[0x10] & 4) irq();
        return;
    case 0x2e: case 0x2f:
        saturn.io[r] = v;
        if (r == 0x2e) saturn.t1_fired = 0; else saturn.t2_fired = 0;
        check_timers();
        return;
    case 0x37:
        saturn.timer1 = v; saturn.t1_fired = 0; check_timers();
        return;
    }
    if (r >= 0x38) {
        int s = 4 * (r - 0x38);
        saturn.timer2 = (int32_t)(((uint32_t)saturn.timer2 & ~(15u << s)) | ((uint32_t)v << s));
        if (r == 0x3f) { saturn.t2_fired = 0; check_timers(); }
        return;
    }
    saturn.io[r] = v;
}

static inline void push_return_addr(Address a)
{
    if (++saturn.rstk_ptr >= NB_RSTK) {
        memmove(saturn.rstk, saturn.rstk + 1, sizeof saturn.rstk - sizeof saturn.rstk[0]);
        saturn.rstk_ptr--;
    }
    saturn.rstk[saturn.rstk_ptr] = a & 0xfffff;
}
static inline Address pop_return_addr(void) { return saturn.rstk_ptr < 0 ? 0 : saturn.rstk[saturn.rstk_ptr--]; }

static void do_in(void)
{
    int out = saturn.out[0] | saturn.out[1] << 4 | saturn.out[2] << 8, in = 0;
    for (int i = 0; i < NB_KROW; i++)
        if (out & (1 << i)) in |= keybuf[i];
    in |= keybuf[0] & 0x8000;
    for (int i = 0; i < 4; i++, in >>= 4) saturn.in[i] = in & 15;
}
static const long nibble_masks[16] = {15, 0xf0, 0xf00, 0xf000, 0xf0000, 0xf00000, 0xf000000, (long)0xf0000000,
                                      15, 0xf0, 0xf00, 0xf000, 0xf0000, 0xf00000, 0xf000000, (long)0xf0000000};
static const int32_t jumpmasks[] = {-1, -16, -256, -4096, -65536, -1048576};
#define W_FIELD 7
#define A_FIELD 15
#define IN_FIELD 16
#define OUT_FIELD 17
#define OUTS_FIELD 18
static const short conf_tab[] = {1, 2, 2, 2, 2, 0};
#include "saturn_cpu.inc"

/* ---------- keyboard ---------- */
static const uint16_t key_code[NUM_KEYS] = {
    0x14, 0x84, 0x83, 0x82, 0x81, 0x80, 0x24, 0x74, 0x73, 0x72, 0x71, 0x70, 0x04, 0x64, 0x63, 0x62, 0x61,
    0x60, 0x34, 0x54, 0x53, 0x52, 0x51, 0x50, 0x44, 0x43, 0x42, 0x41, 0x40, 0x35, 0x33, 0x32, 0x31, 0x30,
    0x25, 0x23, 0x22, 0x21, 0x20, 0x15, 0x13, 0x12, 0x11, 0x10, 0x8000, 0x03, 0x02, 0x01, 0x00};
static bool key_dn[NUM_KEYS];
#define KQ 8192
#ifndef TAP_DN
#define TAP_DN 160
#define TAP_UP 100
#endif
static struct { uint8_t key, down; } kq[KQ];
static unsigned kq_r, kq_w;
static uint64_t kq_next;

void eng_key(int k, bool down)
{
    if (k < 0 || k >= NUM_KEYS || key_dn[k] == down) return;
    key_dn[k] = down;
    if (key_code[k] == 0x8000) {
        for (int i = 0; i < NB_KROW; i++) keybuf[i] = down ? keybuf[i] | 0x8000 : keybuf[i] & 0x7fff;
        if (down) { busy_ticks = 0; do_kbd_int(); }
        return;
    }
    int row = key_code[k] >> 4, bit = 1 << (key_code[k] & 15);
    if (down) {
        keybuf[row] |= bit;
        if (saturn.kbd_ien) do_kbd_int();
    } else
        keybuf[row] &= ~bit;
}
bool eng_key_down(int k) { return k >= 0 && k < NUM_KEYS && key_dn[k]; }
void eng_queue_key(int k, bool down)
{
    if (k < 0 || k >= NUM_KEYS || kq_w - kq_r >= KQ) return;
    kq[kq_w % KQ].key = k; kq[kq_w++ % KQ].down = down;
}
void eng_queue_tap(int k) { eng_queue_key(k, true); eng_queue_key(k, false); }
int eng_queue_len(void) { return kq_w - kq_r; }
void eng_queue_clear(void) { kq_r = kq_w; }
void eng_release_all(void) { eng_queue_clear(); for (int i = 0; i < NUM_KEYS; i++) eng_key(i, false); }
static void pump_keys(void)
{
    if (kq_r == kq_w || now64 < kq_next) return;
    /* Before the next press, let the firmware finish with the last one (up to half a second). */
    if (kq[kq_r % KQ].down && !saturn.sleeping && now64 < kq_next + 4096) return;
    int k = kq[kq_r % KQ].key, dn = kq[kq_r % KQ].down;
    kq_r++;
    eng_key(k, dn);
    kq_next = now64 + (dn ? TAP_DN : TAP_UP);
}

/* ---------- beeper ---------- */
#define ROM_MAKEBEEP 0x017a6
static bool beep_hook(void)
{
    /* C.A = milliseconds, D.A = hertz. */
    int ms = dat_to_addr(saturn.reg[C]), hz = dat_to_addr(saturn.reg[D]);
    if (ms <= 0 || hz <= 0) return false;
    if (ms > 1000000) ms = 1000000;
    if (eng_beep_cb && !(mem_read(0x80850) & 8)) eng_beep_cb(hz > 4400 ? 4400 : hz, ms);
    busy_ticks = (uint32_t)((uint64_t)ms * 8192 / 1000);
    saturn.carry = 0;
    saturn.pc = pop_return_addr();
    return true;
}
static bool beep_enabled;

/* ---------- run ---------- */
void eng_run(int ticks, int mult)
{
    static int32_t credit;
    if (!rom) return;
    clock_mul = mult;
    while (ticks-- > 0) {
        pump_keys();
        tick();
        if (saturn.sleeping) { credit = 0; continue; }
        if (busy_ticks) { busy_ticks--; credit = 0; continue; }
        credit += 480 * mult;
        while (credit > 0 && !saturn.sleeping) {
            if (saturn.pc == ROM_MAKEBEEP && beep_enabled && beep_hook()) break;
            Address pc = saturn.pc;
            cyc = 2;
            step_instruction();
            if ((uint32_t)(saturn.pc - pc) > 21) cyc += 6;
            credit -= cyc;
        }
    }
}
bool eng_idle(void) { return saturn.sleeping && kq_r == kq_w; }

/* ---------- display ---------- */
static uint32_t io_n(int r, int n) { uint32_t v = 0; while (n--) v = v << 4 | saturn.io[r + n]; return v; }
bool eng_lcd(uint8_t *px)
{
    if (!rom || !(saturn.io[0] & 8)) return false;
    int shift = saturn.io[0] & 7, lines = io_n(0x28, 2) & 63;
    if (!lines) lines = 63;
    int off = io_n(0x25, 3); if (off & 0x800) off -= 0x1000;
    off &= ~1;
    Address row = io_n(0x20, 5) & 0xffffe;
    int stride = 34 + off + (shift > 3 ? 2 : 0);
    for (int y = 0; y < LCD_H; y++) {
        Address a; int s;
        if (y <= lines) { a = row + y * stride; s = shift; }
        else { a = (io_n(0x30, 5) & 0xffffe) + (y - lines - 1) * 34; s = 0; }
        for (int x = 0; x < LCD_W; x++) {
            Address q = (a + ((x + s) >> 2)) & 0xfffff;
            Nibble *p = rpage[q >> 12];
            px[y * LCD_W + x] = p ? (p[q & 0xfff] >> ((x + s) & 3)) & 1 : 0;
        }
    }
    return true;
}
unsigned eng_annunciators(void)
{
    unsigned a = saturn.io[0x0b] | saturn.io[0x0c] << 4;
    return rom && (a & 0x80) ? a & 0x3f : 0;
}
int eng_contrast(void) { return saturn.io[1] | (saturn.io[2] & 1) << 4; }

/* ---------- lifecycle ---------- */
void eng_reset(void)
{
    memset(&saturn, 0, sizeof saturn);
    saturn.hexmode = HEX;
    saturn.rstk_ptr = -1;
    saturn.interruptable = saturn.kbd_ien = 1;
    saturn.timer2 = 0x2000;
    for (int i = 0; i < NB_MCTL; i++) saturn.mem_cntl[i].unconfigured = conf_tab[i];
    busy_ticks = 0;
    remap();
}
void eng_cold(void) { memset(ram, 0, sizeof ram); eng_reset(); }
bool eng_has_rom(void) { return rom != NULL; }
char eng_rom_rev(void) { return rom_rev; }

bool eng_load_rom(const uint8_t *data, size_t n, char *err, size_t errn)
{
    static const uint8_t magic[8] = {2, 3, 6, 9, 11, 1, 0, 8};
    Nibble *m = malloc(ROM_SIZE);
    int fmt = -1;
    if (!m) { snprintf(err, errn, "Out of memory."); return false; }
    for (int f = 0; f < 3 && fmt < 0; f++) {
        if (n != (f ? ROM_SIZE / 2 : ROM_SIZE)) continue;
        for (size_t i = 0; i < ROM_SIZE; i++)
            m[i] = f == 0 ? data[i] & 15 : f == 1 ? (data[i >> 1] >> ((i & 1) * 4)) & 15
                                                  : (data[i >> 1] >> ((~i & 1) * 4)) & 15;
        if (!memcmp(m, magic, 8)) fmt = f;
    }
    if (fmt < 0 || m[0x29] != 0) {
        free(m);
        snprintf(err, errn, n == ROM_SIZE / 4 ? "That is an HP 48S/SX firmware image. The 48G needs the 48GX image (gxrom-r)."
                                              : "That file is not an HP 48G/GX firmware image.");
        return false;
    }
    memset(m + 0x100, 0, 0x40); /* dumps contain live hardware registers here */
    free(rom);
    rom = m;
    rom_rev = '?';
    for (int i = 0; i < ROM_SIZE - 24; i++) { /* "HP48-R" */
        static const char tag[] = "HP48-";
        int k = 0;
        while (k < 5 && (m[i + 2 * k] | m[i + 2 * k + 1] << 4) == tag[k]) k++;
        if (k == 5) { rom_rev = m[i + 10] | m[i + 11] << 4; break; }
    }
    beep_enabled = true;
    eng_cold();
    return true;
}

#define STATE_MAGIC "HP48GST1"
size_t eng_save(uint8_t *b, size_t cap)
{
    size_t need = 8 + sizeof saturn + RAM_SIZE / 2;
    if (!b) return need;
    if (cap < need || !rom) return 0;
    memcpy(b, STATE_MAGIC, 8);
    memcpy(b + 8, &saturn, sizeof saturn);
    b += 8 + sizeof saturn;
    for (int i = 0; i < RAM_SIZE; i += 2) *b++ = ram[i] | ram[i + 1] << 4;
    return need;
}
bool eng_restore(const uint8_t *b, size_t n)
{
    if (!rom || n != 8 + sizeof saturn + RAM_SIZE / 2 || memcmp(b, STATE_MAGIC, 8)) return false;
    memcpy(&saturn, b + 8, sizeof saturn);
    b += 8 + sizeof saturn;
    for (int i = 0; i < RAM_SIZE; i += 2, b++) { ram[i] = *b & 15; ram[i + 1] = *b >> 4; }
    if (saturn.rstk_ptr < -1 || saturn.rstk_ptr >= NB_RSTK || saturn.p > 15) { eng_cold(); return false; }
    memset(keybuf, 0, sizeof keybuf);
    memset(key_dn, 0, sizeof key_dn);
    busy_ticks = 0;
    remap();
    return true;
}
/* The calculator keeps time as "clock value when timer 2 reaches zero". */
void eng_set_clock(int64_t t)
{
    t += saturn.timer2;
    int64_t off = t + 0x00b40000; /* auto-off ten minutes from now */
    uint16_t crc = 0;
    for (int i = 0; i < 13; i++, t >>= 4) {
        ram[0x58 + i] = t & 15;
        crc = (crc >> 4) ^ (((crc ^ (t & 15)) & 15) * 0x1081);
    }
    for (int i = 0; i < 4; i++) ram[0x65 + i] = (crc >> (4 * i)) & 15;
    for (int i = 0; i < 13; i++, off >>= 4) ram[0x69 + i] = off & 15;
    ram[0x76] = 15;
}

/* ---------- objects on the stack ---------- */
#define TEMPTOP 0x806ee
#define RSKTOP 0x806f3
#define DSKTOP 0x806f8
#define AVMEM 0x807ed
static Address r5(Address a) { Address v = 0; for (int i = 4; i >= 0; i--) v = v << 4 | mem_read(a + i); return v; }
static void w5(Address a, Address v) { for (int i = 0; i < 5; i++, v >>= 4) bus_write_nibble(a + i, v & 15); }
bool eng_ready(void) { return rom && saturn.sleeping && (saturn.io[0] & 8) && kq_r == kq_w && mapped(M_RAM, 0x80000) && saturn.interruptable; }
/* At the plain stack: not editing, and no form, plot or browser open. */
bool eng_at_stack(void) { return eng_ready() && mem_read(0x8080a) == 4; }
int eng_depth(void)
{
    if (!rom) return 0;
    int n = 0;
    Address s = r5(DSKTOP);
    while (n < 50000 && s < 0xbfffb && r5(s)) { n++; s += 5; }
    return n;
}
/* Run the firmware's own memory clean-up as a subroutine, then put the CPU back. */
static void garbage_collect(void)
{
    static __typeof__(saturn) keep;
    keep = saturn;
    saturn.p = 0; saturn.hexmode = HEX; saturn.interruptable = 0; saturn.sleeping = 0;
    saturn.rstk_ptr = 0; saturn.rstk[0] = 0xfffff;
    saturn.pc = 0x0613e;
    for (long i = 0; i < 20000000 && saturn.pc != 0xfffff; i++) step_instruction();
    saturn = keep;
}
bool eng_push_object(const uint8_t *o, int n)
{
    if (!eng_ready()) return false;
    int l = n + 6;
    Address a = r5(TEMPTOP), b = r5(RSKTOP), c = r5(DSKTOP);
    if (b + l + 2000 > c) { garbage_collect(); a = r5(TEMPTOP); b = r5(RSKTOP); c = r5(DSKTOP); }
    if (a < 0x80000 || b < a || c < b || b + l + 250 > c) return false;
    for (Address i = b - a - 1; i >= 0; i--) bus_write_nibble(a + l + i, mem_read(a + i));
    w5(TEMPTOP, a + l);
    w5(RSKTOP, b + l);
    w5(a + l - 5, l);
    bus_write_nibble(a, 0);
    for (int i = 0; i < n; i++) bus_write_nibble(a + 1 + i, o[i]);
    c -= 5;
    w5(c, a + 1);
    w5(DSKTOP, c);
    w5(AVMEM, (c - b - l) / 5);
    return true;
}
bool eng_dup(void)
{
    if (!eng_ready() || !eng_depth()) return false;
    Address c = r5(DSKTOP), b = r5(RSKTOP), o = r5(c);
    if (b + 250 > c) { garbage_collect(); c = r5(DSKTOP); b = r5(RSKTOP); o = r5(c); }
    if (b + 250 > c) return false;
    w5(c - 5, o); w5(DSKTOP, c - 5); w5(AVMEM, (c - 5 - b) / 5);
    return true;
}
bool eng_push_string(const uint8_t *s, int n)
{
    uint8_t *o = malloc(10 + 2 * n);
    if (!o) return false;
    Address p = 0x02a2c, l = 5 + 2 * n;
    for (int i = 0; i < 5; i++, p >>= 4, l >>= 4) { o[i] = p & 15; o[5 + i] = l & 15; }
    for (int i = 0; i < n; i++) { o[10 + 2 * i] = s[i] & 15; o[11 + 2 * i] = s[i] >> 4; }
    bool ok = eng_push_object(o, 10 + 2 * n);
    free(o);
    return ok;
}
bool eng_push_real(const char *mant12, int exp10, bool neg)
{
    uint8_t o[21]; Address p = 0x02933; int e = exp10 < 0 ? exp10 + 1000 : exp10;
    for (int i = 0; i < 5; i++, p >>= 4) o[i] = p & 15;
    for (int i = 0; i < 3; i++, e /= 10) o[5 + i] = e % 10;
    for (int i = 0; i < 12; i++) o[19 - i] = mant12[i] - '0';
    o[20] = neg ? 9 : 0;
    return eng_push_object(o, 21);
}
static int obj_size(Address o, int depth)
{
    if (depth > 200) return -1;
    int l, s;
    switch (r5(o)) {
    case 0x02911: return 10;
    case 0x02933: return 21;
    case 0x02955: return 26;
    case 0x02977: return 37;
    case 0x0299d: return 47;
    case 0x029bf: return 7;
    case 0x029e8: case 0x02a0a: case 0x02a2c: case 0x02a4e: case 0x02b1e: case 0x02b40: case 0x02b62:
    case 0x02b88: case 0x02bcc: case 0x02bee: case 0x02c10: case 0x02dcc: return 5 + r5(o + 5);
    case 0x02baa: return 15;
    case 0x02e92: return 11;
    case 0x02e48: case 0x02e6d: return 7 + 2 * (mem_read(o + 5) | mem_read(o + 6) << 4);
    case 0x02afc:
        l = 7 + 2 * (mem_read(o + 5) | mem_read(o + 6) << 4);
        s = obj_size(o + l, depth + 1);
        return s < 0 ? -1 : l + s;
    case 0x02a96:
        if (!(s = r5(o + 8))) return 13;
        l = 8 + s;
        l += 4 + 2 * (mem_read(o + l) | mem_read(o + l + 1) << 4);
        s = obj_size(o + l, depth + 1);
        return s < 0 ? -1 : l + s;
    case 0x02a74: case 0x02ab8: case 0x02ada: case 0x02d9d:
        for (l = 5; r5(o + l) != 0x0312b;) {
            if ((s = obj_size(o + l, depth + 1)) < 0 || l > 0x80000) return -1;
            l += s;
        }
        return l + 5;
    }
    return 5; /* pointer to a built-in */
}
static Address level(int n) { return n < 1 || n > eng_depth() ? 0 : r5(r5(DSKTOP) + 5 * (n - 1)); }
int eng_export(int lv, uint8_t *out, size_t cap)
{
    Address o = level(lv);
    int n = o ? obj_size(o, 0) : -1;
    if (n < 0 || (size_t)(8 + (n + 1) / 2) > cap) return -1;
    if (n == 5) return -1;
    memcpy(out, "HPHP48-", 7);
    out[7] = rom_rev;
    for (int i = 0; i < n; i += 2) out[8 + i / 2] = mem_read(o + i) | (i + 1 < n ? mem_read(o + i + 1) << 4 : 0);
    return 8 + (n + 1) / 2;
}
bool eng_import(const uint8_t *f, size_t n, char *err, size_t errn)
{
    if (n > 130000) { snprintf(err, errn, "That file is larger than the calculator's 128 KB memory."); return false; }
    if (!eng_at_stack()) { snprintf(err, errn, "The calculator is off, busy or in the middle of something. Press ON to get back to the stack, then try again."); return false; }
    bool ok;
    if (n > 10 && !memcmp(f, "HPHP48-", 7)) {
        uint8_t *o = malloc(2 * (n - 8));
        if (!o) return false;
        for (size_t i = 0; i < 2 * (n - 8); i++) o[i] = (f[8 + i / 2] >> (4 * (i & 1))) & 15;
        ok = eng_push_object(o, (int)(2 * (n - 8)));
        free(o);
    } else {
        for (size_t i = 0; i < n; i++)
            if (!f[i]) { snprintf(err, errn, "That is not an HP 48 object or a text file."); return false; }
        ok = eng_push_string(f, (int)n);
    }
    if (!ok) snprintf(err, errn, "Not enough free memory in the calculator.");
    return ok;
}
static int real_text(Address a, char *o)
{
    char m[13]; int e = 0, n = 12, k = 0;
    for (int i = 2; i >= 0; i--) e = e * 10 + mem_read(a + i);
    if (e >= 500) e -= 1000;
    for (int i = 0; i < 12; i++) m[i] = '0' + mem_read(a + 14 - i);
    while (n > 1 && m[n - 1] == '0') n--;
    if (mem_read(a + 15) == 9) o[k++] = '-';
    if (m[0] == '0') { strcpy(o + k, "0"); return k + 1; }
    if (e >= 0 && e < 12) {
        for (int i = 0; i <= e || i < n; i++) { if (i == e + 1) o[k++] = '.'; o[k++] = i < 12 ? m[i] : '0'; }
    } else if (e < 0 && n - e - 1 <= 12) {
        o[k++] = '.';
        for (int i = -1; i > e; i--) o[k++] = '0';
        for (int i = 0; i < n; i++) o[k++] = m[i];
    } else {
        for (int i = 0; i < n; i++) { if (i == 1) o[k++] = '.'; o[k++] = m[i]; }
        k += sprintf(o + k, "E%d", e);
    }
    o[k] = 0;
    return k;
}
int eng_level_text(int lv, char *out, size_t cap)
{
    Address o = level(lv);
    if (!o || cap < 64) return -1;
    switch (r5(o)) {
    case 0x02933: return real_text(o + 5, out);
    case 0x02977: {
        int k = 0;
        out[k++] = '('; k += real_text(o + 5, out + k); out[k++] = ','; k += real_text(o + 21, out + k);
        out[k++] = ')'; out[k] = 0;
        return k;
    }
    case 0x02a2c: {
        int n = (r5(o + 5) - 5) / 2;
        if (n < 0 || (size_t)n + 1 > cap) return -1;
        for (int i = 0; i < n; i++) out[i] = mem_read(o + 10 + 2 * i) | mem_read(o + 11 + 2 * i) << 4;
        out[n] = 0;
        return n;
    }
    }
    return -1;
}

/* Power-on, answer "Try To Recover Memory?" with NO, and leave a clean stack. */
void eng_first_boot(int64_t clock)
{
    void (*cb)(int, int) = eng_beep_cb;
    eng_beep_cb = NULL;
    eng_cold();
    eng_run(8192 * 4, 1);
    eng_queue_tap(5);
    eng_run(8192 * 3, 1);
    eng_queue_tap(K_ON);
    eng_run(8192, 1);
    eng_set_clock(clock);
    eng_beep_cb = cb;
}
