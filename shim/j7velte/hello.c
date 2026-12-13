/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 10.
 *
 * v9 photo (user-confirmed): "J7VELTE V9 LIVE CONSOLE" and "SEC 0" visible,
 * everything written one second later missing - including the bar that only
 * appears at SEC 1. So the panel stops taking frames a few milliseconds after
 * hand-off, and a DECON VIDCON0 re-arm at t=0 does not bring it back.
 *
 * The remaining candidate is the MIPI DSI master: if S-Boot quits DSIM at
 * hand-off, DECON can be re-armed all day and no pixel leaves the SoC. v10
 * therefore spends the window reading the DSIM state (real 7870 offsets from
 * regs-dsim.h: LINK_STATUS 0x04, DPHY_STATUS 0x08, SWRST 0x0c, CLKCTRL 0x10,
 * ESCMODE 0x1c, RESOL 0x20, VPORCH 0x24, HPORCH 0x28, SYNC 0x2c,
 * CONFIG 0x30, PLLCTRL 0x94, SFR_CTRL 0x48) and then waits two seconds before
 * drawing a white bar. Bar present = the link survived; bar absent = the link
 * is dead and has to be brought up from scratch.
 *
 * Reads happen before any pixel work, and only the top 520 rows are painted,
 * so the dump itself costs well under what v9's full-screen fill already proved
 * fits in the window.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define FB_HEIGHT 1280U
#define DECON     0x14830000UL
#define DSIM      0x14800000UL

#define VIDCON0   0x0000U
#define TRIGCON   0x06b0U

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

static void block(unsigned y0, unsigned y1, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    if (y1 > FB_HEIGHT) y1 = FB_HEIGHT;
    for (unsigned y = y0; y < y1; ++y) {
        volatile uint32_t *p = fb + y * FB_WIDTH;
        for (unsigned x = 0; x < FB_WIDTH; ++x) p[x] = colour;
    }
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

struct item { const char *name; uintptr_t addr; };

void a5_hello(volatile uint64_t *status)
{
    (void)status;

    static const struct item regs[] = {
        { "LINK     ", DSIM + 0x04 },
        { "DPHY     ", DSIM + 0x08 },
        { "SWRST    ", DSIM + 0x0c },
        { "CLKCTRL  ", DSIM + 0x10 },
        { "ESCMODE  ", DSIM + 0x1c },
        { "RESOL    ", DSIM + 0x20 },
        { "VPORCH   ", DSIM + 0x24 },
        { "HPORCH   ", DSIM + 0x28 },
        { "SYNC     ", DSIM + 0x2c },
        { "CONFIG   ", DSIM + 0x30 },
        { "INT      ", DSIM + 0x34 },
        { "PLLCTRL  ", DSIM + 0x94 },
        { "SFRCTRL  ", DSIM + 0x48 },
        { "VIDCON0  ", DECON + VIDCON0 },
        { "TRIGCON  ", DECON + TRIGCON },
    };
    const unsigned n = sizeof(regs) / sizeof(regs[0]);
    uint32_t val[16];
    char b[48];

    /* All reads first: they are cheap and this is the only thing we cannot
     * recover once the panel stops showing new frames. */
    for (unsigned i = 0; i < n; ++i)
        val[i] = rd(regs[i].addr);

    block(0, 520, 0xff101010U);
    a5_display_text(0, "J7VELTE V10 DSIM DUMP");

    for (unsigned i = 0; i < n; ++i) {
        char *p = cat(b, regs[i].name);
        hex32(p, val[i]);
        a5_display_text(i + 1, b);
    }

    {
        char *p = cat(b, "CNTFRQ ");
        dec(p, cntfrq());
        a5_display_text(n + 1, b);
    }
    a5_display_text(n + 2, "BAR BELOW IF LINK ALIVE");

    /* Two seconds of nothing, then a bar nobody can have latched earlier. */
    {
        uint32_t frq = cntfrq();
        uint64_t start = cntpct();
        uint64_t ticks = (uint64_t)(frq ? frq : 1) * 2;
        while (cntpct() - start < ticks)
            __asm__ volatile("yield");
    }
    block(1000, 1100, 0xffffffffU);
    a5_display_text(n + 3, "TWO SECONDS LATER: WHITE BAR");

    for (;;) __asm__ volatile("wfe");
}
