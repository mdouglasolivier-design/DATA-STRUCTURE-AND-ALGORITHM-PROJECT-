/* strbuf.h - tiny growable string buffer shared by both tasks (header only). */
#ifndef STRBUF_H
#define STRBUF_H
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char  *data;
    size_t len, cap;
} StrBuf;

static inline void sb_init(StrBuf *sb) {
    sb->cap = 128;
    sb->len = 0;
    sb->data = (char *)malloc(sb->cap);
    if (!sb->data) { fprintf(stderr, "out of memory\n"); exit(1); }
    sb->data[0] = '\0';
}
static inline void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->cap = 0;
}
static inline void sb_clear(StrBuf *sb) {
    sb->len = 0;
    sb->data[0] = '\0';
}
static inline void sb_printf(StrBuf *sb, const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) { va_end(ap2); return; }
    while (sb->len + (size_t)n + 1 > sb->cap) {
        sb->cap *= 2;
        char *p = (char *)realloc(sb->data, sb->cap);
        if (!p) { fprintf(stderr, "out of memory\n"); exit(1); }
        sb->data = p;
    }
    vsnprintf(sb->data + sb->len, sb->cap - sb->len, fmt, ap2);
    va_end(ap2);
    sb->len += (size_t)n;
}
#endif
