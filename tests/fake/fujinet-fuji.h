/* The part of fujinet-lib's fuji API the program uses, for host tests. */
#ifndef FAKE_FUJINET_FUJI_H
#define FAKE_FUJINET_FUJI_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef unsigned char HostSlot[32];

bool fuji_get_host_slots(HostSlot *slots, size_t size);

#endif
