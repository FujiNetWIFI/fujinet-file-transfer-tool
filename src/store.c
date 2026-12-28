/*
 * The store: every list of names the program holds (both panes, a tree
 * copy's queue, a picker) lives here as packed records in fixed pages.
 * A few pages stay in memory; the rest go to a swap file on the FujiNet's
 * SD card and come back when asked for. With no swap a list simply ends
 * when the memory pages run out, and sto_add says so.
 *
 * A packed record: length of the whole record, flags, size (4 bytes),
 * date and time (4 bytes, only with REC_DATE), then the name.
 */
#include "ft.h"

#define NONE 0xFF

ft_record rec;
uint16_t sto_count[LST_COUNT];

#ifdef MEM_HEAP                         /* pages found at the start, up to STO_FRAMES */
#include "mem.h"
#define frm_buf mem_frm
#define FRAMES  mem_frms
#define PAGES   mem_pags
#define pag_next  mem_next
#define pag_first mem_first
#define pag_slot  mem_slot
#define pag_frame mem_held
#else
#define FRAMES  STO_FRAMES
#define PAGES   STO_MAXPG
#ifdef BIG_BSS
#pragma bss-name (push, BIG_BSS)
#endif
static uint8_t  frm_buf[STO_FRAMES][STO_PAGE];
#ifdef BIG_BSS
#pragma bss-name (pop)
#endif
#endif
static uint8_t  frm_page[STO_FRAMES];   /* page held, NONE = empty */
static uint8_t  frm_dirty[STO_FRAMES];  /* differs from its swap copy */
static uint8_t  frm_ref[STO_FRAMES];    /* used since the hand passed */
static uint8_t  hand;

#ifndef MEM_HEAP
static uint8_t  pag_next[STO_MAXPG];    /* next page of the list, or free */
static uint16_t pag_first[STO_MAXPG];   /* index of its first record */
static uint8_t  pag_slot[STO_MAXPG];    /* place in the swap file */
static uint8_t  pag_frame[STO_MAXPG];   /* frame holding it */
#endif

static uint8_t  lst_head[LST_COUNT];
static uint8_t  lst_tail[LST_COUNT];
static uint16_t lst_fill[LST_COUNT];    /* bytes used in the tail page */
static uint8_t  lst_near[LST_COUNT];    /* page of the last lookup */

static uint8_t  free_head;
static uint8_t  slot_next;              /* swap slots handed out so far */

void sto_init(void)
{
    uint8_t idx;

    for (idx = 0; idx < FRAMES; ++idx)
        frm_page[idx] = NONE;
    for (idx = 0; idx < PAGES; ++idx) {
        pag_next[idx] = (uint8_t) (idx + 1);
        pag_slot[idx] = NONE;
        pag_frame[idx] = NONE;
    }
    pag_next[PAGES - 1] = NONE;
    free_head = 0;
    slot_next = 0;
    hand = 0;
    for (idx = 0; idx < LST_COUNT; ++idx) {
        lst_head[idx] = lst_tail[idx] = lst_near[idx] = NONE;
        sto_count[idx] = 0;
    }
}

/*
 * Find a frame to reuse: an empty one, or the first the clock hand finds
 * unused since its last pass. A changed page is written to swap first; with
 * no swap it cannot leave, and when none can the answer is NONE.
 */
static uint8_t frame_take(void)
{
    uint8_t idx, tries, pag;

    for (idx = 0; idx < FRAMES; ++idx)
        if (frm_page[idx] == NONE)
            return idx;

    for (tries = 0; tries < 2 * FRAMES; ++tries) {
        idx = hand;
        if (++hand == FRAMES)
            hand = 0;
        if (frm_ref[idx]) {
            frm_ref[idx] = 0;
            continue;
        }
        pag = frm_page[idx];
        if (frm_dirty[idx]) {
            if (!swp_need())
                continue;
            if (pag_slot[pag] == NONE)
                pag_slot[pag] = slot_next;
            if (swp_write(pag_slot[pag], frm_buf[idx]) != FT_OK) {
                if (pag_slot[pag] == slot_next)
                    pag_slot[pag] = NONE;
                continue;
            }
            if (pag_slot[pag] == slot_next)
                ++slot_next;
        }
        pag_frame[pag] = NONE;
        frm_page[idx] = NONE;
        return idx;
    }
    return NONE;
}

/* the memory holding a page, read back from swap if it had left */
static uint8_t *page_ptr(uint8_t pag)
{
    uint8_t idx = pag_frame[pag];

    if (idx == NONE) {
        idx = frame_take();
        if (idx == NONE)
            return 0;
        if (pag_slot[pag] == NONE || swp_read(pag_slot[pag], frm_buf[idx]) != FT_OK)
            return 0;
        frm_page[idx] = pag;
        frm_dirty[idx] = 0;
        pag_frame[pag] = idx;
    }
    frm_ref[idx] = 1;
    return frm_buf[idx];
}

