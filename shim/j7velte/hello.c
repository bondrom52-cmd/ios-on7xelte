/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 14.
 *
 * v13 settled the display question: five colour bands painted at t = 0, 0.5,
 * 1, 2 s and after a DECON re-arm all appeared, with the S-Boot splash intact
 * below them.  The panel keeps scanning out for seconds and accepts our
 * stores; the earlier "display dies after a few milliseconds" reports were
 * caused by the fills themselves.  With the MMU off every pixel is an uncached
 * 4-byte AXI write, so a 1.5 MB fill is ~400k transactions competing with
 * DECON's read stream and it underruns.  The same bytes in 46 KB bursts are
 * harmless.
 *
 * v14 therefore tests what the console actually has to do from now on: draw
 * legible text, keep updating over five seconds, and read a register dump that
 * is taken at hand-off and printed at leisure.
 *
 *   row 0   "J7VELTE V14 CONSOLE"
 *   row 1   "0123456789 ABCDEFXYZ"   glyph-table check
 *   row 4   "T 0.0S TICK 00"         rewritten every 500 ms, ten times
 *   row 6   "TEN TICKS OK 5S"        only if the loop finished
 *   rows 8+ DSIM/DECON values read at hand-off
 *   plus an 8-row white bar that moves down one step per tick, so the trail
 *   of bars is a permanent record of frames that really reached the panel.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define DECON     0x14830000UL
#define DSIM      0x14800000UL

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }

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

static void wait_ms(uint32_t frq, uint32_t ms)
{
    uint64_t start = cntpct();
    uint64_t ticks = (uint64_t)frq * ms / 1000U;
    while (cntpct() - start < ticks)
        __asm__ volatile("yield");
    __asm__ volatile("" ::: "memory");
}

static void bar(unsigned y0)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    for (unsigned y = y0; y < y0 + 8; ++y) {
        volatile uint32_t *p = fb + y * FB_WIDTH;
        for (unsigned x = 24; x < 696; ++x)
            p[x] = 0xffffffffU;
    }
    __asm__ volatile("dsb sy" : : : "memory");
}

static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

static char *hex32(char *p, uint32_t v)
{
    static const char d[] = "0123456789ABCDEF";
    *p++ = '0'; *p++ = 'X';
    for (int i = 7; i >= 0; --i) *p++ = d[(v >> (i * 4)) & 0xf];
    *p = 0;
    return p;
}

static char *digits(char *p, unsigned v, unsigned width)
{
    for (unsigned i = width; i; --i) {
        p[i - 1] = (char)('0' + v % 10);
        v /= 10;
    }
    p[width] = 0;
    return p + width;
}

void a5_hello(volatile uint64_t *status)
{
    (void)status;
    const uint32_t frq = cntfrq() ? cntfrq() : 1000000U;

    /* Taken before anything is drawn: this is the state S-Boot handed over. */
    static const struct { const char *name; uintptr_t addr; } regs[] = {
        { "CLKCTRL ", DSIM + 0x10 },
        { "DPHY    ", DSIM + 0x08 },
        { "CONFIG  ", DSIM + 0x30 },
        { "RESOL   ", DSIM + 0x20 },
        { "VPORCH  ", DSIM + 0x24 },
        { "VIDCON0 ", DECON + 0x0000 },
    };
    const unsigned n = sizeof(regs) / sizeof(regs[0]);
    uint32_t val[6];
    for (unsigned i = 0; i < n; ++i) {
        val[i] = rd(regs[i].addr);
        __asm__ volatile("" ::: "memory");
    }

    a5_display_text(0, "J7VELTE V14 CONSOLE");
    a5_display_text(1, "0123456789 ABCDEFXYZ");
    a5_display_text(2, "HEARTBEAT:");
    __asm__ volatile("" ::: "memory");

    char b[40];
    for (unsigned i = 0; i < 10; ++i) {
        wait_ms(frq, 500);
        char *p = cat(b, "T ");
        p = digits(p, i / 2, 1);
        *p++ = '.';
        p = digits(p, (i % 2) * 5, 1);
        p = cat(p, "S TICK ");
        digits(p, i, 2);
        a5_display_text(4, b);
        bar(480 + i * 40);
        __asm__ volatile("" ::: "memory");
    }

    a5_display_text(6, "TEN TICKS OK 5S");
    __asm__ volatile("" ::: "memory");

    for (unsigned i = 0; i < n; ++i) {
        char *p = cat(b, regs[i].name);
        hex32(p, val[i]);
        a5_display_text(8 + i, b);
        __asm__ volatile("" ::: "memory");
    }

    for (;;) __asm__ volatile("wfe");
}
