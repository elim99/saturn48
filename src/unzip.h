/* Minimal ZIP reader (stored + deflate) with CRC check, written for this app. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef struct { const uint8_t *in; size_t n, p; uint32_t b; int k; uint8_t *out; size_t cap, o; int err; } Inf;
static int zb(Inf *s, int n)
{
    while (s->k < n) { if (s->p >= s->n) { s->err = 1; return 0; } s->b |= (uint32_t)s->in[s->p++] << s->k; s->k += 8; }
    int v = s->b & ((1u << n) - 1); s->b >>= n; s->k -= n; return v;
}
typedef struct { short cnt[16], sym[288]; } Huf;
static void hbuild(Huf *h, const uint8_t *len, int n)
{
    short of[16] = {0};
    memset(h->cnt, 0, sizeof h->cnt);
    for (int i = 0; i < n; i++) h->cnt[len[i]]++;
    h->cnt[0] = 0;
    for (int i = 1; i < 16; i++) of[i] = of[i - 1] + h->cnt[i - 1];
    for (int i = 0; i < n; i++) if (len[i]) h->sym[of[len[i]]++] = i;
}
static int hdec(Inf *s, const Huf *h)
{
    int code = 0, first = 0, idx = 0;
    for (int l = 1; l < 16; l++) {
        code |= zb(s, 1); int c = h->cnt[l];
        if (code - c < first) return h->sym[idx + code - first];
        idx += c; first = (first + c) << 1; code <<= 1;
        if (s->err) return -1;
    }
    s->err = 1; return -1;
}
static bool inflate_raw(const uint8_t *in, size_t n, uint8_t *out, size_t cap)
{
    static const short lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},
        le[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},
        db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577},
        de[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    static const uint8_t ord[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    Inf s = {in, n, 0, 0, 0, out, cap, 0, 0};
    int last;
    do {
        last = zb(&s, 1);
        int t = zb(&s, 2);
        if (t == 0) {
            s.b = 0; s.k = 0;
            if (s.p + 4 > n) return false;
            size_t l = in[s.p] | in[s.p + 1] << 8; s.p += 4;
            if (s.p + l > n || s.o + l > cap) return false;
            memcpy(out + s.o, in + s.p, l); s.o += l; s.p += l;
            continue;
        }
        if (t == 3) return false;
        uint8_t len[320] = {0}; Huf L, D;
        if (t == 1) {
            for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            hbuild(&L, len, 288);
            for (int i = 0; i < 30; i++) len[i] = 5;
            hbuild(&D, len, 30);
        } else {
            int nl = zb(&s, 5) + 257, nd = zb(&s, 5) + 1, nc = zb(&s, 4) + 4, i = 0;
            if (nl > 286 || nd > 30) return false;
            for (int j = 0; j < nc; j++) len[ord[j]] = zb(&s, 3);
            hbuild(&L, len, 19); memset(len, 0, sizeof len);
            while (i < nl + nd) {
                int y = hdec(&s, &L), r, v = 0;
                if (s.err) return false;
                if (y < 16) { len[i++] = y; continue; }
                if (y == 16) { if (!i) return false; v = len[i - 1]; r = 3 + zb(&s, 2); }
                else r = y == 17 ? 3 + zb(&s, 3) : 11 + zb(&s, 7);
                if (i + r > nl + nd) return false;
                while (r--) len[i++] = v;
            }
            hbuild(&L, len, nl); hbuild(&D, len + nl, nd);
        }
        for (;;) {
            int y = hdec(&s, &L);
            if (s.err) return false;
            if (y < 256) { if (s.o >= cap) return false; out[s.o++] = y; continue; }
            if (y == 256) break;
            if ((y -= 257) > 28) return false;
            int l = lb[y] + zb(&s, le[y]), d = hdec(&s, &D);
            if (s.err || d < 0 || d > 29) return false;
            size_t dist = db[d] + zb(&s, de[d]);
            if (dist > s.o || s.o + l > cap) return false;
            for (; l--; s.o++) out[s.o] = out[s.o - dist];
        }
    } while (!last && !s.err);
    return !s.err && s.o == cap;
}
static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t c = ~0u;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xedb88320u & -(c & 1)); }
    return ~c;
}
#define Z2(p) ((p)[0] | (p)[1] << 8)
#define Z4(p) ((uint32_t)(Z2(p) | (uint32_t)Z2((p) + 2) << 16))
/* Return the first member that is 512 KB or 1 MB (a firmware image), malloc'd. */
static uint8_t *zip_find_rom(const uint8_t *z, size_t n, size_t *outn)
{
    if (n < 22) return NULL;
    size_t e = n - 22;
    while (Z4(z + e) != 0x06054b50) if (!e-- || n - e > 66000) return NULL;
    size_t p = Z4(z + e + 16);
    for (int i = Z2(z + e + 10); i-- > 0 && p + 46 <= n && Z4(z + p) == 0x02014b50;) {
        uint32_t csz = Z4(z + p + 20), usz = Z4(z + p + 24), crc = Z4(z + p + 16), lo = Z4(z + p + 42);
        int m = Z2(z + p + 10);
        if ((usz == 0x80000 || usz == 0x100000) && (size_t)lo + 30 <= n) {
            size_t d = (size_t)lo + 30 + Z2(z + lo + 26) + Z2(z + lo + 28);
            uint8_t *o = d + csz <= n ? malloc(usz) : NULL;
            bool ok = o && (m == 0 ? csz == usz && memcpy(o, z + d, usz) : m == 8 && inflate_raw(z + d, csz, o, usz));
            if (ok && crc32_of(o, usz) == crc) { *outn = usz; return o; }
            free(o);
        }
        p += 46 + Z2(z + p + 28) + Z2(z + p + 30) + Z2(z + p + 32);
    }
    return NULL;
}
