/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Memory functions. Sizes are in bytes and have to be even, because the DSP only has words. */

#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void* memcpy(void* to, const void* from, size_t size);
void* memmove(void* to, const void* from, size_t size);
void* memset(void* to, int byte, size_t size);

#ifdef __cplusplus
}
#endif
