#include "expr.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

const char *err_name(ErrCode c) {
    static const char *n[] = { "OK", "EMPTY", "INVALID CHARACTER", "SYNTAX ERROR", "MISMATCHED PARENTHESES",
                               "STACK UNDERFLOW", "STACK OVERFLOW", "DIVISION BY ZERO", "UNBOUND VARIABLE",
                               "EXPRESSION TOO LONG" };
    return n[c];
}
static int fail(ExprError *e, ErrCode c, int pos, const char *fmt, ...) {
    if (e) {
        e->code = c; e->pos = pos;
        va_list ap; va_start(ap, fmt);
        vsnprintf(e->msg, sizeof e->msg, fmt, ap);
        va_end(ap);
    }
    return 0;
}
static void ok(ExprError *e) { if (e) { e->code = E_OK; e->msg[0] = '\0'; e->pos = -1; } }

/* ----------------------------------------------------------- token utils */
static void tok_str(const Token *t, char *buf, size_t n) {
    switch (t->type) {
    case TK_NUM:    snprintf(buf, n, "%g", t->num); break;
    case TK_VAR:    snprintf(buf, n, "%c", t->name); break;
    case TK_OP:     snprintf(buf, n, "%c", t->op); break;
    case TK_LPAREN: snprintf(buf, n, "("); break;
    default:        snprintf(buf, n, ")"); break;
    }
}
static int all_single_char(const TokenList *l) {
    char b[32];
    for (int i = 0; i < l->n; i++) { tok_str(&l->t[i], b, sizeof b); if (strlen(b) != 1) return 0; }
    return 1;
}
static void list_str(const TokenList *l, int compact, StrBuf *sb) {
    char b[32];
    for (int i = 0; i < l->n; i++) {
        tok_str(&l->t[i], b, sizeof b);
        if (i && !compact) sb_printf(sb, " ");
        sb_printf(sb, "%s", b);
    }
}
void tokens_to_string(const TokenList *l, StrBuf *sb) { list_str(l, all_single_char(l), sb); }

static int add_tok(TokenList *o, Token t, ExprError *e) {
    if (o->n >= MAX_TOKENS) return fail(e, E_TOO_LONG, t.pos, "expression is too long (more than %d tokens)", MAX_TOKENS);
    o->t[o->n++] = t;
    return 1;
}
static Token mk(TokType ty, int pos) { Token t; memset(&t, 0, sizeof t); t.type = ty; t.pos = pos; return t; }

/* -------------------------------------------------------------- variables */
void var_init(VarTable *v) { memset(v, 0, sizeof *v); }
static int var_idx(char c) { return isupper((unsigned char)c) ? c - 'A' : 26 + (c - 'a'); }
int var_parse(VarTable *v, const char *text, ExprError *e) {
    ok(e);
    char buf[256];
    snprintf(buf, sizeof buf, "%s", text ? text : "");
    for (char *p = strtok(buf, ",; \t\r\n"); p; p = strtok(NULL, ",; \t\r\n")) {
        if (!isalpha((unsigned char)p[0]) || p[1] != '=' || p[2] == '\0')
            return fail(e, E_SYNTAX, -1, "bad value entry '%s' (use A=5, B=3)", p);
        char *end;
        double d = strtod(p + 2, &end);
        if (*end) return fail(e, E_SYNTAX, -1, "'%s' is not a number for variable %c", p + 2, p[0]);
        v->val[var_idx(p[0])] = d;
        v->bound[var_idx(p[0])] = 1;
    }
    return 1;
}

