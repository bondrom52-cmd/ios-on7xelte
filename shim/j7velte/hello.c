/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 6.
 *
 * v4 proved content renders only when it is drawn behind the console's
 * full-screen clear; v5 (which skipped the clear) rendered nothing at all.
 * So v6 keeps the proven v4 prefix verbatim and only appends the scanout
 * restart attempts, each separated by a long CPU-only delay.
 */
#include <stdint.h>
#include "display_console.h"

void a5_display_text(unsigned row, const char *s);
void a5_display_flush(void);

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

static void line(unsigned row, const char *label, uint64_t value)
{
    char b[48];
    char *p = cat(b, label);
    hex64(p, value);
    a5_display_text(row, b);
}

static void line_s(unsigned row, const char *label, const char *text)
{
    char b[48];
    char *p = cat(b, label);
    cat(p, text);
    a5_display_text(row, b);
}

static void delay_loops(unsigned loops)
{
    volatile unsigned i;
    for (i = 0; i < loops; ++i)
        __asm__ volatile("nop");
}

static uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }
static void wr(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; __asm__ volatile("dsb sy" ::: "memory"); }

/* A wide band is impossible to miss even in a bad photo. */
static void band(unsigned y, uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
    for (unsigned r = y; r < y + 60 && r < FB_H; ++r)
        for (unsigned x = 0; x < FB_W; ++x)
            fb[r * FB_W + x] = colour;
}

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2];
    a5_display_console_start(status);      /* proven: clears and draws */

    a5_display_text(0, "V6 LANDED");
    line(1, "ADR ", adr);
    line(2, "FDT ", fdt);
    a5_display_flush();

    delay_loops(500000000U);

    /* Kick 1: shadow update latch. */
    wr(DECON + 0x0710, 1);
    wr(DECON + 0x0710, 0);
    band(400, 0xff20b020U);
    a5_display_text(3, "KICK1 UPD");
    a5_display_flush();
    delay_loops(200000000U);

    /* Kick 2: software trigger bit. */
    wr(DECON + 0x06b0, rd(DECON + 0x06b0) | (1U << 4));
    band(520, 0xff2020b0U);
    a5_display_text(4, "KICK2 TRIG");
    a5_display_flush();
    delay_loops(200000000U);

    /* Kick 3: rebind the framebuffer and re-enable the output. */
    wr(DECON + 0x0880, FB_BASE);
    wr(DECON + 0x0030, rd(DECON + 0x0030) | (1U << 8));
    wr(DECON + 0x0000, rd(DECON + 0x0000) | 0x3U);
    wr(DECON + 0x0030, rd(DECON + 0x0030) & ~(1U << 8));
    band(640, 0xffb02020U);
    a5_display_text(5, "KICK3 FBSTART");
    a5_display_flush();
    delay_loops(200000000U);

    /* Last chance: if the display is alive, this floods it white. */
    {
        volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_BASE;
        for (unsigned i = 0; i < FB_W * FB_H; ++i)
            fb[i] = 0xffe0e0e0U;
    }
    for (;;) __asm__ volatile("wfe");
}
