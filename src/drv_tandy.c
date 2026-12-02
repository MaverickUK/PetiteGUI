/* Tandy 1000 mode 0Ah: 640x200, four 8 KiB banks, rows interleaved
 * by y modulo four. Each eight pixels use adjacent low/high plane bytes. */
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"

#define ROW(y) ((uint8_t __far *)MK_FP(0xB800, ((unsigned)(y) & 3u) * 0x2000u + ((unsigned)(y) >> 2) * 160u))

/* Translate Ink's RGBI colours into four usable contrast levels. */
static const uint8_t ink[16] = {0,1,1,2,1,1,1,2,1,2,2,2,2,2,3,3};
static const uint8_t rgb[4] = {0,1,3,15};

int tandy_detect(void)
{
    /* PCjr has a different model ID, even if it also has mode 0Ah. */
    return *(const uint8_t __far *)MK_FP(0xFFFF, 0x000E) == 0xFF &&
           *(const uint8_t __far *)MK_FP(0xFC00, 0) == 0x21;
}

/* Positive SL/2 identification. Do not infer Video II from a Tandy name,
 * mode 0Ah support, or an EGA-like mode number. Other ROMs are not presumed. */
int tandy_video2_detect(void)
{
    union REGS r;
    struct SREGS regs;
    const uint8_t __far *cfg;

    if (!tandy_detect())
        return 0;
    memset(&r, 0, sizeof r);
    segread(&regs);
    r.x.ax = 0xC000;
    int86x(0x15, &r, &r, &regs);
    if (r.x.cflag || regs.es < 0xC000 || r.x.bx > 0xFFFAu ||
        ((unsigned long)regs.es << 4) + r.x.bx + 4 > 0xFFFFFUL)
        return 0;
    cfg = (const uint8_t __far *)MK_FP(regs.es, r.x.bx);
    return *(const unsigned __far *)cfg >= 3 &&
           cfg[2] == 0xFF && cfg[3] == 0 && cfg[4] == 0x13;
}

static unsigned video_reserved;
/* Reserve the DOS-owned part of the shared page: 9800h-9BFFh for
 * original Tandy video, 9000h-9BFFh for the Video II 64 KiB aperture. */
int tandy_reserve(int video2)
{
    union REGS r;
    struct SREGS s;
    unsigned m, owner, strategy, spare = 0;
    unsigned paras = video2 ? 0x0C00 : 0x0400;
    unsigned base = 0x9C00 - paras;
    unsigned long next;
    const uint8_t __far *type;

    if (_osmajor < 3 ||
        *(const unsigned __far *)MK_FP(0x40, 0x13) != 624)
        return 0;
    segread(&s);
    r.h.ah = 0x52;
    int86x(0x21, &r, &r, &s);
    if (r.x.bx < 2)
        return 0;
    m = *(const unsigned __far *)MK_FP(s.es, r.x.bx - 2);
    /* Walk conventional MCBs read-only. Refuse linked UMBs, malformed
     * chains, unexpected memory layouts, or an occupied video tail. */
    for (;;) {
        if (m < 0x50 || m >= 0x9C00)
            return 0;
        type = (const uint8_t __far *)MK_FP(m, 0);
        next = (unsigned long)m + 1 + *(const unsigned __far *)MK_FP(m, 3);
        if (next > 0x9C00)
            return 0;
        if (*type == 'Z')
            break;
        if (*type != 'M' || next >= base)
            return 0;
        m = (unsigned)next;
    }
    owner = *(const unsigned __far *)MK_FP(m, 1);
    /* A smaller conventional arena already excludes video. */
    if (next <= base)
        return !video2; /* Video II also needs an allocated aperture to probe. */
    if (owner || next != 0x9C00 || m >= base)
        return 0;
    r.x.ax = 0x5800;
    int86(0x21, &r, &r);
    if (r.x.cflag)
        return 0;
    strategy = r.x.ax;
    r.x.ax = 0x5801;
    r.x.bx = 2; /* conventional last fit */
    int86(0x21, &r, &r);
    if (r.x.cflag)
        return 0;
    if (_dos_allocmem(paras, &spare) != 0)
        spare = 0;
    r.x.ax = 0x5801;
    r.x.bx = strategy;
    int86(0x21, &r, &r);
    if (r.x.cflag || spare != base ||
        *(const uint8_t __far *)MK_FP(base - 1, 0) != 'Z' ||
        *(const unsigned __far *)MK_FP(base - 1, 1) != _psp ||
        *(const unsigned __far *)MK_FP(base - 1, 3) != paras) {
        if (spare)
            _dos_freemem(spare);
        return 0;
    }
    video_reserved = paras;
    return 1;
}

