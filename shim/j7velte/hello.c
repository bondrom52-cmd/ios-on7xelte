/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 5.
 *
 * v4 proved the panel receives exactly one frame after S-Boot hands over and
 * never refreshes again: content drawn after ~10 ms of work is lost. So this
 * revision never clears the screen (that alone consumes the whole window) and
 * paints every line immediately, with a black box behind it.
 *
 * After a long CPU-only delay, it tries three DECON/DSIM "restart scanout"
 * kicks, each followed by a bright band. If any band shows up, that kick
 * revived the display and later revisions can keep a live console.
 */
#include <stdint.h>

void a5_display_text(unsigned row, const char *s);

#define FB_BASE 0x67000000UL
#define FB_W 720U
#define FB_H 1280U

#define DECON 0x14830000UL
#define DSIM  0x14800000UL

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

/* Black box behind the row, then the glyphs: no full-screen clear needed. */
static void box_line(unsigned row, const char *text)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    unsigned top = 24 + row * 32;
    for (unsigned y = top - 2; y < top + 25; ++y)
        for (unsigned x = 0; x < FB_W; ++x)
            fb[y * FB_W + x] = 0xff000000U;
    a5_display_text(row, text);
}

static void line(unsigned row, const char *label, uint64_t value)
{
    char b[48];
    char *p = cat(b, label);
    hex64(p, value);
    box_line(row, b);
}

static void line_s(unsigned row, const char *label, const char *text)
{
    char b[48];
    char *p = cat(b, label);
    cat(p, text);
    box_line(row, b);
}

static void delay_loops(unsigned loops)
{
    volatile unsigned i;
    for (i = 0; i < loops; ++i)
        __asm__ volatile("nop");
}

static void band(unsigned y, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    for (unsigned r = y; r < y + 40 && r < FB_H; ++r)
        for (unsigned x = 0; x < FB_W; ++x)
            fb[r * FB_W + x] = colour;
}

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }
static void wr(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; __asm__ volatile("dsb sy" ::: "memory"); }

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2], el = status[3];
    uint64_t sctlr = status[4], mpidr = status[5];
    uint64_t v;

    /* Snapshot content, drawn with as little latency as possible. */
    line(0, "J7VELTE v5 ", adr);
    line(1, "FDT ", fdt);
    line(2, "EL ", el >> 2);
    line(3, "SCTLR ", sctlr);
    line(4, "MPIDR ", mpidr);
    __asm__ volatile("mrs %0, id_aa64mmfr0_el1" : "=r"(v)); line(5, "MMFR0 ", v);
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));       line(6, "CNTFRQ ", v);
    line(7, "VIDCON0 ", rd(DECON + 0x0000));
    line(8, "TRIGCON ", rd(DECON + 0x06b0));
    line(9, "FBSTART ", rd(DECON + 0x0880));
    line(10, "DSIMST ", rd(DSIM + 0x0004));
    line(11, "DISPPWR ", rd(0x10484024));

    /* Let the single frame leave DSIM before touching any display register. */
    delay_loops(400000000U);

    /* Kick 1: shadow update. */
    wr(DECON + 0x0710, 1);
    wr(DECON + 0x0710, 0);
    band(520, 0xff20b020U);
    line_s(12, "KICK1 ", "UPD");
    delay_loops(60000000U);

    /* Kick 2: software trigger. */
    wr(DECON + 0x06b0, rd(DECON + 0x06b0) | (1U << 4));
    band(600, 0xff2020b0U);
    line_s(13, "KICK2 ", "TRIG");
    delay_loops(60000000U);

    /* Kick 3: DECON output enable plus shadow reload. */
    wr(DECON + 0x0880, FB_BASE);
    wr(DECON + 0x0030, rd(DECON + 0x0030) | (1U << 8));
    wr(DECON + 0x0710, 1);
    wr(DECON + 0x0030, rd(DECON + 0x0030) & ~(1U << 8));
    wr(DECON + 0x0000, rd(DECON + 0x0000) | 0x3U);
    band(680, 0xffb02020U);
    line_s(14, "KICK3 ", "FBSTART");
    delay_loops(60000000U);

    line_s(15, "ENDED", "");
    for (;;) __asm__ volatile("wfe");
}
