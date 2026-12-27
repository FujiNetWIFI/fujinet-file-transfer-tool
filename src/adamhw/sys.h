/* What the Adam's screen and keyboard layer has in assembly and in dcb.c. */
#ifndef SYS_H
#define SYS_H

/* vdp.asm */
extern const uint8_t *grp_text;         /* four letters to draw */
extern uint16_t grp_vram;               /* where their first line goes */
extern uint8_t grp_tint[3];             /* colors of the three bytes they take */
extern uint8_t grp_car;                 /* which of them has the caret, or 0xFF */
void    grp_draw(void);
void    vdp_reg(uint8_t reg, uint8_t val);
void    vdp_fill(uint16_t addr, uint8_t val, uint16_t len);
void    vdp_names(uint16_t addr);       /* 0 to 255, three times over */
void    vdp_stat(void);

/* the system's own: src/eos/sys.c, src/adam_cpm/sys.asm */
void    sys_init(void);
void    sys_exit(void);                 /* does not come back */

/* dcb.c */
uint8_t key_read(void);                 /* a key's code, or 0 */

#endif