static void tga_palette(const uint8_t *map)
{
    int i;
    union REGS r;
    for (i = 0; i < 4; i++) {
        r.x.ax = 0x1000;
        r.h.bl = (uint8_t)i;
        r.h.bh = map[rgb[i]] & 15;
        int86(0x10, &r, &r);
    }
}

static void tga_init(void)
{
    union REGS r;
    uint8_t map[16];
    int i;
    r.x.ax = 0x000A;
    int86(0x10, &r, &r);
    r.x.ax = 0x0F00;
    int86(0x10, &r, &r);
    if (r.h.al != 0x0A)
        return;
    for (i = 0; i < 16; i++)
        map[i] = (uint8_t)i;
    tga_palette(map);
}

static void row_set(uint8_t __far *p, int x, int w, uint8_t lo, uint8_t hi, int flip)
{
    int g, end = (x + w - 1) >> 3;
    uint8_t l = (uint8_t)(0xFFu >> (x & 7));
    uint8_t r = (uint8_t)(0xFFu << (7 - ((x + w - 1) & 7)));
    g = x >> 3;
    p += 2 * g;
    if (g == end)
        l &= r;
    if (flip) {
        p[0] ^= l & lo;
        p[1] ^= l & hi;
    } else {
        p[0] = (p[0] & ~l) | (lo & l);
        p[1] = (p[1] & ~l) | (hi & l);
    }
    if (g == end)
        return;
    p += 2;
    ++g;
    if (!flip && lo == hi && end > g) {
        _fmemset(p, lo, (end - g) * 2);
        p += (end - g) * 2;
        g = end;
    }
    for (; g < end; g++, p += 2) {
        if (flip) {
            p[0] ^= lo;
            p[1] ^= hi;
        } else {
            p[0] = lo;
            p[1] = hi;
        }
    }
    if (flip) {
        p[0] ^= r & lo;
        p[1] ^= r & hi;
    } else {
        p[0] = (p[0] & ~r) | (lo & r);
        p[1] = (p[1] & ~r) | (hi & r);
    }
}

static void tga_fill(int x, int y, int w, int h, uint8_t c)
{
    uint8_t p = ink[c & 15], lo = p & 1 ? 0xFF : 0, hi = p & 2 ? 0xFF : 0;
    for (; h; h--, y++)
        row_set(ROW(y), x, w, lo, hi, 0);
}

static void tga_pattern(int x, int y, int w, int h, const uint8_t *pat, uint8_t on, uint8_t off)
{
    uint8_t a = ink[on & 15], b = ink[off & 15];
    for (; h; h--, y++) {
        uint8_t v = pat[y & 1];
        uint8_t lo = (a & 1 ? v : 0) | (b & 1 ? (uint8_t)~v : 0);
        uint8_t hi = (a & 2 ? v : 0) | (b & 2 ? (uint8_t)~v : 0);
        row_set(ROW(y), x, w, lo, hi, 0);
    }
}

