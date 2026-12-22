/* SPDX-License-Identifier: GPL-2.0-or-later */

#include <stdint.h>
#include <string.h>

/* The compiler calls memmove for copies that can overlap. */
void *memcpy(void *to, const void *from, size_t size) {
  uint16_t *target = to;
  const uint16_t *source = from;
  for (size_t i = 0; i < size / 2; ++i) {
    target[i] = source[i];
  }

  return to;
}

void *memmove(void *to, const void *from, size_t size) {
  uint16_t *target = to;
  const uint16_t *source = from;
  const size_t words = size / 2;
  if ((intptr_t)to < (intptr_t)from) {
    for (size_t i = 0; i < words; ++i) {
      target[i] = source[i];
    }
  } else {
    for (size_t i = words; i > 0; --i) {
      target[i - 1] = source[i - 1];
    }
  }

  return to;
}

void *memset(void *to, int byte, size_t size) {
  uint16_t *target = to;
  const uint16_t word = (uint16_t)((byte & 0xff) * 0x101);
  for (size_t i = 0; i < size / 2; ++i) {
    target[i] = word;
  }

  return to;
}
