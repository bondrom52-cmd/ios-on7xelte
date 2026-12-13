/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 3.
 *
 * Separates two explanations for the v2 freeze:
 *   (a) the panel stops refreshing after S-Boot hands over, or
 *   (b) v2 hung reading CNTPCT_EL0 at EL1 (traps when EL2 leaves
 *       CNTHCTL_EL2.EL1PCTEN clear).
 *
 * v3 uses only a plain CPU delay loop, paints a full-screen colour per stage
 * and reads the generic timer last, so whatever stays on the panel names the
 * stage that was reached.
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

#define FB_W 720U
#define FB_H 1280U

static void fill(uint32_t colour)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)0x67000000UL;
    for (unsigned i = 0; i < FB_W * FB_H; ++i)
        fb[i] = colour;
}

static void delay_loops(unsigned loops)
{
    volatile unsigned i;
    for (i = 0; i < loops; ++i)
        __asm__ volatile("nop");
}

void a5_hello(volatile uint64_t *status)
{
    uint64_t adr = status[1], fdt = status[2], el = status[3];
    uint64_t sctlr = status[4], mpidr = status[5];
    int disp = a5_display_console_start(status);

    /* Everything the script knows, in the first few frames. */
    a5_display_text(0, "J7VELTE REPORT v3");
    line(1, "ADR ", adr);
    line(2, "FDT ", fdt);
    line(3, "EL ", el >> 2);
    line(4, "SCTLR ", sctlr);
    line(5, "MPIDR ", mpidr);
    line(6, "DISP ", (uint64_t)(unsigned)disp);
    if (sctlr & 1) line_s(7, "MMU ", "ON"); else line_s(7, "MMU ", "OFF");

    /* Stage A: blue screen, wait ~2 s of pure CPU, then stage B. */
    fill(0xff101040U);
    line_s(8, "STAGE ", "A BLUE");
    a5_display_flush();
    delay_loops(300000000U);

    fill(0xff104010U);
    line_s(8, "STAGE ", "B GREEN");
    a5_display_flush();
    delay_loops(300000000U);

    fill(0xff601010U);
    line_s(8, "STAGE ", "C RED");
    a5_display_flush();

    /* Only now touch the generic timer: a trap here leaves stage C on screen. */
    {
        uint64_t freq;
        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
        line(9, "CNTFRQ ", freq);
        a5_display_flush();
    }
    line_s(10, "HALTED", "");
    a5_display_flush();
}
