/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 11.
 *
 * The v10 photo shows the top 520 rows filled black with only the title, and
 * the untouched S-Boot splash below them: the fill and one text row landed,
 * the fifteen dump rows did not.  v10 read the registers into a plain array
 * and the compiler sank those loads into the drawing loop, so the first read
 * of DSIM+0x04 happened after 1.5 MB of stores instead of at hand-off.  v9
 * (no peripheral reads at all) also froze within a second.
 *
 * v11 therefore reads - with explicit compiler barriers on both sides - every
 * DSIM, DECON, PMU and clock-gate register that can explain the freeze, then
 * draws them.  S-Boot's splash is deliberately left visible below the report
 * as a reference that the panel is showing the real framebuffer.
 *
 * PMU 0x10484020 is the DISPAUD power-domain configuration and +4 its status:
 * the Exynos autonomous power management can power the display domain down
 * when DECON goes idle, which would explain a fixed, short window and why any
 * register access afterwards hangs the CPU.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define FB_HEIGHT 1280U
#define DECON     0x14830000UL
#define DSIM      0x14800000UL
#define DISP_PMU  0x10484020UL
#define DISP_CMU  0x148D0000UL
#define MIF_CMU   0x10460000UL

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
        { "LINK    ", DSIM + 0x04 },
        { "DPHY    ", DSIM + 0x08 },
        { "SWRST   ", DSIM + 0x0c },
        { "CLKCTRL ", DSIM + 0x10 },
        { "ESCMODE ", DSIM + 0x1c },
        { "RESOL   ", DSIM + 0x20 },
        { "VPORCH  ", DSIM + 0x24 },
        { "HPORCH  ", DSIM + 0x28 },
        { "SYNC    ", DSIM + 0x2c },
        { "CONFIG  ", DSIM + 0x30 },
        { "INTSRC  ", DSIM + 0x34 },
        { "PLLCTRL ", DSIM + 0x94 },
        { "SFRCTRL ", DSIM + 0x48 },
        { "VIDCON0 ", DECON + 0x0000 },
        { "VDOUTC0 ", DECON + 0x0004 },
        { "TRIGCON ", DECON + 0x06b0 },
        { "VIDCON1 ", DECON + 0x0600 },
        { "VIDTCN4 ", DECON + 0x0620 },
        { "SHADOWC ", DECON + 0x0030 },
        { "PMUCFG  ", DISP_PMU + 0x00 },
        { "PMUSTA  ", DISP_PMU + 0x04 },
        { "CMUDSP  ", DISP_CMU + 0x081c },
        { "CMUMIF  ", MIF_CMU + 0x0874 },
    };
    const unsigned n = sizeof(regs) / sizeof(regs[0]);
    uint32_t val[24];
    char b[48];

    /* Title first and tiny: if the reads below are what kills the CPU, the
     * photo will show this one row over the untouched splash instead of a
     * half-filled screen, which distinguishes "reads are fatal" from "the
     * pipeline died while we were drawing". */
    a5_display_text(0, "J7VELTE V11 STATE");
    __asm__ volatile("" ::: "memory");

    /* Reads, in order, pinned before any bulk drawing.  This is the only
     * observation taken while the display pipeline is known to be alive. */
    for (unsigned i = 0; i < n; ++i) {
        val[i] = rd(regs[i].addr);
        __asm__ volatile("" ::: "memory");
    }
    __asm__ volatile("" ::: "memory");

    uint32_t frq = cntfrq();

    block(40, 640, 0xff101010U);
    a5_display_text(0, "J7VELTE V11 STATE");

    for (unsigned i = 0; i < n; ++i) {
        char *p = cat(b, regs[i].name);
        hex32(p, val[i]);
        a5_display_text(i + 1, b);
    }

    {
        char *p = cat(b, "CNTFRQ  ");
        dec(p, frq);
        a5_display_text(n + 1, b);
    }
    a5_display_text(n + 2, "BAR 2S LATER IF ALIVE");

    {
        uint64_t start = cntpct();
        uint64_t ticks = (uint64_t)(frq ? frq : 1) * 2;
        while (cntpct() - start < ticks)
            __asm__ volatile("yield");
    }
    block(1000, 1100, 0xffffffffU);
    a5_display_text(n + 3, "TWO SECONDS PASSED");

    for (;;) __asm__ volatile("wfe");
}
