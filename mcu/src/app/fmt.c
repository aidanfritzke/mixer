#include "fmt.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
} out_t;

static void put(out_t *o, char c)
{
    if (o->len + 1u < o->cap) {
        o->buf[o->len++] = c;
    }
}

static void put_number(out_t *o, unsigned long v, unsigned base, bool upper, bool neg,
                       unsigned width, char pad)
{
    char tmp[24];
    unsigned n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
        tmp[n++] = digits[v % base];
        v /= base;
    } while (v != 0u && n < sizeof(tmp));

    unsigned total = n + (neg ? 1u : 0u);
    if (neg && pad == '0') {
        put(o, '-');
    }
    while (total < width) {
        put(o, pad);
        total++;
    }
    if (neg && pad != '0') {
        put(o, '-');
    }
    while (n > 0u) {
        put(o, tmp[--n]);
    }
}

size_t fmt_vformat(char *buf, size_t cap, const char *fmt, va_list ap)
{
    out_t o = { buf, cap, 0u };
    if (cap == 0u) {
        return 0u;
    }
    for (const char *p = fmt; *p != '\0'; p++) {
        if (*p != '%') {
            put(&o, *p);
            continue;
        }
        p++;
        char pad = ' ';
        unsigned width = 0;
        bool is_long = false;
        bool left = false;
        if (*p == '-') {
            left = true;
            p++;
        }
        if (*p == '0') {
            pad = '0';
            p++;
        }
        while (*p >= '0' && *p <= '9') {
            width = width * 10u + (unsigned)(*p - '0');
            p++;
        }
        if (*p == 'l') {
            is_long = true;
            p++;
        }
        switch (*p) {
        case 'd': {
            long v = is_long ? va_arg(ap, long) : (long)va_arg(ap, int);
            bool neg = v < 0;
            unsigned long mag = neg ? (unsigned long)(-(v + 1)) + 1u : (unsigned long)v;
            put_number(&o, mag, 10u, false, neg, width, pad);
            break;
        }
        case 'u':
        case 'x':
        case 'X': {
            unsigned long v = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned);
            unsigned base = (*p == 'u') ? 10u : 16u;
            put_number(&o, v, base, *p == 'X', false, width, pad);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (s == NULL) {
                s = "(null)";
            }
            size_t len = 0;
            while (s[len] != '\0') {
                len++;
            }
            if (!left) {
                for (size_t i = len; i < width; i++) {
                    put(&o, ' ');
                }
            }
            for (size_t i = 0; i < len; i++) {
                put(&o, s[i]);
            }
            if (left) {
                for (size_t i = len; i < width; i++) {
                    put(&o, ' ');
                }
            }
            break;
        }
        case 'c':
            put(&o, (char)va_arg(ap, int));
            break;
        case '%':
            put(&o, '%');
            break;
        case '\0':
            p--; /* trailing '%': stop at the terminator */
            break;
        default:
            put(&o, '%');
            put(&o, *p);
            break;
        }
    }
    o.buf[o.len] = '\0';
    return o.len;
}

size_t fmt_format(char *buf, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    size_t n = fmt_vformat(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}
