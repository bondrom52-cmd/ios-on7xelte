/* SPDX-License-Identifier: GPL-2.0-only
 * j7velte bring-up report, revision 4: decide between "panel froze" and
 * "CPU hung".
 *
 * The delay is a plain volatile counter loop and cannot block, so the CPU
 * certainly reaches the second draw. If the panel still shows the first text,
 * the scanout stopped; if it shows the second, the panel is live and the
 * earlier reports really did hang.
 */
#include <stdint.h>
#include "display_console.h"

void a5_display_text(unsigned row, const char *s);
void a5_display_flush(void);

#define FB_W 720U
#define FB_H 1280U

static void fill(uint32_t colour, unsigned y0, unsigned y1)
{
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)0x67000000UL;
    for (unsigned y = y0; y < y1; ++y)
        for (unsigned x = 0; x < FB_W; ++x)
            fb[y * FB_W + x] = colour;
}

static void delay_loops(unsigned loops)
{
    volatile unsigned i;
    for (i = 0; i < loops; ++i)
        __asm__ volatile("nop");
}

void a5_hello(volatile uint64_t *status)
{
    (void)status[2];
    (void)status[3];
    (void)status[4];
    (void)status[5];
    a5_display_console_start(status);

    a5_display_text(0, "FIRST FRAME");
    a5_display_flush();
    delay_loops(400000000U);

    fill(0xff107010U, 300, 500);
    a5_display_text(0, "SECOND FRAME");
    a5_display_text(1, "CPU STILL RUNNING");
    a5_display_flush();

    for (;;) __asm__ volatile("wfe");
}