/* ------------------------------------------------------------- tokenizers */
int tokenize_infix(const char *s, TokenList *out, ExprError *e) {
    ok(e);
    out->n = 0;
    int expect_operand = 1;
    for (int i = 0; s[i];) {
        unsigned char c = (unsigned char)s[i];
        if (isspace(c)) { i++; continue; }
        Token t = mk(TK_NUM, i);
        if (isdigit(c) || c == '.') {
            if (!expect_operand) return fail(e, E_SYNTAX, i, "missing operator before number at position %d", i + 1);
            char *end;
            t.num = strtod(s + i, &end);
            if (end == s + i) return fail(e, E_SYNTAX, i, "malformed number at position %d", i + 1);
            i = (int)(end - s);
            if (!add_tok(out, t, e)) return 0;
            expect_operand = 0;
        } else if (isalpha(c)) {
            if (!expect_operand) return fail(e, E_SYNTAX, i, "missing operator before '%c' at position %d", c, i + 1);
            t.type = TK_VAR; t.name = (char)c; i++;
            if (!add_tok(out, t, e)) return 0;
            expect_operand = 0;
        } else if (c == '(') {
            if (!expect_operand) return fail(e, E_SYNTAX, i, "missing operator before '(' at position %d", i + 1);
            t.type = TK_LPAREN; i++;
            if (!add_tok(out, t, e)) return 0;
        } else if (c == ')') {
            if (expect_operand) return fail(e, E_SYNTAX, i, "missing operand before ')' at position %d", i + 1);
            t.type = TK_RPAREN; i++;
            if (!add_tok(out, t, e)) return 0;
        } else if (strchr("+-*/^", c)) {
            if (expect_operand) {
                if (c == '-') { t.type = TK_OP; t.op = '~'; i++; if (!add_tok(out, t, e)) return 0; }   /* unary minus */
                else if (c == '+') i++;                                                                 /* unary plus: ignore */
                else return fail(e, E_SYNTAX, i, "missing operand before '%c' at position %d", c, i + 1);
            } else {
                t.type = TK_OP; t.op = (char)c; i++;
                if (!add_tok(out, t, e)) return 0;
                expect_operand = 1;
            }
        } else {
            return fail(e, E_BAD_CHAR, i, "invalid character '%c' at position %d", c, i + 1);
        }
    }
    if (out->n == 0) return fail(e, E_EMPTY, -1, "the expression is empty");
    if (expect_operand) return fail(e, E_SYNTAX, (int)strlen(s), "the expression ends with an operator (operand missing)");
    return 1;
}

int tokenize_postfix(const char *s, TokenList *out, ExprError *e) {
    ok(e);
    out->n = 0;
    for (int i = 0; s[i];) {
        unsigned char c = (unsigned char)s[i];
        if (isspace(c)) { i++; continue; }
        Token t = mk(TK_NUM, i);
        if (isdigit(c) || c == '.') {
            char *end;
            t.num = strtod(s + i, &end);
            if (end == s + i) return fail(e, E_SYNTAX, i, "malformed number at position %d", i + 1);
            i = (int)(end - s);
        } else if (isalpha(c)) {
            t.type = TK_VAR; t.name = (char)c; i++;
        } else if (strchr("+-*/^~", c)) {
            t.type = TK_OP; t.op = (char)c; i++;
        } else {
            return fail(e, E_BAD_CHAR, i, "invalid character '%c' at position %d in postfix input", c, i + 1);
        }
        if (!add_tok(out, t, e)) return 0;
    }
    if (out->n == 0) return fail(e, E_EMPTY, -1, "the postfix expression is empty");
    return 1;
}

/* ------------------------------------------------- shunting-yard + trace */
static int prec(char op) {
    switch (op) { case '+': case '-': return 1; case '*': case '/': return 2; case '~': return 3; case '^': return 4; }
    return 0;
}
static int right_assoc(char op) { return op == '^' || op == '~'; }

static void stack_str(const TokenStack *s, StrBuf *sb) {
    char b[32];
    for (int i = 0; i <= s->top; i++) {
        tok_str(&s->data[i], b, sizeof b);
        sb_printf(sb, "%s%s", i ? ", " : "", b);
    }
}
static void trace_line(StrBuf *tr, int step, const Token *cur, const char *action,
                       const TokenStack *st, const TokenList *out, int compact) {
    if (!tr) return;
    char b[32] = "end";
    if (cur) tok_str(cur, b, sizeof b);
    sb_printf(tr, "%2d. '%s' -> %s\n    Stack: [", step, b, action);
    stack_str(st, tr);
    sb_printf(tr, "]  Output: ");
    list_str(out, compact, tr);
    sb_printf(tr, "\n");
}
static int stack_fail(ExprError *e, StackStatus s, const Token *t, const char *what) {
    if (s == ST_OVERFLOW)
        return fail(e, E_OVERFLOW, t ? t->pos : -1,
                    "stack overflow: more than %d items on the %s stack (expression too deeply nested)", STACK_CAP, what);
    return fail(e, E_UNDERFLOW, t ? t->pos : -1, "stack underflow while processing the %s stack", what);
}

