/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* libc functions the decoder uses, for the freestanding WebAssembly build. */
#ifndef WEB_STRING_H
#define WEB_STRING_H

#include <stddef.h>

void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int   memcmp(const void *a, const void *b, size_t n);
int   strcmp(const char *a, const char *b);

#endif /* WEB_STRING_H */
