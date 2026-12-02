#include <i86.h>
#include "gfx.h"
#include "mouse.h"

static int present;
/* How deep the hide calls are: the pointer shows at 0. Counted here, not left to the driver,
 * so that mouse_hide_in (function 10h, undone by function 1) can nest with mouse_hide. */
static int hidden;
/* A wheel, through CuteMouse's wheel API: function 3 then gives in BH how far it's turned
 * since the last call, which mouse_wheel collects. */
static int wheel_api;
static int wheel_moved;

/* Function 3: the position, the buttons, and (with the wheel API) the wheel's turn. */
static void read_state(union REGS *r)
{
    r->x.ax = 3;
    int86(0x33, r, r);
    if (wheel_api)
        wheel_moved += (signed char)r->h.bh;
}

/* The arrow, every other row: in a 200-line mode each pixel is 2.4 times taller than it is
 * wide on a 4:3 screen, so a full-height arrow would look stretched. x is black, o white. */
static const char *const ARROW[] = {
    "x...........",
    "xox.........",
    "xooox.......",
    "xooooox.....",
    "xooooooox...",
    "xooooooooox.",
    "xoooxoox....",
    "xox..xoox...",
    "x.....xoox..",
    ".......xx...",
};
#define ARROW_ROWS (sizeof ARROW / sizeof ARROW[0])

/* INT 33h function 9 takes 16 rows of screen mask (AND) then 16 of cursor mask (XOR). */
static uint16_t shape[32];

/* DOS drivers don't all know mode 0Ah's banked planes. Keep their cursor
 * hidden and use INT 33h only for input; draw and restore the arrow here. */
static int soft, drawn, cx, cy, cw, ch;
static uint8_t beneath[8 * ARROW_ROWS];

static void soft_erase(void)
{
    if (drawn)
        gfx_driver()->restore(cx, cy, cw, ch, beneath);
    drawn = 0;
}

static void soft_track(int x, int y)
{
    int r;
    uint16_t clip;

    if (drawn && x == cx && y == cy)
        return;
    soft_erase();
    cx = x;
    cy = y;
    cw = SCREEN_W - x < 12 ? SCREEN_W - x : 12;
    ch = SCREEN_H - y < (int)ARROW_ROWS ? SCREEN_H - y : (int)ARROW_ROWS;
    clip = (uint16_t)(0xFFFFu << (16 - cw));
    gfx_driver()->save(x, y, cw, ch, beneath);
    for (r = 0; r < ch; r++) {
        gfx_driver()->span(x, y + r, (uint16_t)(~shape[r] & ~shape[16 + r] & clip), cw, 0);
        gfx_driver()->span(x, y + r, (uint16_t)(shape[16 + r] & clip), cw, 15);
    }
    drawn = 1;
}

static int bound(unsigned v, unsigned limit)
{
    return v < limit ? (int)v : (int)limit - 1;
}


static void build_shape(void)
{
    unsigned r;
    int q;
    uint16_t bit;

    for (r = 0; r < 16; r++) {
        shape[r] = 0xFFFF;
        shape[16 + r] = 0x0000;
        if (r >= ARROW_ROWS)
            continue;
        for (q = 0; ARROW[r][q]; q++) {
            bit = (uint16_t)(0x8000u >> q);
            if (ARROW[r][q] == '.')
                continue;
            shape[r] &= (uint16_t)~bit;
            if (ARROW[r][q] == 'o')
                shape[16 + r] |= bit;
        }
    }
}

