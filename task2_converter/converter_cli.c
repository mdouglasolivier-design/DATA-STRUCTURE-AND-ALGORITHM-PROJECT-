/*
 * converter_cli.c - console driver answering Task 2 (a)-(e).
 *   ./converter_cli                      full demo of parts a-e
 *   ./converter_cli --selftest           table of automated tests (exit code 1 on failure)
 *   ./converter_cli "(A+B)*C" "A=1,B=2,C=3"   convert (+ evaluate when values given)
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "expr.h"

static void show_error(const ExprError *e) {
    printf("  [%s] %s\n", err_name(e->code), e->msg);
}

/* ------------------------------------------------------------------ (a) */
static void demo_stack_adt(void) {
    printf("=== (a) Array-based Stack ADT (capacity %d) ===\n", STACK_CAP);
    NumStack s;
    ns_init(&s);
    printf("initialize        -> isEmpty=%d isFull=%d\n", ns_is_empty(&s), ns_is_full(&s));
    for (int i = 1; i <= 3; i++) { ns_push(&s, i * 10); printf("push(%d)          -> top index=%d\n", i * 10, s.top); }
    double v;
    ns_peek(&s, &v);  printf("peek              -> %g (stack unchanged)\n", v);
    ns_pop(&s, &v);   printf("pop               -> %g\n", v);
    printf("isEmpty=%d isFull=%d\n", ns_is_empty(&s), ns_is_full(&s));
    while (ns_pop(&s, &v) == ST_OK) { }
    printf("pop on empty      -> %s\n", ns_pop(&s, &v) == ST_UNDERFLOW ? "ST_UNDERFLOW (rejected)" : "??");
    for (int i = 0; i < STACK_CAP; i++) ns_push(&s, i);
    printf("after %d pushes    -> isFull=%d\n", STACK_CAP, ns_is_full(&s));
    printf("push on full      -> %s\n\n", ns_push(&s, 1) == ST_OVERFLOW ? "ST_OVERFLOW (rejected)" : "??");
}

/* ----------------------------------------------------------- conversions */
static int convert_show(const char *infix, int show_trace, TokenList *pf_out) {
    TokenList in, pf, pre;
    ExprError e;
    StrBuf tr, s;
    sb_init(&tr); sb_init(&s);
    int good = 0;
    printf("Infix  : %s\n", infix);
    if (!tokenize_infix(infix, &in, &e)) { show_error(&e); goto done; }
    if (!infix_to_postfix(&in, &pf, show_trace ? &tr : NULL, &e)) { show_error(&e); goto done; }
    if (show_trace) printf("Stack trace (infix -> postfix):\n%s", tr.data);
    tokens_to_string(&pf, &s);
    printf("Postfix: %s\n", s.data);
    if (pf_out) *pf_out = pf;
    sb_clear(&tr); sb_clear(&s);
    if (!infix_to_prefix(&in, &pre, show_trace ? &tr : NULL, &e)) { show_error(&e); goto done; }
    if (show_trace) printf("Stack trace (infix -> prefix):\n%s", tr.data);
    tokens_to_string(&pre, &s);
    printf("Prefix : %s\n", s.data);
    good = 1;
done:
    sb_free(&tr); sb_free(&s);
    return good;
}

static void demo_eval(const char *postfix, const char *vals, int trace) {
    TokenList pf;
    ExprError e;
    VarTable vt;
    var_init(&vt);
    printf("Postfix: %s\n", postfix);
    if (vals && !var_parse(&vt, vals, &e)) { show_error(&e); return; }
    if (!tokenize_postfix(postfix, &pf, &e)) { show_error(&e); return; }
    StrBuf tr; sb_init(&tr);
    double r;
    int good = eval_postfix(&pf, &vt, &r, trace ? &tr : NULL, &e);
    if (trace) printf("%s", tr.data);
    if (good) printf("Result : %g\n", r); else show_error(&e);
    sb_free(&tr);
}

