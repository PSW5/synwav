/* SPDX-License-Identifier: GPL-3.0-only */
/* The loader app/air.c starts: fm1-base's update loader (felucca-bsp loader/loader.c, here loader_usb.c), which first installs
 * the firmware waiting in the flash. If that cannot be done, or three starts got nowhere, and the app is whole, the app starts as if nothing had been; if the
 * app is not whole, this is the ordinary update loader and waits for a cable. Built by tests/air_loader.sh, which puts it in the place of loader.c for one build. */
#define ldr_cstart usb_cstart
#define ldr_main usb_main
#include "loader_usb.c"
#undef ldr_cstart
#undef ldr_main
#include "air_core.h"
void ldr_cstart(void)
{
    uint32_t *p;
    ldr_record_clear();                                                     /* (as usb_cstart) */
    FM1_FLASH_ICFG_WRITE(FM1_FLASH_ICFG_READ() & ~0x100u);
    fm1_cpu1_stop();
    for (p = _bss_start; p < _bss_end; p++) *p = 0;
    fm1_wdt_arm(0x0D);
    fm1_time_init();
    ldr_screen_init();
    scr_lines("UPDATING", "DO NOT TURN IT OFF", 0);
    if (air_begin() < 2) { ldr_screen_done(), fm1_delay_ms(400), fm1_core_reset(); }
    for (p = _bss_start; p < _bss_end; p++) *p = 0;                         /* (its screen and its USB from the start) */
    usb_main();
}
