/*
 * The Challenger 1P's clock, start-up and way back to CONFIG. Every clock
 * here is the card's TICK, an 8-bit count of milliseconds, folded into 16
 * bits whenever anything looks: osi_poll, which the key waits, the pipe's
 * byte wait and the floppy reader all call. It has to be looked at every
 * quarter of a second or a lap is lost. (After Gmail's src/osic1p.)
 */
#include <fujinet-fuji.h>
#include "ft.h"
#include "osi.h"

#define INFO_LEN    6
#define INFO_WAIT   300         /* ms for each byte of the card's INFO */
#define SCAN_MS     8

uint8_t  osi_color;
uint16_t osi_ms;
uint8_t  osi_tick_last;
uint16_t osi_ms_pending;
static uint16_t scan_at;

extern uint8_t _LOWBSS_RUN__[], _LOWBSS_SIZE__[];
void stack_low(void);

/* a 630 board's color memory keeps 4 bits; with none, nothing is there */
static uint8_t has_630(void)
{
    uint8_t low;

    OSI_CRAM[0] = 0x05;
    low = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = 0x0A;
    return low == 0x05 && (OSI_CRAM[0] & 0x0F) == 0x0A;
}

/* CONFIG's screen setting, the last of the card's INFO; 0 with no answer */
static uint8_t card_prefs(void)
{
    static uint8_t info[INFO_LEN];
    uint8_t idx, last;
    uint16_t waited;

    PIPE_CONTROL = CTL_FLUSH;
    PIPE_CONTROL = CTL_INFO;
    for (idx = 0; idx < INFO_LEN; ++idx) {
        for (waited = 0; !(PIPE_STATUS & ST_AVAIL); ) {
            last = PIPE_TICK;
            while (PIPE_TICK == last && !(PIPE_STATUS & ST_AVAIL))
                ;
            if (++waited > INFO_WAIT)
                return 0;
        }
        info[idx] = PIPE_GETC;
    }
    return info[0] == 'C' && info[1] == '1' ? info[5] : 0;
}

void sys_init(void)
{
    stack_low();
    memset(_LOWBSS_RUN__, 0, (uint16_t) _LOWBSS_SIZE__);    /* (cc65 clears only BSS) */
    osi_color = (card_prefs() & PREF_COLOR) && has_630();
    TONE_CONTROL = 0;
    OSI_VCTRL = VCTRL_LAYOUT | (osi_color ? VCTRL_CLR : 0);
    memset(OSI_VRAM, ' ', 0x400);
    if (osi_color)
        memset(OSI_CRAM, C_PLAIN, 0x400);
    PIPE_CONTROL = CTL_FLUSH;
    osi_tick_last = PIPE_TICK;
}

void osi_poll(void)
{
    uint8_t now = PIPE_TICK;

    osi_ms_pending += (uint8_t) (now - osi_tick_last);
    osi_tick_last = now;
    if (!osi_ms_pending)
        return;
    osi_ms += osi_ms_pending;
    osi_ms_pending = 0;
    if ((uint16_t) (osi_ms - scan_at) >= SCAN_MS) {
        scan_at = osi_ms;
        kb_service();
    }
}

/* back to CONFIG: the card boots it at the ROM's next D; the ROM's reset
   asks D/C/W/M */
void sys_exit(void)
{
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    OSI_VCTRL = 0;
    memset(OSI_VRAM, ' ', 0x400);
    __asm__("jmp $FF00");
}
