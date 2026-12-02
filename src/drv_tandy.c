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

/* Mode 0Ah's 32 KiB of shared video memory reaches 98000h on a 640 KiB EX.
 * The usual Tandy BIOS only reserves the last 16 KiB for DOS. Reserve the
 * other 16 KiB via DOS, with the MCB immediately BELOW the video area.
 * Keep that allocation until DOS exits, even when Petite swaps out. */
int tandy_reserve(void)
{
    union REGS r;
    struct SREGS s;
    unsigned m, owner, strategy, spare = 0;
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
        if (*type != 'M' || next >= 0x9800)
            return 0;
        m = (unsigned)next;
    }
    owner = *(const unsigned __far *)MK_FP(m, 1);
    /* A smaller conventional arena already excludes video. */
    if (next <= 0x9800)
        return 1;
    if (owner || next != 0x9C00 || m > 0x97FF)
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
    if (_dos_allocmem(0x0400, &spare) != 0)
        spare = 0;
    r.x.ax = 0x5801;
    r.x.bx = strategy;
    int86(0x21, &r, &r);
    if (r.x.cflag || spare != 0x9800 ||
        *(const uint8_t __far *)MK_FP(0x97FF, 0) != 'Z' ||
        *(const unsigned __far *)MK_FP(0x97FF, 1) != _psp ||
        *(const unsigned __far *)MK_FP(0x97FF, 3) != 0x0400) {
        if (spare)
            _dos_freemem(spare);
        return 0;
    }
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