static void span(int x, int y, uint16_t bits, int n, uint8_t c, int flip)
{
    uint8_t __far *p = ROW(y) + 2 * (x >> 3);
    int s = x & 7, k;
    uint8_t b[3], index = ink[c & 15];
    if (n < 16)
        bits &= (uint16_t)(0xFFFFu << (16 - n));
    b[0] = (uint8_t)((bits >> 8) >> s);
    b[1] = (uint8_t)(bits >> s);
    b[2] = (uint8_t)(bits << (8 - s));
    for (k = 0; k < 3; k++, p += 2) {
        uint8_t m = b[k];
        if (!m)
            continue;
        if (flip) {
            if (index & 1) p[0] ^= m;
            if (index & 2) p[1] ^= m;
        } else {
            p[0] = (p[0] & ~m) | (index & 1 ? m : 0);
            p[1] = (p[1] & ~m) | (index & 2 ? m : 0);
        }
    }
}

static void tga_span(int x, int y, uint16_t bits, int n, uint8_t c)
{
    span(x, y, bits, n, c, 0);
}

static void tga_xor_span(int x, int y, uint16_t bits, int n, uint8_t c)
{
    span(x, y, bits, n, c, 1);
}

static void tga_xor_fill(int x, int y, int w, int h)
{
    for (; h; h--, y++)
        row_set(ROW(y), x, w, 0xFF, 0xFF, 1);
}

static int row_bytes(int x, int w)
{
    return 2 * (((x + w - 1) >> 3) - (x >> 3) + 1);
}

static long tga_save_size(int x, int y, int w, int h)
{
    (void)y;
    return (long)row_bytes(x, w) * h;
}

static void tga_save(int x, int y, int w, int h, uint8_t __far *buf)
{
    int n = row_bytes(x, w), off = 2 * (x >> 3);
    for (; h; h--, y++, buf += n)
        _fmemcpy(buf, ROW(y) + off, n);
}

static void tga_restore(int x, int y, int w, int h, const uint8_t __far *buf)
{
    int n = row_bytes(x, w), off = 2 * (x >> 3);
    for (; h; h--, y++, buf += n)
        _fmemcpy(ROW(y) + off, buf, n);
}

static int tga_dump(FILE *f)
{
    uint8_t buf[256];
    unsigned o;
    for (o = 0; o < 0x8000u; o += sizeof buf) {
        _fmemcpy(buf, MK_FP(0xB800, o), sizeof buf);
        if (fwrite(buf, 1, sizeof buf, f) != sizeof buf)
            return 0;
    }
    return 1;
}

static void tga_put_row(int x, int y, int n, const uint8_t *pix)
{
    uint8_t __far *p = ROW(y) + 2 * (x >> 3);
    int b;
    for (; n > 0; n -= 8) {
        uint8_t lo = 0, hi = 0;
        for (b = 0; b < 8; b++) {
            uint8_t c = ink[*pix++ & 15];
            lo = (uint8_t)((lo << 1) | (c & 1));
            hi = (uint8_t)((hi << 1) | (c >> 1));
        }
        *p++ = lo;
        *p++ = hi;
    }
}

static void tga_copy_rows(int x, int y, int w, int h, int to_y)
{
    int off = 2 * (x >> 3), n = w >> 2, r;
    if (to_y > y)
        for (r = h - 1; r >= 0; r--)
            _fmemcpy(ROW(to_y + r) + off, ROW(y + r) + off, n);
    else
        for (r = 0; r < h; r++)
            _fmemcpy(ROW(to_y + r) + off, ROW(y + r) + off, n);
}

static void tga_move_down(int x, int y, int w, int h, int dy)
{
    tga_copy_rows(x, y, w, h, y + dy);
}

static uint8_t tga_peek(int x, int y)
{
    const uint8_t __far *p = ROW(y) + 2 * (x >> 3);
    int s = 7 - (x & 7);
    return rgb[((p[0] >> s) & 1) | (((p[1] >> s) & 1) << 1)];
}