/* mirror == 0: normal infix->postfix.  mirror == 1: the input is the reversed
 * infix (parentheses already swapped); associativity rules are mirrored so the
 * reversed output is the prefix form. */
static int convert(const TokenList *in, int mirror, TokenList *out, StrBuf *tr, ExprError *e) {
    TokenStack st;
    ts_init(&st);
    out->n = 0;
    int compact = all_single_char(in), step = 0;
    for (int i = 0; i < in->n; i++) {
        Token t = in->t[i], top;
        char action[96];
        StackStatus s;
        if (t.type == TK_NUM || t.type == TK_VAR) {
            if (!add_tok(out, t, e)) return 0;
            snprintf(action, sizeof action, "operand: send to output");
        } else if (t.type == TK_LPAREN) {
            if ((s = ts_push(&st, t)) != ST_OK) return stack_fail(e, s, &t, "operator");
            snprintf(action, sizeof action, "push '('");
        } else if (t.type == TK_RPAREN) {
            int popped = 0, found = 0;
            char list[64] = "";
            while (ts_pop(&st, &top) == ST_OK) {
                if (top.type == TK_LPAREN) { found = 1; break; }
                if (!add_tok(out, top, e)) return 0;
                size_t l = strlen(list);
                snprintf(list + l, sizeof list - l, "%s'%c'", popped ? " " : "", top.op);
                popped++;
            }
            if (!found) return fail(e, E_PAREN, t.pos, "mismatched parentheses: ')' at position %d has no matching '(' (stack underflow)", t.pos + 1);
            if (popped) snprintf(action, sizeof action, "pop %s to output, discard '('", list);
            else        snprintf(action, sizeof action, "discard '(' (nothing to pop)");
        } else {                                              /* operator */
            int popped = 0;
            char list[64] = "";
            int unary_normal = (!mirror && t.op == '~');      /* prefix operator never pops */
            while (!unary_normal && ts_peek(&st, &top) == ST_OK && top.type == TK_OP) {
                int pt = prec(top.op), pc = prec(t.op), pop;
                if (!mirror) pop = pt > pc || (pt == pc && !right_assoc(t.op));
                else if (t.op == '~') pop = pt > pc;
                else pop = top.op == '~' || pt > pc || (pt == pc && right_assoc(t.op));
                if (!pop) break;
                ts_pop(&st, &top);
                if (!add_tok(out, top, e)) return 0;
                size_t l = strlen(list);
                snprintf(list + l, sizeof list - l, "%s'%c'", popped ? " " : "", top.op);
                popped++;
            }
            if ((s = ts_push(&st, t)) != ST_OK) return stack_fail(e, s, &t, "operator");
            if (popped) snprintf(action, sizeof action, "pop %s to output, push '%c'", list, t.op);
            else        snprintf(action, sizeof action, "push '%c'", t.op);
        }
        trace_line(tr, ++step, &t, action, &st, out, compact);
    }
    /* end of input: flush the remaining operators */
    char list[96] = "";
    int popped = 0;
    Token top;
    while (ts_pop(&st, &top) == ST_OK) {
        if (top.type == TK_LPAREN)
            return fail(e, E_PAREN, top.pos, "mismatched parentheses: '(' at position %d is never closed", top.pos + 1);
        if (!add_tok(out, top, e)) return 0;
        size_t l = strlen(list);
        snprintf(list + l, sizeof list - l, "%s'%c'", popped ? " " : "", top.op);
        popped++;
    }
    trace_line(tr, ++step, NULL, popped ? "end of input: pop remaining operators to output" : "end of input", &st, out, compact);
    if (tr && popped) sb_printf(tr, "    (popped %s)\n", list);
    return 1;
}

int infix_to_postfix(const TokenList *in, TokenList *out, StrBuf *trace, ExprError *e) {
    ok(e);
    return convert(in, 0, out, trace, e);
}

