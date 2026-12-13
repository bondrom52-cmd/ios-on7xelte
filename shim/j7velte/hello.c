/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up display report. Reuses the on7xelte console, which keeps
 * S-Boot's scanout (ON7_KEEP_SBOOT_SCANOUT) and therefore only writes pixels.
 *
 * Revision 2: rows are drawn with multi-second gaps and the final bar comes
 * last, so the photo tells us whether the panel keeps refreshing after S-Boot
 * hands over (progress appears row by row) or latches a single frame.
 */
#include <stdint.h>
#include "display_console.h"

void a5_display_text(unsigned row, const char *s);
void a5_display_flush(void);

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

/* Wall-clock wait on the generic counter: no interrupts, no timer setup. */
static void spin_ms(uint64_t ms)
{
    uint64_t freq, start, ticks;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
    if (!freq) return;
    ticks = freq * ms / 1000U;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(start));
    for (;;) {
        uint64_t now;
        __asm__ volatile("mrs %0, cntpct_el0" : "=r"(now));
        if (now - start >= ticks) break;
    }
}

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2], el = status[3];
    uint64_t sctlr = status[4], mpidr = status[5];
    int disp = a5_display_console_start(status);
    uint64_t freq;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));

    a5_display_text(0, "J7VELTE LOADER RUNNING");
    line(1, "ADR ", adr);
    line(2, "FDT ", fdt);
    a5_display_flush();
    spin_ms(2000);

    line(3, "EL ", el >> 2);
    a5_display_flush();
    spin_ms(2000);

    line(4, "SCTLR ", sctlr);
    a5_display_flush();
    spin_ms(2000);

    line(5, "MPIDR ", mpidr);
    a5_display_flush();
    spin_ms(2000);

    line(6, "DISP ", (uint64_t)(unsigned)disp);
    a5_display_flush();
    spin_ms(2000);

    line(7, "CNTFRQ ", freq);
    a5_display_flush();
    spin_ms(2000);

    if (sctlr & 1)
        line_s(8, "MMU ", "ON");
    else
        line_s(8, "MMU ", "OFF");
    a5_display_flush();
    spin_ms(2500);

    /* Solid bar at the bottom so "did the last write land" is answerable. */
    {
        volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)0x67000000UL;
        for (unsigned y = 1180; y < 1240; ++y)
            for (unsigned x = 0; x < 720; ++x)
                fb[y * 720 + x] = 0xff00ffffU;
    }
    a5_display_flush();
}