static void tga_blank(int off)
{
    /* Gate-array palette mask: 00 forces register zero, 0F is mode 0A's normal mask. */
    outp(0x3DA, 1);
    outp(0x3DE, off ? 0 : 0x0F);
}

static void tga_text(int x, int y, const uint8_t __far *font, const char *s, int n, uint8_t c)
{
    int r, i;
    for (r = 0; r < 8; r++)
        for (i = 0; i < n; i++) {
            uint16_t bits = (uint16_t)font[(uint8_t)s[i] * 8 + r] << 8;
            if (bits)
                tga_span(x + 8 * i, y + r, bits, 8, c);
        }
}

const Driver drv_tandy = {
    "Ink (Tandy)",
    tga_init, tga_fill, tga_pattern, tga_span, tga_xor_fill,
    tga_save_size, tga_save, tga_restore, tga_dump,
    tga_put_row, tga_move_down, tga_xor_span, tga_peek, tga_blank, tga_palette,
    tga_text, tga_copy_rows, 1
};

/* IBM PCjr uses a different CPU aperture and is never detected as Tandy. */
int pcjr_detect(void)
{
    return *(const uint8_t __far *)MK_FP(0xFFFF, 0x000E) == 0xFD;
}

int pcjr_page_safe(void)
{
    union REGS r;
    struct SREGS regs;
    unsigned m, covered = 0;
    unsigned long start, end;
    const uint8_t __far *block;

    if (!pcjr_detect() || _osmajor < 3)
        return 0;
    segread(&regs);
    r.h.ah = 0x52;
    int86x(0x21, &r, &r, &regs);
    if (r.x.bx < 2)
        return 0;
    m = *(const unsigned __far *)MK_FP(regs.es, r.x.bx - 2);
    for (;;) {
        if (m < 0x50 || m >= 0xA000)
            return 0;
        block = (const uint8_t __far *)MK_FP(m, 0);
        start = (unsigned long)m + 1;
        end = start + *(const unsigned __far *)MK_FP(m, 3);
        if (end > 0xA000 || (*block != 'M' && *block != 'Z'))
            return 0;
        if (start <= 0x1800 && end >= 0x2000 &&
            *(const unsigned __far *)MK_FP(m, 1) == 8)
            covered = 1;
        if (*block == 'Z')
            return covered || end <= 0x1800;
        m = (unsigned)end;
    }
}

static int jr_active;

void pcjr_leave_video(void)
{
    jr_active = 0;
}

int pcjr_video_active(void)
{
    return jr_active;
}

static int v2_active;

int tandy_video2_active(void)
{
    return v2_active;
}

static void array_reg(uint8_t reg, uint8_t value)
{
    (void)inp(0x3DA);
    outp(0x3DA, reg);
    outp(0x3DE, value);
}

void tandy_leave_video2(void)
{
    if (v2_active) {
        array_reg(5, 0);
        v2_active = 0;
    }
}

static uint8_t __far *packed_row(unsigned y)
{
    if (v2_active)
        return (uint8_t __far *)MK_FP(0xA000, y * 320u);
    if (jr_active)
        return (uint8_t __far *)MK_FP(0x1800, (y & 3u) * 0x2000u + (y >> 2) * 160u);
    return ROW(y);
}

static void v2_palette(const uint8_t *map)
{
    int i;
    for (i = 0; i < 16; i++)
        array_reg((uint8_t)(0x10 + i), map[i] & 15);
}

static int v2_alias(unsigned offset)
{
    volatile uint8_t __far *ram = (volatile uint8_t __far *)MK_FP(0x9000, offset);
    volatile const uint8_t __far *view = (volatile const uint8_t __far *)MK_FP(0xA000, offset);
    uint8_t original = *ram, value = original ^ 0xA5;
    int ok;

    *ram = value;
    ok = *view == value;
    value ^= 0xFF;
    *ram = value;
    ok = ok && *view == value;
    *ram = original;
    return ok;
}