/* ------------------------------------------------------------- self-test */
typedef struct { const char *infix, *post, *pre; const char *vals; double value; } Case;
static int selftest(void) {
    static const Case cases[] = {
        { "(A + B) * C - D / E", "AB+C*DE/-", "-*+ABC/DE", "A=5,B=3,C=2,D=8,E=4", 14 },
        { "A + B * C",           "ABC*+",     "+A*BC",     "A=1,B=2,C=3",         7 },
        { "A - B - C",           "AB-C-",     "--ABC",     "A=10,B=3,C=2",        5 },
        { "A ^ B ^ C",           "ABC^^",     "^A^BC",     "A=2,B=3,C=2",       512 },
        { "(A + B) * (C - D)",   "AB+CD-*",   "*+AB-CD",   "A=1,B=2,C=7,D=3",    12 },
        { "-A + B",              "A~B+",      "+~AB",      "A=4,B=10",            6 },
        { "A * -B",              "AB~*",      "*A~B",      "A=3,B=2",            -6 },
        { "-A ^ B",              "AB^~",      "~^AB",      "A=3,B=2",            -9 },
        { "A ^ -B",              "AB~^",      "^A~B",      "A=2,B=2",          0.25 },
        { "12 + 3.5 * 2",        "12 3.5 2 * +", "+ 12 * 3.5 2", "",              19 },
        { "((A))",               "A",         "A",         "A=9",                 9 },
    };
    int fails = 0, total = 0;
    printf("%-22s %-14s %-14s %-9s %s\n", "Infix", "Postfix", "Prefix", "Value", "Status");
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        TokenList in, pf, pre; ExprError e; VarTable vt; double v = 0; StrBuf a, b;
        sb_init(&a); sb_init(&b);
        var_init(&vt); var_parse(&vt, cases[i].vals, &e);
        int good = tokenize_infix(cases[i].infix, &in, &e)
                && infix_to_postfix(&in, &pf, NULL, &e)
                && infix_to_prefix(&in, &pre, NULL, &e)
                && eval_postfix(&pf, &vt, &v, NULL, &e);
        if (good) { tokens_to_string(&pf, &a); tokens_to_string(&pre, &b); }
        int pass = good && !strcmp(a.data, cases[i].post) && !strcmp(b.data, cases[i].pre) && fabs(v - cases[i].value) < 1e-9;
        printf("%-22s %-14s %-14s %-9g %s\n", cases[i].infix, good ? a.data : "-", good ? b.data : "-", v, pass ? "PASS" : "FAIL");
        total++; fails += !pass;
        sb_free(&a); sb_free(&b);
    }
    /* postfix evaluation cases */
    struct { const char *pf; double v; } evs[] = { { "8 4 2 * + 6 -", 10 }, { "5 1 2 + 4 * + 3 -", 14 }, { "2 3 ^", 8 }, { "5 ~ 2 +", -3 } };
    for (size_t i = 0; i < sizeof evs / sizeof *evs; i++) {
        TokenList pf; ExprError e; VarTable vt; double v = 0;
        var_init(&vt);
        int good = tokenize_postfix(evs[i].pf, &pf, &e) && eval_postfix(&pf, &vt, &v, NULL, &e);
        int pass = good && fabs(v - evs[i].v) < 1e-9;
        printf("%-22s %-14s %-14s %-9g %s\n", evs[i].pf, "(postfix eval)", "", v, pass ? "PASS" : "FAIL");
        total++; fails += !pass;
    }
    /* error cases: expected error code */
    struct { const char *in; int is_postfix; ErrCode want; const char *vals; } errs[] = {
        { "(A + B",            0, E_PAREN,     "A=1,B=2" },
        { "A + B)",            0, E_PAREN,     "A=1,B=2" },
        { "A + * B",           0, E_SYNTAX,    "" },
        { "A B",               0, E_SYNTAX,    "" },
        { "A +",               0, E_SYNTAX,    "" },
        { "()",                0, E_SYNTAX,    "" },
        { "A $ B",             0, E_BAD_CHAR,  "" },
        { "",                  0, E_EMPTY,     "" },
        { "A / B",             0, E_DIV_ZERO,  "A=5,B=0" },
        { "8 / (4 - 4)",       0, E_DIV_ZERO,  "" },
        { "A + B",             0, E_UNBOUND,   "A=1" },
        { "5 +",               1, E_UNDERFLOW, "" },
        { "+",                 1, E_UNDERFLOW, "" },
        { "5 5",               1, E_SYNTAX,    "" },
        { "5 0 /",             1, E_DIV_ZERO,  "" },
    };
    for (size_t i = 0; i < sizeof errs / sizeof *errs; i++) {
        TokenList in, pf; ExprError e; VarTable vt; double v;
        var_init(&vt); var_parse(&vt, errs[i].vals, &e);
        int good;
        if (errs[i].is_postfix) good = tokenize_postfix(errs[i].in, &pf, &e) && eval_postfix(&pf, &vt, &v, NULL, &e);
        else good = tokenize_infix(errs[i].in, &in, &e) && infix_to_postfix(&in, &pf, NULL, &e) && eval_postfix(&pf, &vt, &v, NULL, &e);
        int pass = !good && e.code == errs[i].want;
        printf("%-22s -> %-24s %-9s %s\n", errs[i].in[0] ? errs[i].in : "(empty)", err_name(e.code), "", pass ? "PASS" : "FAIL");
        total++; fails += !pass;
    }
    /* capacity limits */
    {
        char big[256]; TokenList in, pf; ExprError e; double v; int pass;
        int n = 0;
        for (int i = 0; i < STACK_CAP + 1; i++) big[n++] = '(';
        big[n++] = 'A';
        for (int i = 0; i < STACK_CAP + 1; i++) big[n++] = ')';
        big[n] = '\0';
        int good = tokenize_infix(big, &in, &e) && infix_to_postfix(&in, &pf, NULL, &e);
        pass = !good && e.code == E_OVERFLOW;
        printf("%-22s -> %-24s %-9s %s\n", "51 nested '('", err_name(e.code), "", pass ? "PASS" : "FAIL");
        total++; fails += !pass;

        n = 0;
        for (int i = 0; i < STACK_CAP + 1; i++) { big[n++] = '1'; big[n++] = ' '; }
        big[n++] = '+'; big[n] = '\0';
        good = tokenize_postfix(big, &pf, &e) && eval_postfix(&pf, NULL, &v, NULL, &e);
        pass = !good && e.code == E_OVERFLOW;
        printf("%-22s -> %-24s %-9s %s\n", "51 operands, postfix", err_name(e.code), "", pass ? "PASS" : "FAIL");
        total++; fails += !pass;
    }
    printf("\n%d tests, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "--selftest")) return selftest();
    if (argc >= 2) {
        TokenList pf;
        if (convert_show(argv[1], 0, &pf) && argc >= 3) {
            ExprError e; VarTable vt; double r;
            var_init(&vt);
            if (!var_parse(&vt, argv[2], &e)) { show_error(&e); return 1; }
            if (eval_postfix(&pf, &vt, &r, NULL, &e)) printf("Result : %g\n", r); else show_error(&e);
        }
        return 0;
    }
    demo_stack_adt();
    printf("=== (b)+(c) Infix -> Postfix and Prefix for (A + B) * C - D / E ===\n");
    convert_show("(A + B) * C - D / E", 1, NULL);
    printf("\n=== (d) Evaluate postfix: 8 4 2 * + 6 - ===\n");
    demo_eval("8 4 2 * + 6 -", "", 1);
    printf("\n=== (e) Stack underflow, stack overflow, division by zero ===\n");
    printf("-- underflow (too few operands)\n"); demo_eval("5 +", "", 1);
    printf("-- underflow (')' with nothing to match)\n"); convert_show("A + B)", 0, NULL);
    printf("-- overflow (%d nested parentheses)\n", STACK_CAP + 1);
    { char big[256]; int n = 0;
      for (int i = 0; i < STACK_CAP + 1; i++) big[n++] = '(';
      big[n++] = 'A';
      for (int i = 0; i < STACK_CAP + 1; i++) big[n++] = ')';
      big[n] = 0; TokenList in, pf; ExprError e;
      if (tokenize_infix(big, &in, &e) && !infix_to_postfix(&in, &pf, NULL, &e)) show_error(&e); }
    printf("-- division by zero\n"); demo_eval("8 4 4 - /", "", 1);
    return 0;
}
