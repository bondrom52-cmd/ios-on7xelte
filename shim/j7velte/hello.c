/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 13.
 *
 * Two competing explanations survive the earlier reports:
 *
 *   (a) The display pipeline dies at a fixed time after hand-off.  Then the
 *       number of bytes that appear should be roughly constant, because the
 *       store rate is constant.  v9 showed 3.6 MB, v10 1.5 MB, v11 1.7 MB:
 *       not constant, so probably not this.
 *
 *   (b) The pipeline stays alive but underruns.  Our stores are uncached and
 *       strongly ordered (MMU off => Device-nGnRnE), so every text row is a
 *       stream of individual 4-byte AXI writes competing with DECON's own
 *       read stream.  v12, which drew only text, showed every row refreshed
 *       only along its left edge - the signature of a display FIFO underrun
 *       that recovers at the next line start.
 *
 * v13 does not answer either by drawing a lot.  It paints five small markers
 * in five different colours, each after a known delay, so the photo alone says
 * whether the panel still accepts frames at t = 0.5 s, 1 s and 2 s, and
 * whether a DECON re-arm revives it.  Total traffic is about 300 KB, spread
 * over two seconds, i.e. never a burst.
 *
 * Marker colours and times:
 *   row 0  red      immediately          "V13 A T0"
 *   row 2  green    after 0.5 s          "V13 B T0.5"
 *   row 4  blue     after 1.0 s          "V13 C T1"
 *   row 6  yellow   after 2.0 s          "V13 D T2"
 *   row 8  magenta  after DECON re-arm   "V13 E KICK"
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE   0x67000000UL
#define FB_WIDTH  720U
#define DECON     0x14830000UL

#define VIDCON0   0x0000U
#define VCLKCON0  0x0010U
#define UPDATE    0x0710U

static void wr(uintptr_t a, uint32_t v)
{
    *(volatile uint32_t *)a = v;
    __asm__ volatile("dsb sy" : : : "memory");
}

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

/* 16 rows of solid colour: 16 * 720 * 4 = 46 KB, one line-buffer's worth. */
static void band(unsigned y0, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    for (unsigned y = y0; y < y0 + 16; ++y) {
        volatile uint32_t *p = fb + y * FB_WIDTH;
        for (unsigned x = 0; x < FB_WIDTH; ++x)
            p[x] = colour;
    }
    __asm__ volatile("dsb sy" : : : "memory");
}

static void wait_ms(uint32_t frq, uint32_t ms)
{
    uint64_t start = cntpct();
    uint64_t ticks = (uint64_t)frq * ms / 1000U;
    while (cntpct() - start < ticks)
        __asm__ volatile("yield");
    __asm__ volatile("" ::: "memory");
}

void a5_hello(volatile uint64_t *status)
{
    (void)status;
    const uint32_t frq = cntfrq() ? cntfrq() : 1000000U;

    band(0, 0xffff0000U);            /* red */
    a5_display_text(0, "V13 A T0");
    __asm__ volatile("" ::: "memory");

    wait_ms(frq, 500);
    band(64, 0xff00ff00U);           /* green */
    a5_display_text(2, "V13 B T0.5");
    __asm__ volatile("" ::: "memory");

    wait_ms(frq, 500);
    band(128, 0xff0000ffU);          /* blue */
    a5_display_text(4, "V13 C T1");
    __asm__ volatile("" ::: "memory");

    wait_ms(frq, 1000);
    band(192, 0xffffff00U);          /* yellow */
    a5_display_text(6, "V13 D T2");
    __asm__ volatile("" ::: "memory");

    /* The kernel's own takeover on a bootloader-owned scanout, then one more
     * marker: if magenta appears, re-arming ENVID revives the pipeline and
     * the fix is DECON state, not timing. */
    wr(DECON + VIDCON0, 0x3U);
    wr(DECON + UPDATE, 0x1U);
    wr(DECON + VCLKCON0, 0x101U);
    wr(DECON + VIDCON0, 0x3U);
    wr(DECON + UPDATE, 0x1U);
    (void)rd(DECON + VIDCON0);

    wait_ms(frq, 100);
    band(256, 0xffff00ffU);          /* magenta */
    a5_display_text(8, "V13 E KICK");
    __asm__ volatile("" ::: "memory");

    for (;;) __asm__ volatile("wfe");
}
