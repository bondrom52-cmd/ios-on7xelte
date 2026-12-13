/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 9.
 *
 * v8 proved the important thing: after S-Boot hand-off the DECON is stopped
 * with one frame still in flight, and the 7870 kernel's own takeover step
 * revives it.  v8 showed text, the green bar, and both "kick" bars (cyan after
 * VIDCON0 = ENVID|ENVID_F + DECON_UPDATE, magenta after VCLKCON0 free-run).
 *
 * v9 asks the only question v8 could not answer: is the scanout merely
 * showing a snapshot frozen at kick time, or is it live?  A counter taken from
 * CNTPCT_EL0 is redrawn forever.  If the photo shows a number larger than the
 * time it took to take the photo, the panel is refreshing continuously.
 *
 * Once three seconds have elapsed, the same loop also reads the DECON/DSIM
 * registers and prints them.  Reads are done only after the counter is proven
 * on screen, so a bus hang there still leaves readable evidence (the counter
 * stops).  No read happens before the first frame is drawn.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define FB_HEIGHT 1280U
#define DECON     0x14830000UL
#define DSIM      0x14800000UL

#define VIDCON0      0x0000U
#define VIDOUTCON0   0x0004U
#define VCLKCON0     0x0010U
#define SHADOWCON    0x0030U
#define VIDINTCON0   0x0500U
#define VIDTCON4     0x0620U
#define TRIGCON      0x06b0U
#define DECON_UPDATE 0x0710U
#define VIDW_ADD0    0x0880U

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }

static void wr(uintptr_t a, uint32_t v)
{
    *(volatile uint32_t *)a = v;
    __asm__ volatile("dsb sy" : : : "memory");
}

static uint64_t cntpct(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(v));
    return v;
}

static uint32_t cntfrq(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return (uint32_t)v;
}

/* The exact sequence v8 used, kept verbatim because v8 was the first success. */
static void kick(void)
{
    wr(DECON + VIDCON0, 0x3U);             /* ENVID | ENVID_F */
    wr(DECON + DECON_UPDATE, 1U);
    wr(DECON + VCLKCON0, 0x101U);          /* VLCKFREE | CLKVALUP, CLKVAL 0 */
    wr(DECON + VIDCON0, 0x3U);
    wr(DECON + DECON_UPDATE, 1U);
}

static void block(unsigned y0, unsigned y1, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    if (y1 > FB_HEIGHT) y1 = FB_HEIGHT;
    for (unsigned y = y0; y < y1; ++y) {
        volatile uint32_t *p = fb + y * FB_WIDTH;
        for (unsigned x = 0; x < FB_WIDTH; ++x) p[x] = colour;
    }
}

/* One text row on a black band, so values are readable over any leftovers. */
static void row_text(unsigned row, const char *s)
{
    unsigned top = 24 + row * 32;
    block(top - 6, top + 26, 0xff000000U);
    a5_display_text(row, s);
}

static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

static char *dec(char *p, uint64_t v)
{
    char tmp[21];
    int n = 0;
    if (!v) tmp[n++] = '0';
    while (v) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}

static char *hex32(char *p, uint32_t v)
{
    static const char d[] = "0123456789ABCDEF";
    *p++ = '0'; *p++ = 'X';
    for (int i = 7; i >= 0; --i) *p++ = d[(v >> (i * 4)) & 0xf];
    *p = 0;
    return p;
}

void a5_hello(volatile uint64_t *status)
{
    (void)status;

    /* Frame first: none of this needs a register read. */
    kick();
    block(0, FB_HEIGHT, 0xff101010U);           /* dark grey = "we own it" */
    row_text(0, "J7VELTE V9 LIVE CONSOLE");
    row_text(1, "SEC 0");

    uint32_t frq = cntfrq();
    int dumped = 0;
    uint64_t shown = ~0ULL;

    for (;;) {
        uint64_t sec = frq ? cntpct() / frq : 0;

        if (sec != shown) {
            char b[40];
            char *p = cat(b, "SEC ");
            dec(p, sec);
            row_text(1, b);
            shown = sec;

            /* Animated bar: 100 px per second, wrapping, proves redraws. */
            block(200, 900, 0xff101010U);
            block(200, 200 + (unsigned)((sec * 100) % 700), 0xff20c020U);
        }

        if (!dumped && sec >= 3) {
            char b[40];
            dumped = 1;
            row_text(3, "DECON READS AFTER 3 S");
            char *p;
            p = cat(b, "VIDCON0 ");    hex32(p, rd(DECON + VIDCON0));    row_text(4, b);
            p = cat(b, "VIDOUTCON0 "); hex32(p, rd(DECON + VIDOUTCON0)); row_text(5, b);
            p = cat(b, "SHADOWCON ");  hex32(p, rd(DECON + SHADOWCON));  row_text(6, b);
            p = cat(b, "VIDINTCON0 "); hex32(p, rd(DECON + VIDINTCON0)); row_text(7, b);
            p = cat(b, "SIZE ");       hex32(p, rd(DECON + VIDTCON4));   row_text(8, b);
            p = cat(b, "TRIGCON ");    hex32(p, rd(DECON + TRIGCON));    row_text(9, b);
            p = cat(b, "FBSTART ");    hex32(p, rd(DECON + VIDW_ADD0));  row_text(10, b);
            p = cat(b, "DSIM STATUS ");hex32(p, rd(DSIM + 0x04));        row_text(11, b);
            p = cat(b, "DSIM CONFIG ");hex32(p, rd(DSIM + 0x18));        row_text(12, b);
            p = cat(b, "DSIM SIZE ");  hex32(p, rd(DSIM + 0x20));        row_text(13, b);
            row_text(14, "IF YOU SEE THIS IT IS LIVE");
        }
    }
}
