/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up display report. Reuses the on7xelte console, which keeps
 * S-Boot's scanout (ON7_KEEP_SBOOT_SCANOUT) and therefore only writes pixels.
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

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2], el = status[3];
    uint64_t sctlr = status[4], mpidr = status[5];
    int disp = a5_display_console_start(status);

    a5_display_text(0, "J7VELTE LOADER RUNNING");
    line(1, "ADR ", adr);
    line(2, "FDT ", fdt);
    line(3, "EL ", el >> 2);
    line(4, "SCTLR ", sctlr);
    line(5, "MPIDR ", mpidr);
    line(6, "DISP ", (uint64_t)(unsigned)disp);
    if (sctlr & 1)
        line_s(7, "MMU ", "ON");
    else
        line_s(7, "MMU ", "OFF");
    line_s(8, "HALTED", "");
    a5_display_flush();

    /* Solid bar at the bottom so "did anything run" is answerable at a glance. */
    {
        volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)0x67000000UL;
        for (unsigned y = 1180; y < 1240; ++y)
            for (unsigned x = 0; x < 720; ++x)
                fb[y * 720 + x] = 0xff00ffffU;
    }
    a5_display_flush();
}
