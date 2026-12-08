/*
 * expr.h - tokenizer, infix->postfix, infix->prefix, postfix evaluation.
 * All logic lives here and in stack.c; the CLI and GTK front ends only call it.
 *
 * Operators:  + - (prec 1, left)   * / (prec 2, left)
 *             ~ unary minus (prec 3, right)   ^ power (prec 4, right)
 * Operands :  numbers (e.g. 8, 3.5) and single-letter variables (A..Z, a..z).
 */
#ifndef EXPR_H
#define EXPR_H

#include "stack.h"
#include "strbuf.h"

#define MAX_TOKENS 256

typedef enum {
    E_OK = 0, E_EMPTY, E_BAD_CHAR, E_SYNTAX, E_PAREN,
    E_UNDERFLOW, E_OVERFLOW, E_DIV_ZERO, E_UNBOUND, E_TOO_LONG
} ErrCode;

typedef struct { ErrCode code; char msg[200]; int pos; } ExprError;   /* pos -1 if n/a */
typedef struct { Token t[MAX_TOKENS]; int n; } TokenList;
typedef struct { char name[26 * 2]; double val[26 * 2]; int bound[26 * 2]; } VarTable;

const char *err_name(ErrCode c);

void tokens_to_string(const TokenList *l, StrBuf *sb);
void var_init(VarTable *v);
int  var_parse(VarTable *v, const char *text, ExprError *e);      /* "A=5, B=3" */

int tokenize_infix(const char *s, TokenList *out, ExprError *e);
int tokenize_postfix(const char *s, TokenList *out, ExprError *e);

/* trace may be NULL.  Each call appends a step-by-step stack trace. */
int infix_to_postfix(const TokenList *in, TokenList *out, StrBuf *trace, ExprError *e);
int infix_to_prefix(const TokenList *in, TokenList *out, StrBuf *trace, ExprError *e);
int eval_postfix(const TokenList *pf, const VarTable *vars, double *result, StrBuf *trace, ExprError *e);

#endif
