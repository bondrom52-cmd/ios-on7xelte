/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 8.
 *
 * v5 and v7 read display registers before drawing and both left the phone on
 * the Samsung logo; v4 and v6 never read them and both drew. So this revision
 * performs no read from 0x14830000 / 0x14800000 at all: every register write
 * uses an absolute value.
 *
 * Working model: S-Boot stops the scanout at hand-off (per-frame off), so one
 * last frame is still in flight and we race its DMA read. The 7870 kernel's own
 * takeover step is "VIDCON0 = ENVID|ENVID_F" plus a standalone DECON_UPDATE,
 * which is attempt A here. Attempt B also restores VCLKCON0.VLCKFREE, which the
 * driver sets during decon_reg_configure_lcd so the pixel clock free-runs.
 *
 * Markers: green = our writes won the race, cyan = attempt A revived the
 * scanout, magenta = attempt B revived it.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define FB_HEIGHT 1280U
#define DECON     0x14830000UL

#define VIDCON0      0x0000U
#define VCLKCON0     0x0010U
#define DECON_UPDATE 0x0710U

static void wr(uintptr_t a, uint32_t v)
{
    *(volatile uint32_t *)a = v;
    __asm__ volatile("dsb sy" : : : "memory");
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
    (void)status;

    block(0, FB_HEIGHT, 0xff000000U);      /* the burst that has always worked */
    a5_display_text(0, "V8 NO READS");
    block(300, 340, 0xff20c020U);          /* green: race won */

    /* A: the kernel's takeover step, nothing else. */
    wr(DECON + VIDCON0, 0x3U);             /* ENVID | ENVID_F */
    wr(DECON + DECON_UPDATE, 1U);
    block(420, 480, 0xff20c0c0U);          /* cyan: A worked */

    /* B: also let the pixel clock free-run, as decon_reg_configure_lcd does. */
    wr(DECON + VCLKCON0, 0x101U);          /* VLCKFREE | CLKVALUP, CLKVAL 0 */
    wr(DECON + VIDCON0, 0x3U);
    wr(DECON + DECON_UPDATE, 1U);
    block(560, 620, 0xffc020c0U);          /* magenta: B worked */

    a5_display_text(1, "A CYAN  B MAGENTA");
    for (;;) __asm__ volatile("wfe");
}
