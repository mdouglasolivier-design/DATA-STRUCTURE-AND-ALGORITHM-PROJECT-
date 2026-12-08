/*
 * stack.h - array-based Stack ADT (Task 2a).
 * Two concrete stacks share the same interface:
 *   TokenStack - holds Token (operators / parentheses)  -> infix conversion
 *   NumStack   - holds double                            -> postfix evaluation
 * top == -1 means empty; top == STACK_CAP-1 means full.
 */
#ifndef STACK_H
#define STACK_H

#define STACK_CAP 50   /* fixed capacity: makes overflow observable/testable */

typedef enum { TK_NUM, TK_VAR, TK_OP, TK_LPAREN, TK_RPAREN } TokType;

typedef struct {
    TokType type;
    char    op;        /* + - * / ^  or '~' (unary minus)  */
    double  num;       /* TK_NUM                           */
    char    name;      /* TK_VAR: single letter            */
    int     pos;       /* 0-based column in source (errors)*/
} Token;

typedef enum { ST_OK = 0, ST_UNDERFLOW, ST_OVERFLOW } StackStatus;

typedef struct { Token  data[STACK_CAP]; int top; } TokenStack;
typedef struct { double data[STACK_CAP]; int top; } NumStack;

/* TokenStack */
void        ts_init(TokenStack *s);
StackStatus ts_push(TokenStack *s, Token t);
StackStatus ts_pop(TokenStack *s, Token *out);
StackStatus ts_peek(const TokenStack *s, Token *out);
int         ts_is_empty(const TokenStack *s);
int         ts_is_full(const TokenStack *s);

/* NumStack */
void        ns_init(NumStack *s);
StackStatus ns_push(NumStack *s, double v);
StackStatus ns_pop(NumStack *s, double *out);
StackStatus ns_peek(const NumStack *s, double *out);
int         ns_is_empty(const NumStack *s);
int         ns_is_full(const NumStack *s);

#endif