static void v2_init(void)
{
    static const uint8_t regs[] = {4, 0xFF, 5, 6, 6, 200, 7, 0xE0, 9, 0, 12, 0, 13, 0};
    uint8_t map[16];
    union REGS r;
    unsigned i;

    /* Guard the hardware entry too, even if an unrelated caller picks the driver. */
    if (video_reserved != 0x0C00 || !tandy_video2_detect())
        return;
    r.x.ax = 0x000A;
    int86(0x10, &r, &r);
    r.x.ax = 0x0F00;
    int86(0x10, &r, &r);
    if (r.h.al != 0x0A)
        return;
    /* No writes to A000 until it aliases the DOS allocation. Probe only
     * the part DOS lent us; the final 16 KiB remain BIOS-reserved video. */
    array_reg(5, 1);
    if (!v2_alias(0) || !v2_alias(0xBFFFu)) {
        array_reg(5, 0);
        return;
    }
    for (i = 0; i < sizeof regs; i += 2) {
        outp(0x3D4, regs[i]);
        outp(0x3D5, regs[i + 1]);
    }
    for (i = 0; i < 16; i++)
        map[i] = (uint8_t)i;
    v2_palette(map);
    array_reg(2, 0);
    v2_active = 1;
    for (i = 0; i < SCREEN_H; i++)
        _fmemset(packed_row(i), 0, 320);
}

/* Mode 09h has the same scanline addresses, but two packed RGBI pixels
 * per byte. Unlike mode 0Ah, the pixel value is the actual palette index. */
static void t16_palette(const uint8_t *map)
{
    int i;
    union REGS r;
    for (i = 0; i < 16; i++) {
        r.x.ax = 0x1000;
        r.h.bl = (uint8_t)i;
        r.h.bh = map[i] & 15;
        int86(0x10, &r, &r);
    }
}

static void t16_init(void)
{
    union REGS r;
    uint8_t map[16];
    int i;

    r.x.ax = 0x0009;
    int86(0x10, &r, &r);
    r.x.ax = 0x0F00;
    int86(0x10, &r, &r);
    if (r.h.al != 9)
        return;
    for (i = 0; i < 16; i++)
        map[i] = (uint8_t)i;
    t16_palette(map);
}

/* Pattern repeat and solid fills share the same masked edges, with the
 * interior in bytes. Phase zero is the leftmost pair on the screen. */
static void t16_row(int x, int y, int w, const uint8_t *pair, int flip)
{
    int g = x >> 1, last = (x + w - 1) >> 1;
    uint8_t __far *p = packed_row(y) + g;
    uint8_t left = x & 1 ? 0x0F : 0xFF;
    uint8_t right = (x + w) & 1 ? 0xF0 : 0xFF;

    for (; g <= last; g++, p++, left = 0xFF) {
        uint8_t m = g == last ? left & right : left;
        uint8_t v = pair[g & 3];
        if (flip)
            *p ^= m & v;
        else if (m == 0xFF)
            *p = v;
        else
            *p = (uint8_t)((*p & ~m) | (v & m));
    }
}

static void t16_solid(int x, int y, int w, int h, uint8_t c, int flip)
{
    uint8_t v = (uint8_t)((c & 15) * 17), pair[4];
    int bytes;
    uint8_t __far *p;

    if (!flip && !(x & 1) && !(w & 1)) {
        for (; h; h--, y++)
            _fmemset(packed_row(y) + (x >> 1), v, w >> 1);
        return;
    }
    if (!flip && w >= 4) {
        for (; h; h--, y++) {
            p = packed_row(y) + (x >> 1);
            if (x & 1) {
                *p = (uint8_t)((*p & 0xF0) | (v & 15));
                p++;
            }
            bytes = (w - (x & 1)) >> 1;
            _fmemset(p, v, bytes);
            if ((x + w) & 1) {
                p += bytes;
                *p = (uint8_t)((*p & 15) | (v & 0xF0));
            }
        }
        return;
    }
    pair[0] = pair[1] = pair[2] = pair[3] = v;
    for (; h; h--, y++)
        t16_row(x, y, w, pair, flip);
}

