/*
 * Small printf-style formatter for the debug console, so the firmware needs
 * no heap and no newlib printf. Supports %d %u %x %X %s %c %% with optional
 * '0' flag, width and 'l' length modifier, and '-' (left-align) for %s.
 */
#ifndef FMT_H
#define FMT_H

#include <stdarg.h>
#include <stddef.h>

/* Writes at most cap - 1 characters plus a terminating NUL. Returns the
 * number of characters written. */
size_t fmt_vformat(char *buf, size_t cap, const char *fmt, va_list ap);
size_t fmt_format(char *buf, size_t cap, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#endif /* FMT_H */