/* Prefix = reverse( convert( reverse(infix) with '(' <-> ')' ) ) using mirrored rules. */
int infix_to_prefix(const TokenList *in, TokenList *out, StrBuf *trace, ExprError *e) {
    ok(e);
    TokenList rev;
    rev.n = in->n;
    for (int i = 0; i < in->n; i++) {
        rev.t[i] = in->t[in->n - 1 - i];
        if (rev.t[i].type == TK_LPAREN) rev.t[i].type = TK_RPAREN;
        else if (rev.t[i].type == TK_RPAREN) rev.t[i].type = TK_LPAREN;
    }
    if (trace) {
        sb_printf(trace, "Reversed input (parentheses swapped): ");
        StrBuf tmp; sb_init(&tmp);
        list_str(&rev, all_single_char(&rev), &tmp);
        sb_printf(trace, "%s\n", tmp.data);
        sb_free(&tmp);
    }
    TokenList tmp;
    if (!convert(&rev, 1, &tmp, trace, e)) return 0;
    out->n = tmp.n;
    for (int i = 0; i < tmp.n; i++) out->t[i] = tmp.t[tmp.n - 1 - i];
    if (trace) {
        StrBuf r; sb_init(&r);
        tokens_to_string(out, &r);
        sb_printf(trace, "Reverse the output -> prefix: %s\n", r.data);
        sb_free(&r);
    }
    return 1;
}

/* ------------------------------------------------------ postfix evaluation */
static void nums_str(const NumStack *s, StrBuf *sb) {
    for (int i = 0; i <= s->top; i++) sb_printf(sb, "%s%g", i ? ", " : "", s->data[i]);
}
int eval_postfix(const TokenList *pf, const VarTable *vars, double *result, StrBuf *tr, ExprError *e) {
    ok(e);
    NumStack st;
    ns_init(&st);
    for (int i = 0; i < pf->n; i++) {
        const Token *t = &pf->t[i];
        char b[32], action[120];
        StackStatus s;
        tok_str(t, b, sizeof b);
        if (t->type == TK_NUM || t->type == TK_VAR) {
            double v = t->num;
            if (t->type == TK_VAR) {
                int k = var_idx(t->name);
                if (!vars || !vars->bound[k])
                    return fail(e, E_UNBOUND, t->pos, "variable '%c' has no value (enter it as %c=number)", t->name, t->name);
                v = vars->val[k];
            }
            if ((s = ns_push(&st, v)) != ST_OK) return stack_fail(e, s, t, "operand");
            if (t->type == TK_VAR) snprintf(action, sizeof action, "push %c = %g", t->name, v);
            else                   snprintf(action, sizeof action, "push %g", v);
        } else if (t->type == TK_OP && t->op == '~') {
            double a;
            if (ns_pop(&st, &a) != ST_OK)
                return fail(e, E_UNDERFLOW, t->pos, "stack underflow: unary '-' needs 1 operand but the stack is empty");
            ns_push(&st, -a);
            snprintf(action, sizeof action, "pop %g, push -%g = %g", a, a, -a);
        } else if (t->type == TK_OP) {
            double a, c;                                  /* c = right operand (popped first) */
            if (ns_pop(&st, &c) != ST_OK || ns_pop(&st, &a) != ST_OK)
                return fail(e, E_UNDERFLOW, t->pos, "stack underflow: operator '%c' needs 2 operands (not enough values on the stack)", t->op);
            double r = 0;
            switch (t->op) {
            case '+': r = a + c; break;
            case '-': r = a - c; break;
            case '*': r = a * c; break;
            case '/':
                if (c == 0) return fail(e, E_DIV_ZERO, t->pos, "division by zero: %g / %g", a, c);
                r = a / c; break;
            default:  r = pow(a, c); break;
            }
            ns_push(&st, r);                              /* cannot overflow: two slots were just freed */
            snprintf(action, sizeof action, "pop %g and %g, compute %g %c %g = %g, push", c, a, a, t->op, c, r);
        } else {
            return fail(e, E_SYNTAX, t->pos, "parentheses are not allowed in postfix input");
        }
        if (tr) {
            sb_printf(tr, "%2d. '%s' -> %s\n    Stack: [", i + 1, b, action);
            nums_str(&st, tr);
            sb_printf(tr, "]\n");
        }
    }
    double r;
    if (ns_pop(&st, &r) != ST_OK) return fail(e, E_UNDERFLOW, -1, "stack underflow: nothing to return (empty expression)");
    if (!ns_is_empty(&st))
        return fail(e, E_SYNTAX, -1, "malformed postfix expression: %d extra value(s) left on the stack (missing operator)", st.top + 1);
    *result = r;
    return 1;
}