static void t16_fill(int x, int y, int w, int h, uint8_t c)
{
    t16_solid(x, y, w, h, c, 0);
}

static void t16_pattern(int x, int y, int w, int h, const uint8_t *pat, uint8_t on, uint8_t off)
{
    uint8_t pair[2][4];
    int i, p;

    on &= 15;
    off &= 15;
    for (p = 0; p < 2; p++)
        for (i = 0; i < 4; i++)
            pair[p][i] = (uint8_t)(((pat[p] & (0x80 >> (i * 2)) ? on : off) << 4) |
                                  (pat[p] & (0x40 >> (i * 2)) ? on : off));
    for (; h; h--, y++)
        t16_row(x, y, w, pair[y & 1], 0);
}

static void t16_bits(int x, int y, uint16_t bits, int n, uint8_t c, int flip)
{
    uint8_t __far *p = packed_row(y) + (x >> 1);
    uint8_t v = (uint8_t)((c & 15) * 17), mask;

    if ((x & 1) && n > 0) {
        if (bits & 0x8000u)
            *p = flip ? (uint8_t)(*p ^ (v & 15)) : (uint8_t)((*p & 0xF0) | (v & 15));
        p++;
        bits <<= 1;
        n--;
    }
    for (; n > 0 && bits; n -= 2, bits <<= 2, p++) {
        mask = (bits & 0x8000u ? 0xF0 : 0) | (n > 1 && (bits & 0x4000u) ? 15 : 0);
        if (mask)
            *p = flip ? (uint8_t)(*p ^ (v & mask)) : (uint8_t)((*p & ~mask) | (v & mask));
    }
}

static void t16_span(int x, int y, uint16_t bits, int n, uint8_t c)
{
    t16_bits(x, y, bits, n, c, 0);
}

static void t16_xor_span(int x, int y, uint16_t bits, int n, uint8_t c)
{
    t16_bits(x, y, bits, n, c, 1);
}

static void t16_xor_fill(int x, int y, int w, int h)
{
    t16_solid(x, y, w, h, 15, 1);
}

static int t16_bytes(int x, int w)
{
    return ((x + w - 1) >> 1) - (x >> 1) + 1;
}

static long t16_size(int x, int y, int w, int h)
{
    (void)y;
    return (long)t16_bytes(x, w) * h;
}

static void t16_save(int x, int y, int w, int h, uint8_t __far *buf)
{
    int n = t16_bytes(x, w), off = x >> 1;
    for (; h; h--, y++, buf += n)
        _fmemcpy(buf, packed_row(y) + off, n);
}

static void t16_restore(int x, int y, int w, int h, const uint8_t __far *buf)
{
    int n = t16_bytes(x, w), off = x >> 1;
    for (; h; h--, y++, buf += n)
        _fmemcpy(packed_row(y) + off, buf, n);
}

static void t16_put_row(int x, int y, int n, const uint8_t *pix)
{
    uint8_t __far *p = packed_row(y) + (x >> 1);
    for (; n > 0; n -= 2, pix += 2)
        *p++ = (uint8_t)((pix[0] << 4) | (pix[1] & 15));
}

static void t16_copy_rows(int x, int y, int w, int h, int to_y)
{
    int off = x >> 1, n = w >> 1, r;
    if (to_y > y)
        for (r = h - 1; r >= 0; r--)
            _fmemcpy(packed_row(to_y + r) + off, packed_row(y + r) + off, n);
    else
        for (r = 0; r < h; r++)
            _fmemcpy(packed_row(to_y + r) + off, packed_row(y + r) + off, n);
}

