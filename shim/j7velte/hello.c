/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 12.
 *
 * Measured, across six revisions: the panel accepts writes for roughly as long
 * as it takes to push 1-4 MB, then stops for good.
 *   v9  : 3.6 MB fill + 2 text rows visible
 *   v10 : 1.5 MB fill + 1 text row visible
 *   v11 : 1.7 MB fill + 2 text rows visible
 * The text itself is never the problem - 20 rows cost about 100 KB, i.e. a
 * fiftieth of the background fill that was eating the budget.
 *
 * v12 therefore draws no background at all: white text straight onto the
 * black upper part of S-Boot's splash, 21 rows, ~100 KB of stores.  This is
 * the first revision that should be able to show the whole register set,
 * including DPHY_STATUS (whether the lanes are in ULPS) and CLKCTRL (whether
 * the HS clock is still requested) - the two values that decide whether the
 * DSI link has to be restarted.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define DECON     0x14830000UL
#define DSIM      0x14800000UL
#define DISP_PMU  0x10484020UL
#define DISP_CMU  0x148D0000UL
#define MIF_CMU   0x10460000UL

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }

static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

static char *hex32(char *p, uint32_t v)
{
    static const char d[] = "0123456789ABCDEF";
    *p++ = '0'; *p++ = 'X';
    for (int i = 7; i >= 0; --i) *p++ = d[(v >> (i * 4)) & 0xf];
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
        { "PMUCFG  ", DISP_PMU + 0x00 },
        { "PMUSTA  ", DISP_PMU + 0x04 },
        { "CMUDSP  ", DISP_CMU + 0x081c },
        { "CMUMIF  ", MIF_CMU + 0x0874 },
    };
    const unsigned n = sizeof(regs) / sizeof(regs[0]);
    uint32_t val[24];
    char b[48];

    a5_display_text(0, "J7VELTE V12 STATE");
    __asm__ volatile("" ::: "memory");

    for (unsigned i = 0; i < n; ++i) {
        val[i] = rd(regs[i].addr);
        __asm__ volatile("" ::: "memory");
    }
    __asm__ volatile("" ::: "memory");

    for (unsigned i = 0; i < n; ++i) {
        char *p = cat(b, regs[i].name);
        hex32(p, val[i]);
        a5_display_text(i + 1, b);
    }

    for (;;) __asm__ volatile("wfe");
}
