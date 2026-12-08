#include "stack.h"

/* ---- TokenStack ------------------------------------------------------- */
void ts_init(TokenStack *s) { s->top = -1; }
int  ts_is_empty(const TokenStack *s) { return s->top == -1; }
int  ts_is_full(const TokenStack *s)  { return s->top == STACK_CAP - 1; }
StackStatus ts_push(TokenStack *s, Token t) {
    if (ts_is_full(s)) return ST_OVERFLOW;      /* never write past the array */
    s->data[++s->top] = t;
    return ST_OK;
}
StackStatus ts_pop(TokenStack *s, Token *out) {
    if (ts_is_empty(s)) return ST_UNDERFLOW;    /* never read below index 0   */
    *out = s->data[s->top--];
    return ST_OK;
}
StackStatus ts_peek(const TokenStack *s, Token *out) {
    if (ts_is_empty(s)) return ST_UNDERFLOW;
    *out = s->data[s->top];
    return ST_OK;
}

/* ---- NumStack --------------------------------------------------------- */
void ns_init(NumStack *s) { s->top = -1; }
int  ns_is_empty(const NumStack *s) { return s->top == -1; }
int  ns_is_full(const NumStack *s)  { return s->top == STACK_CAP - 1; }
StackStatus ns_push(NumStack *s, double v) {
    if (ns_is_full(s)) return ST_OVERFLOW;
    s->data[++s->top] = v;
    return ST_OK;
}
StackStatus ns_pop(NumStack *s, double *out) {
    if (ns_is_empty(s)) return ST_UNDERFLOW;
    *out = s->data[s->top--];
    return ST_OK;
}
StackStatus ns_peek(const NumStack *s, double *out) {
    if (ns_is_empty(s)) return ST_UNDERFLOW;
    *out = s->data[s->top];
    return ST_OK;
}