void sto_clear(uint8_t lst)
{
    uint8_t pag = lst_head[lst];
    uint8_t nxt;

    while (pag != NONE) {
        nxt = pag_next[pag];
        if (pag_frame[pag] != NONE) {
            frm_page[pag_frame[pag]] = NONE;
            pag_frame[pag] = NONE;
        }
        pag_next[pag] = free_head;
        free_head = pag;
        pag = nxt;
    }
    lst_head[lst] = lst_tail[lst] = lst_near[lst] = NONE;
    sto_count[lst] = 0;
}

/* start a new tail page for a list */
static uint8_t page_new(uint8_t lst)
{
    uint8_t pag = free_head;
    uint8_t idx;

    if (pag == NONE)
        return FT_E_FULL;
    idx = frame_take();
    if (idx == NONE)
        return FT_E_FULL;
    free_head = pag_next[pag];
    frm_page[idx] = pag;
    frm_dirty[idx] = 1;
    frm_ref[idx] = 1;
    pag_frame[pag] = idx;
    pag_next[pag] = NONE;
    pag_first[pag] = sto_count[lst];
    if (lst_tail[lst] == NONE)
        lst_head[lst] = pag;
    else
        pag_next[lst_tail[lst]] = pag;
    lst_tail[lst] = pag;
    lst_fill[lst] = 0;
    return FT_OK;
}

uint8_t sto_add(uint8_t lst)
{
    uint8_t need = (uint8_t) (6 + rec.len);
    uint8_t *ptr;
    uint8_t err;

    if (rec.flags & REC_DATE)
        need += 4;
    if (lst_tail[lst] == NONE || lst_fill[lst] + need > STO_PAGE) {
        err = page_new(lst);
        if (err != FT_OK)
            return err;
    }
    ptr = page_ptr(lst_tail[lst]);
    if (!ptr)
        return FT_E_FULL;
    frm_dirty[pag_frame[lst_tail[lst]]] = 1;
    ptr += lst_fill[lst];
    lst_fill[lst] += need;
    ptr[0] = need;
    ptr[1] = rec.flags;
    memcpy(ptr + 2, &rec.size, 4);
    ptr += 6;
    if (rec.flags & REC_DATE) {
        memcpy(ptr, &rec.date, 2);
        memcpy(ptr + 2, &rec.time, 2);
        ptr += 4;
    }
    memcpy(ptr, rec.name, rec.len);
    ++sto_count[lst];
    return FT_OK;
}

/* the packed record idx of a list, its page in memory, or 0 */
static uint8_t *find(uint8_t lst, uint16_t idx)
{
    uint8_t pag, nxt;
    uint8_t *ptr;
    uint16_t skip;

    if (idx >= sto_count[lst])
        return 0;
    pag = lst_near[lst];
    if (pag == NONE || idx < pag_first[pag])
        pag = lst_head[lst];
    for (;;) {
        nxt = pag_next[pag];
        if (nxt == NONE || pag_first[nxt] > idx)
            break;
        pag = nxt;
    }
    lst_near[lst] = pag;
    ptr = page_ptr(pag);
    if (!ptr)
        return 0;
    for (skip = idx - pag_first[pag]; skip; --skip)
        ptr += *ptr;
    return ptr;
}

uint8_t sto_get(uint8_t lst, uint16_t idx)
{
    uint8_t *ptr = find(lst, idx);
    uint8_t len;

    if (!ptr)
        return FT_E_GONE;
    len = (uint8_t) (ptr[0] - 6);
    rec.flags = ptr[1];
    memcpy(&rec.size, ptr + 2, 4);
    ptr += 6;
    rec.date = rec.time = 0;
    if (rec.flags & REC_DATE) {
        memcpy(&rec.date, ptr, 2);
        memcpy(&rec.time, ptr + 2, 2);
        ptr += 4;
        len -= 4;
    }
    memcpy(rec.name, ptr, len);
    rec.name[len] = 0;
    rec.len = len;
    return FT_OK;
}

/* put rec's flags and size back; REC_DATE must not change */
uint8_t sto_set(uint8_t lst, uint16_t idx)
{
    uint8_t *ptr = find(lst, idx);

    if (!ptr)
        return FT_E_GONE;
    ptr[1] = rec.flags;
    memcpy(ptr + 2, &rec.size, 4);
    frm_dirty[pag_frame[lst_near[lst]]] = 1;
    return FT_OK;
}