static void t16_move_down(int x, int y, int w, int h, int dy)
{
    t16_copy_rows(x, y, w, h, y + dy);
}

static uint8_t t16_peek(int x, int y)
{
    uint8_t v = packed_row(y)[x >> 1];
    return x & 1 ? v & 15 : v >> 4;
}

/* Append the mode to the otherwise identical 32 KiB dump. */
static int t16_dump(FILE *f)
{
    return tga_dump(f) && fputc(9, f) != EOF;
}

static void t16_text(int x, int y, const uint8_t __far *font, const char *s, int n, uint8_t c)
{
    int r, i;
    for (r = 0; r < 8; r++)
        for (i = 0; i < n; i++) {
            uint16_t bits = (uint16_t)font[(uint8_t)s[i] * 8 + r] << 8;
            if (bits)
                t16_span(x + 8 * i, y + r, bits, 8, c);
        }
}

static void jr_init(void)
{
    union REGS r;
    uint8_t map[16];
    int i;

    jr_active = 0;
    if (!pcjr_page_safe())
        return;
    /* Suppress the BIOS clear until its selected page has been checked. */
    r.x.ax = 0x0089;
    int86(0x10, &r, &r);
    r.x.ax = 0x0F00;
    int86(0x10, &r, &r);
    if ((r.h.al & 0x7F) != 9 ||
        (*(const uint8_t __far *)MK_FP(0x40, 0x8A) & 7) != 6)
        return;
    jr_active = 1;
    for (i = 0; i < 16; i++)
        map[i] = (uint8_t)i;
    t16_palette(map);
}

/* On the PCjr the gate-array protocol is different: use the BIOS
 * palette interface rather than writing a Tandy data port. */
static void jr_blank(int off)
{
    uint8_t map[16];
    int i;
    for (i = 0; i < 16; i++)
        map[i] = off ? 0 : (uint8_t)i;
    t16_palette(map);
}

static int jr_dump(FILE *f)
{
    uint8_t buf[256];
    unsigned off;
    for (off = 0; off < 0x8000u; off += sizeof buf) {
        _fmemcpy(buf, MK_FP(0x1800, off), sizeof buf);
        if (fwrite(buf, 1, sizeof buf, f) != sizeof buf)
            return 0;
    }
    return fputc(9, f) != EOF;
}

const Driver drv_pcjr = {
    "Ink (IBM PCjr)",
    jr_init, t16_fill, t16_pattern, t16_span, t16_xor_fill,
    t16_size, t16_save, t16_restore, jr_dump,
    t16_put_row, t16_move_down, t16_xor_span, t16_peek, jr_blank, t16_palette,
    t16_text, t16_copy_rows, 1
};

const Driver drv_tandy16 = {
    "Ink (Tandy 16-colour)",
    t16_init, t16_fill, t16_pattern, t16_span, t16_xor_fill,
    t16_size, t16_save, t16_restore, t16_dump,
    t16_put_row, t16_move_down, t16_xor_span, t16_peek, tga_blank, t16_palette,
    t16_text, t16_copy_rows, 1
};

static int v2_dump(FILE *f)
{
    uint8_t buf[320];
    unsigned y;
    for (y = 0; y < SCREEN_H; y++) {
        _fmemcpy(buf, packed_row(y), sizeof buf);
        if (fwrite(buf, 1, sizeof buf, f) != sizeof buf)
            return 0;
    }
    return fputc(0x12, f) != EOF; /* Private dump tag, not a BIOS mode. */
}

const Driver drv_tandy2 = {
    "Ink (Tandy Video II)",
    v2_init, t16_fill, t16_pattern, t16_span, t16_xor_fill,
    t16_size, t16_save, t16_restore, v2_dump,
    t16_put_row, t16_move_down, t16_xor_span, t16_peek, tga_blank, v2_palette,
    t16_text, t16_copy_rows, 1
};
