/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 7.
 *
 * Facts so far: the panel shows what is in the framebuffer at roughly the
 * moment of hand-off and then stops taking updates (~30 ms window, measured
 * as "console clear + about three text lines"). Nothing after that has ever
 * appeared, with or without register pokes.
 *
 * v7 therefore spends the whole window on a register dump, then immediately
 * (no delay) runs the restart sequence the 7870 kernel itself uses when it
 * takes over a bootloader-owned scanout: VIDCON0 = ENVID|ENVID_F followed by
 * a standalone DECON_UPDATE, waiting for the update bit to self-clear.
 * A magenta block proves whether that sequence revived the scanout.
 *
 * Register offsets are from regs-decon.h / regs-dsim.h of the 7870 kernel
 * (samsungexynos7870/android_kernel_samsung_exynos7870, decon_7870/).
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define FB_HEIGHT 1280U
#define DECON     0x14830000UL
#define DSIM      0x14800000UL
#define DISP_PWR  0x10484020UL

#define VIDCON0      0x0000U
#define VIDOUTCON0   0x0004U
#define SHADOWCON    0x0030U
#define VIDINTCON0   0x0500U
#define VIDTCON4     0x0620U   /* LINEVAL << 16 | HOZVAL */
#define TRIGCON      0x06b0U
#define DECON_UPDATE 0x0710U
#define VIDW_ADD0    0x0880U

static char *hex64(char *p, uint64_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    *p++ = '0';
    *p++ = 'X';
    for (int i = 15; i >= 0; --i)
        *p++ = digits[(v >> (i * 4)) & 0xf];
    *p = 0;
    return p;
}

static char *cat(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    return p;
}

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }
static void wr(uintptr_t a, uint32_t v)
{
    *(volatile uint32_t *)a = v;
    __asm__ volatile("dsb sy" : : : "memory");
}

/* One text row with a black backing box so stale bootloader pixels vanish. */
static void line(unsigned row, const char *label, uint64_t value)
{
    char b[40];
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    unsigned top = 24 + row * 32;
    char *p = cat(b, label);
    hex64(p, value);
    for (unsigned y = top - 2; y < top + 25; ++y)
        for (unsigned x = 0; x < FB_WIDTH; ++x)
            fb[y * FB_WIDTH + x] = 0xff000000U;
    a5_display_text(row, b);
}

static void line_s(unsigned row, const char *text)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    unsigned top = 24 + row * 32;
    for (unsigned y = top - 2; y < top + 25; ++y)
        for (unsigned x = 0; x < FB_WIDTH; ++x)
            fb[y * FB_WIDTH + x] = 0xff000000U;
    a5_display_text(row, text);
}

static void block(unsigned y0, unsigned y1, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    for (unsigned y = y0; y < y1 && y < FB_HEIGHT; ++y)
        for (unsigned x = 0; x < FB_WIDTH; ++x)
            fb[y * FB_WIDTH + x] = colour;
}

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2], el = status[3];

    /* Fill the whole visible window with the dump, fastest thing first. */
    line(0, "V7 DECON STATE ", adr);
    line(1, "FDT ", fdt);
    line(2, "EL ", el >> 2);
    line(3, "VIDCON0 ", rd(DECON + VIDCON0));
    line(4, "VIDOUTCON0 ", rd(DECON + VIDOUTCON0));
    line(5, "SHADOWCON ", rd(DECON + SHADOWCON));
    line(6, "VIDINTCON0 ", rd(DECON + VIDINTCON0));
    line(7, "SIZE ", rd(DECON + VIDTCON4));
    line(8, "TRIGCON ", rd(DECON + TRIGCON));
    line(9, "FBSTART ", rd(DECON + VIDW_ADD0));
    line(10, "DSIM_LINK ", rd(DSIM + 0x04));
    line(11, "DSIM_CONFIG ", rd(DSIM + 0x18));
    line(12, "DSIM_SIZE ", rd(DSIM + 0x20));
    line(13, "DISP_PWR ", rd(DISP_PWR + 4));

    /* Immediately try the kernel's own "take over a running scanout" step. */
    wr(DECON + VIDCON0, rd(DECON + VIDCON0) | 0x3U);
    wr(DECON + DECON_UPDATE, 1);
    for (unsigned i = 0; i < 100000U; ++i)
        if (!(rd(DECON + DECON_UPDATE) & 1U)) break;

    /* Magenta block: visible only if the scanout came back. */
    block(560, 1000, 0xffc020c0U);
    line_s(14, "POST KICK MAGENTA");
    line_s(15, "SAVED");
    line_s(16, "DONE");

    for (;;) __asm__ volatile("wfe");
}