int mouse_init(void)
{
    union REGS r;
    struct SREGS s;
    void __far *vec = *(void __far *__far *)MK_FP(0, 0x33 * 4);
    void __far *fp;

    present = 0;
    soft = gfx_driver() == &drv_tandy || gfx_driver() == &drv_tandy16 || gfx_driver() == &drv_tandy2 ||
           gfx_driver() == &drv_pcjr;
    drawn = 0;
    if (vec == 0) /* no driver: INT 33h would jump to 0000:0000 on DOS 2 */
        return 0;
    r.x.ax = 0;
    int86(0x33, &r, &r);
    if (r.x.ax != 0xFFFF)
        return 0;
    present = 1;
    hidden = 1; /* a reset hides the pointer: the first mouse_show shows it */

    /* Function 11h turns the wheel API on, if the driver has one (CuteMouse 2 does): it
     * answers "WM" (574Dh), with bit 0 of CX set if there's a wheel. A reset turns it off. */
    r.x.ax = 0x11;
    r.x.cx = 0;
    int86(0x33, &r, &r);
    wheel_api = r.x.ax == 0x574D && (r.x.cx & 1);
    wheel_moved = 0;

    r.x.ax = 7;
    r.x.cx = 0;
    r.x.dx = SCREEN_MAX_W - 1; /* INT 33h uses 640 units even in 320-pixel modes. */
    int86(0x33, &r, &r);
    r.x.ax = 8;
    r.x.cx = 0;
    r.x.dx = SCREEN_H - 1;
    int86(0x33, &r, &r);

    build_shape();
    if (!soft) {
        fp = shape;
        segread(&s);
        r.x.ax = 9;
        r.x.bx = 0; /* hot spot: the tip */
        r.x.cx = 0;
        s.es = FP_SEG(fp);
        r.x.dx = FP_OFF(fp);
        int86x(0x33, &r, &r, &s);
    }

    r.x.ax = 4; /* start in the middle */
    r.x.cx = SCREEN_MAX_W / 2;
    r.x.dx = SCREEN_H / 2;
    int86(0x33, &r, &r);
    return 1;
}

void mouse_shutdown(void)
{
    union REGS r;

    if (!present)
        return;
    soft_erase();
    r.x.ax = 0;
    int86(0x33, &r, &r);
    present = 0;
    wheel_api = 0;
}

int mouse_present(void)
{
    return present;
}

void mouse_show(void)
{
    union REGS r;

    if (!present || hidden == 0 || --hidden > 0)
        return;
    if (soft) {
        read_state(&r);
        soft_track(bound(r.x.cx / (SCREEN_MAX_W / SCREEN_W), SCREEN_W), bound(r.x.dx, SCREEN_H));
        return;
    }
    r.x.ax = 1; /* show; it also ends a function 10h region */
    int86(0x33, &r, &r);
}

void mouse_hide(void)
{
    union REGS r;

    if (!present || hidden++ > 0)
        return;
    if (soft) {
        soft_erase();
        return;
    }
    r.x.ax = 2;
    int86(0x33, &r, &r);
}

void mouse_hide_in(const Rect *a)
{
    union REGS r;

    if (!present)
        return;
    if (gfx_driver()->uses_registers) { /* the EGA: hidden everywhere (see gfx.h) */
        mouse_hide();
        return;
    }
    if (hidden++ > 0)
        return;
    /* The pointer reaches 16 pixels right of and below its tip. If it's over the area now,
     * it's hidden now: some drivers (DOSBox-X's) only look at function 10h's area when the
     * pointer next moves. */
    read_state(&r);
    if ((int)r.x.cx < a->x + a->w && (int)r.x.cx + 16 > a->x && (int)r.x.dx < a->y + a->h && (int)r.x.dx + 16 > a->y) {
        r.x.ax = 2;
        int86(0x33, &r, &r);
        return;
    }
    /* Else function 10h: hidden only if it moves over the area while it's drawn, so it doesn't
     * blink when the drawing is elsewhere. The area grows by the pointer's size up and left. */
    r.x.ax = 0x10;
    r.x.cx = (unsigned)(a->x > 16 ? a->x - 16 : 0);
    r.x.dx = (unsigned)(a->y > 16 ? a->y - 16 : 0);
    r.x.si = (unsigned)(a->x + a->w - 1);
    r.x.di = (unsigned)(a->y + a->h - 1);
    int86(0x33, &r, &r);
}

void mouse_read(int *x, int *y, int *buttons)
{
    union REGS r;

    if (!present) {
        *x = *y = *buttons = 0;
        return;
    }
    read_state(&r);
    *x = (int)r.x.cx;
    *y = (int)r.x.dx;
    *buttons = r.h.bl; /* BH is the wheel's */
    if (soft) {
        *x = bound(r.x.cx / (SCREEN_MAX_W / SCREEN_W), SCREEN_W);
        *y = bound(r.x.dx, SCREEN_H);
        if (hidden == 0)
            soft_track(*x, *y);
    }
}

int mouse_has_wheel(void)
{
    return wheel_api;
}

int mouse_wheel(void)
{
    int n = wheel_moved;

    wheel_moved = 0;
    return n;
}
