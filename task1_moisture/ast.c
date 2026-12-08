#define _POSIX_C_SOURCE 200809L
/*
 * ast.c - Moisture Rule Compiler: parser, evaluator, traversals, codegen.
 *
 * Grammar (lowest to highest precedence), one recursive function per level:
 *   or      := and  ( "||" and )*
 *   and     := rel  ( "&&" rel )*
 *   rel     := unary ( ("<"|">"|"<="|">="|"=="|"!=") unary )*
 *   unary   := "!" unary | primary
 *   primary := NUMBER | IDENT | "(" or ")"
 */
#include "ast.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 200     /* nesting limit: protects the C stack          */
#define MAX_NODES 10000   /* size limit: protects memory                  */

/* ------------------------------------------------------------------ nodes */
static Node *new_node(NodeKind kind) {
    Node *n = (Node *)calloc(1, sizeof *n);
    if (!n) { fprintf(stderr, "out of memory\n"); exit(1); }
    n->kind = kind;
    return n;
}
Node *ast_num(double v) { Node *n = new_node(N_NUM); n->num = v; return n; }
Node *ast_cond(const char *name) {
    Node *n = new_node(N_COND);
    strncpy(n->name, name, sizeof n->name - 1);
    return n;
}
Node *ast_op(const char *op, Node *l, Node *r) {
    Node *n = new_node(N_OP);
    strncpy(n->op, op, sizeof n->op - 1);
    n->left = l;
    n->right = r;
    return n;
}
/* Post-order free: children first, then the node itself. O(n) time, O(h) stack. */
void ast_destroy(Node *n) {
    if (!n) return;
    ast_destroy(n->left);
    ast_destroy(n->right);
    free(n);
}

/* -------------------------------------------------------------------- env */
static const Var *env_find(const Env *e, const char *name) {
    for (int i = 0; i < e->count; i++)
        if (strcmp(e->vars[i].name, name) == 0) return &e->vars[i];
    return NULL;
}
void env_init_known(Env *e) {
    static const char *names[] = { "moisture", "dry_soil", "soil_wet" };
    memset(e, 0, sizeof *e);
    for (int i = 0; i < 3; i++) {
        strncpy(e->vars[i].name, names[i], sizeof e->vars[i].name - 1);
        e->count++;
    }
}
int env_is_known(const Env *e, const char *name) { return env_find(e, name) != NULL; }
int env_set(Env *e, const char *name, double v) {
    for (int i = 0; i < e->count; i++)
        if (strcmp(e->vars[i].name, name) == 0) {
            e->vars[i].value = v;
            e->vars[i].bound = 1;
            return 1;
        }
    return 0;
}
/* Parses "moisture=32, dry_soil=0 soil_wet=0".  Returns 1 on success. */
int env_parse_assignments(Env *e, const char *text, char *err, size_t errsz) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", text ? text : "");
    char *save = NULL;
    for (char *tok = strtok_r(buf, ",; \t\r\n", &save); tok; tok = strtok_r(NULL, ",; \t\r\n", &save)) {
        char *eq = strchr(tok, '=');
        if (!eq || eq == tok || eq[1] == '\0') {
            snprintf(err, errsz, "bad value entry '%s' (use name=number)", tok);
            return 0;
        }
        *eq = '\0';
        char *end;
        double v = strtod(eq + 1, &end);
        if (*end != '\0') {
            snprintf(err, errsz, "'%s' is not a number for '%s'", eq + 1, tok);
            return 0;
        }
        if (!env_set(e, tok, v)) {
            snprintf(err, errsz, "unrecognized condition name '%s' in values", tok);
            return 0;
        }
    }
    return 1;
}

/* ----------------------------------------------------------------- parser */
typedef struct {
    const char *s;
    int         pos;
    const Env  *known;
    AstError   *err;
    int         failed, depth, nodes;
} P;

static void fail_at(P *p, int pos, const char *fmt, ...) {
    if (p->failed) return;
    p->failed = 1;
    p->err->ok = 0;
    p->err->pos = pos;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p->err->msg, sizeof p->err->msg, fmt, ap);
    va_end(ap);
}
static void skip_ws(P *p) { while (isspace((unsigned char)p->s[p->pos])) p->pos++; }

static Node *leaf_or_fail(P *p, Node *n) {
    if (++p->nodes > MAX_NODES) {
        fail_at(p, p->pos, "expression too large (more than %d nodes)", MAX_NODES);
        ast_destroy(n);
        return NULL;
    }
    return n;
}
static Node *make_op(P *p, const char *op, Node *l, Node *r) {
    if (++p->nodes > MAX_NODES) {
        fail_at(p, p->pos, "expression too large (more than %d nodes)", MAX_NODES);
        ast_destroy(l); ast_destroy(r);
        return NULL;
    }
    return ast_op(op, l, r);
}

static Node *parse_or(P *p);

static Node *parse_primary(P *p) {
    skip_ws(p);
    unsigned char c = (unsigned char)p->s[p->pos];
    if (c == '\0') {
        fail_at(p, p->pos, "unexpected end of rule: an operand (number or condition name) is expected");
        return NULL;
    }
    if (c == '(') {
        int open = p->pos++;
        Node *e = parse_or(p);
        if (!e) return NULL;
        skip_ws(p);
        if (p->s[p->pos] != ')') {
            fail_at(p, open, "missing closing ')' for the '(' at position %d", open + 1);
            ast_destroy(e);
            return NULL;
        }
        p->pos++;
        return e;
    }
    unsigned char nx = (unsigned char)p->s[p->pos + 1];
    if (isdigit(c) || c == '.' || (c == '-' && (isdigit(nx) || nx == '.'))) {
        char *end;
        double v = strtod(p->s + p->pos, &end);
        if (end == p->s + p->pos) {
            fail_at(p, p->pos, "malformed number");
            return NULL;
        }
        p->pos = (int)(end - p->s);
        return leaf_or_fail(p, ast_num(v));
    }
    if (isalpha(c) || c == '_') {
        int start = p->pos;
        while (isalnum((unsigned char)p->s[p->pos]) || p->s[p->pos] == '_') p->pos++;
        int len = p->pos - start;
        if (len >= 32) {
            fail_at(p, start, "condition name is too long (max 31 characters)");
            return NULL;
        }
        char name[32];
        memcpy(name, p->s + start, (size_t)len);
        name[len] = '\0';
        if (p->known && !env_is_known(p->known, name)) {
            fail_at(p, start, "unrecognized condition name '%s' (known: moisture, dry_soil, soil_wet)", name);
            return NULL;
        }
        return leaf_or_fail(p, ast_cond(name));
    }
    fail_at(p, p->pos, "unexpected character '%c'", c);
    return NULL;
}

static Node *parse_unary(P *p) {
    skip_ws(p);
    if (p->s[p->pos] == '!' && p->s[p->pos + 1] != '=') {
        if (p->depth >= MAX_DEPTH) { fail_at(p, p->pos, "rule is nested too deeply"); return NULL; }
        p->pos++;
        p->depth++;
        Node *child = parse_unary(p);
        p->depth--;
        if (!child) return NULL;
        return make_op(p, "!", child, NULL);
    }
    return parse_primary(p);
}

static const char *RELOPS[] = { "<=", ">=", "==", "!=", "<", ">" };
static const char *match_relop(P *p) {
    skip_ws(p);
    for (size_t i = 0; i < sizeof RELOPS / sizeof *RELOPS; i++)
        if (strncmp(p->s + p->pos, RELOPS[i], strlen(RELOPS[i])) == 0) return RELOPS[i];
    return NULL;
}
static Node *parse_rel(P *p) {
    Node *l = parse_unary(p);
    if (!l) return NULL;
    const char *op;
    while ((op = match_relop(p)) != NULL) {
        p->pos += (int)strlen(op);
        Node *r = parse_unary(p);
        if (!r) { ast_destroy(l); return NULL; }
        l = make_op(p, op, l, r);
        if (!l) return NULL;
    }
    return l;
}
static Node *parse_and(P *p) {
    Node *l = parse_rel(p);
    if (!l) return NULL;
    for (;;) {
        skip_ws(p);
        if (strncmp(p->s + p->pos, "&&", 2) != 0) break;
        p->pos += 2;
        Node *r = parse_rel(p);
        if (!r) { ast_destroy(l); return NULL; }
        l = make_op(p, "&&", l, r);
        if (!l) return NULL;
    }
    return l;
}
static Node *parse_or_inner(P *p) {
    Node *l = parse_and(p);
    if (!l) return NULL;
    for (;;) {
        skip_ws(p);
        if (strncmp(p->s + p->pos, "||", 2) != 0) break;
        p->pos += 2;
        Node *r = parse_and(p);
        if (!r) { ast_destroy(l); return NULL; }
        l = make_op(p, "||", l, r);
        if (!l) return NULL;
    }
    return l;
}
static Node *parse_or(P *p) {
    if (p->depth >= MAX_DEPTH) { fail_at(p, p->pos, "rule is nested too deeply"); return NULL; }
    p->depth++;
    Node *n = parse_or_inner(p);
    p->depth--;
    return n;
}

Node *ast_parse(const char *src, const Env *known, AstError *err) {
    AstError dummy;
    if (!err) err = &dummy;
    err->ok = 1; err->msg[0] = '\0'; err->pos = -1;
    P p = { src ? src : "", 0, known, err, 0, 0, 0 };
    skip_ws(&p);
    if (p.s[p.pos] == '\0') { fail_at(&p, 0, "the rule is empty"); return NULL; }
    Node *root = parse_or(&p);
    if (!root) return NULL;
    skip_ws(&p);
    char c = p.s[p.pos];
    if (c) {
        ast_destroy(root);
        if (c == ')')                  fail_at(&p, p.pos, "unmatched ')' - there is no '(' to close");
        else if (c == '=')             fail_at(&p, p.pos, "'=' is not an operator here; use '==' to compare");
        else if (c == '&' || c == '|') fail_at(&p, p.pos, "incomplete operator '%c' (did you mean '%c%c'?)", c, c, c);
        else                           fail_at(&p, p.pos, "unexpected '%c' after a complete condition (missing && or || ?)", c);
        return NULL;
    }
    return root;
}

/* ------------------------------------------------------------- evaluation */
static int apply_binary(const char *op, double a, double b) {
    if (!strcmp(op, "&&")) return a != 0 && b != 0;
    if (!strcmp(op, "||")) return a != 0 || b != 0;
    if (!strcmp(op, "<"))  return a < b;
    if (!strcmp(op, ">"))  return a > b;
    if (!strcmp(op, "<=")) return a <= b;
    if (!strcmp(op, ">=")) return a >= b;
    if (!strcmp(op, "==")) return a == b;
    return a != b;                                   /* "!=" */
}
static int eval_fail(AstError *err, const char *fmt, const char *name) {
    if (err) { err->ok = 0; err->pos = -1; snprintf(err->msg, sizeof err->msg, fmt, name); }
    return 0;
}
int ast_eval(const Node *n, const Env *env, double *out, AstError *err) {
    if (err) { err->ok = 1; err->msg[0] = '\0'; err->pos = -1; }
    if (!n) return eval_fail(err, "%s", "empty tree");
    switch (n->kind) {
    case N_NUM:  *out = n->num; return 1;
    case N_COND: {
        const Var *v = env_find(env, n->name);
        if (!v)        return eval_fail(err, "unbound name '%s' (not in symbol table)", n->name);
        if (!v->bound) return eval_fail(err, "condition '%s' has no value (unbound)", n->name);
        *out = v->value;
        return 1;
    }
    default: {
        double a = 0, b = 0;
        if (!ast_eval(n->left, env, &a, err)) return 0;
        if (n->right && !ast_eval(n->right, env, &b, err)) return 0;
        *out = !n->right ? (a == 0) : apply_binary(n->op, a, b);   /* both sides always visited */
        return 1;
    }
    }
}

/* -------------------------------------------------------------- traversals */
static void put_atom(const Node *n, StrBuf *sb) {
    if (n->kind == N_NUM) sb_printf(sb, "%g", n->num);
    else if (n->kind == N_COND) sb_printf(sb, "%s", n->name);
    else sb_printf(sb, "%s", n->op);
}
void ast_preorder(const Node *n, StrBuf *sb) {
    if (!n) return;
    if (sb->len) sb_printf(sb, " ");
    put_atom(n, sb);
    ast_preorder(n->left, sb);
    ast_preorder(n->right, sb);
}
void ast_postorder(const Node *n, StrBuf *sb) {
    if (!n) return;
    ast_postorder(n->left, sb);
    ast_postorder(n->right, sb);
    if (sb->len) sb_printf(sb, " ");
    put_atom(n, sb);
}
static void inorder_rec(const Node *n, StrBuf *sb, int is_root) {
    if (!n) return;
    if (n->kind != N_OP) { put_atom(n, sb); return; }
    if (!n->right) {                                  /* unary: operator first */
        sb_printf(sb, "%s", n->op);
        inorder_rec(n->left, sb, 0);
        return;
    }
    if (!is_root) sb_printf(sb, "(");
    inorder_rec(n->left, sb, 0);
    sb_printf(sb, " %s ", n->op);
    inorder_rec(n->right, sb, 0);
    if (!is_root) sb_printf(sb, ")");
}
void ast_inorder(const Node *n, StrBuf *sb) { inorder_rec(n, sb, 1); }

int ast_count(const Node *n) { return n ? 1 + ast_count(n->left) + ast_count(n->right) : 0; }
int ast_height(const Node *n) {
    if (!n) return 0;
    int l = ast_height(n->left), r = ast_height(n->right);
    return 1 + (l > r ? l : r);
}

static void label(const Node *n, StrBuf *sb) {
    if (n->kind == N_NUM)       sb_printf(sb, "VAL(%g)", n->num);
    else if (n->kind == N_COND) sb_printf(sb, "COND(%s)", n->name);
    else                        sb_printf(sb, "OP(%s)", n->op);
}
static void tree_rec(const Node *n, StrBuf *sb, const char *prefix, int is_last, int is_root) {
    if (!n) return;
    if (is_root) { label(n, sb); sb_printf(sb, "\n"); }
    else { sb_printf(sb, "%s%s", prefix, is_last ? "\\-" : "|-"); label(n, sb); sb_printf(sb, "\n"); }
    char child[256];
    snprintf(child, sizeof child, "%s%s", is_root ? "" : prefix, is_root ? "" : (is_last ? "  " : "| "));
    if (n->left && n->right) {
        tree_rec(n->left, sb, child, 0, 0);
        tree_rec(n->right, sb, child, 1, 0);
    } else if (n->left) {
        tree_rec(n->left, sb, child, 1, 0);
    }
}
void ast_print_tree(const Node *n, StrBuf *sb) { tree_rec(n, sb, "", 1, 1); }

/* ---------------------------------------------------- three-address code */
static void tac_rec(const Node *n, const Env *env, StrBuf *sb, int *temp, char *res, size_t rs) {
    if (n->kind == N_NUM) { snprintf(res, rs, "%g", n->num); return; }
    if (n->kind == N_COND) {
        const Var *v = env ? env_find(env, n->name) : NULL;
        if (v && v->bound) snprintf(res, rs, "%s(%g)", n->name, v->value);
        else               snprintf(res, rs, "%s", n->name);
        return;
    }
    char l[96] = "", r[96] = "";
    tac_rec(n->left, env, sb, temp, l, sizeof l);
    if (n->right) tac_rec(n->right, env, sb, temp, r, sizeof r);
    int t = ++*temp;
    if (n->right) sb_printf(sb, "t%d = %s %s %s\n", t, l, n->op, r);
    else          sb_printf(sb, "t%d = !%s\n", t, l);
    snprintf(res, rs, "t%d", t);
}
void ast_gen_tac(const Node *n, const Env *env, StrBuf *sb) {
    if (!n) return;
    int temp = 0;
    char res[96];
    tac_rec(n, env, sb, &temp, res, sizeof res);
    sb_printf(sb, "RESULT %s\n", res);
}

/* ------------------------------------------------------------- stack VM */
static OpCode opcode_for(const char *op) {
    if (!strcmp(op, "&&")) return OP_AND;
    if (!strcmp(op, "||")) return OP_OR;
    if (!strcmp(op, "!"))  return OP_NOT;
    if (!strcmp(op, "<"))  return OP_CMP_LT;
    if (!strcmp(op, ">"))  return OP_CMP_GT;
    if (!strcmp(op, "<=")) return OP_CMP_LE;
    if (!strcmp(op, ">=")) return OP_CMP_GE;
    if (!strcmp(op, "==")) return OP_CMP_EQ;
    return OP_CMP_NE;
}
static void vm_rec(const Node *n, Instr *prog, int *k) {      /* post-order emit */
    if (!n) return;
    if (n->kind == N_NUM)       { prog[*k].op = OP_PUSH_VAL;  prog[*k].val = n->num; (*k)++; return; }
    if (n->kind == N_COND)      { prog[*k].op = OP_LOAD_COND; snprintf(prog[*k].name, sizeof prog[*k].name, "%s", n->name); (*k)++; return; }
    vm_rec(n->left, prog, k);
    vm_rec(n->right, prog, k);
    prog[*k].op = opcode_for(n->op);
    (*k)++;
}
Instr *vm_compile(const Node *root, int *n_out) {
    int cap = ast_count(root) + 1;
    Instr *prog = (Instr *)calloc((size_t)cap, sizeof *prog);
    if (!prog) { fprintf(stderr, "out of memory\n"); exit(1); }
    int k = 0;
    vm_rec(root, prog, &k);
    prog[k++].op = OP_HALT;
    *n_out = k;
    return prog;
}
static const char *OPNAMES[] = { "LOAD_COND", "PUSH_VAL", "CMP_LT", "CMP_GT", "CMP_LE", "CMP_GE",
                                 "CMP_EQ", "CMP_NE", "AND_COND", "OR_COND", "NOT_COND", "HALT" };
void vm_listing(const Instr *prog, int n, const Env *env, StrBuf *sb) {
    for (int i = 0; i < n; i++) {
        if (prog[i].op == OP_LOAD_COND) {
            const Var *v = env ? env_find(env, prog[i].name) : NULL;
            if (v && v->bound) sb_printf(sb, "%s %s [%g]\n", OPNAMES[prog[i].op], prog[i].name, v->value);
            else               sb_printf(sb, "%s %s\n", OPNAMES[prog[i].op], prog[i].name);
        } else if (prog[i].op == OP_PUSH_VAL) {
            sb_printf(sb, "%s %g\n", OPNAMES[prog[i].op], prog[i].val);
        } else {
            sb_printf(sb, "%s\n", OPNAMES[prog[i].op]);
        }
    }
}
int vm_run(const Instr *prog, int n, const Env *env, double *out, AstError *err) {
    if (err) { err->ok = 1; err->msg[0] = '\0'; err->pos = -1; }
    double *st = (double *)malloc((size_t)(n + 1) * sizeof *st);
    if (!st) { fprintf(stderr, "out of memory\n"); exit(1); }
    int sp = 0, ok = 1;
    for (int i = 0; i < n && ok; i++) {
        switch (prog[i].op) {
        case OP_PUSH_VAL: st[sp++] = prog[i].val; break;
        case OP_LOAD_COND: {
            const Var *v = env_find(env, prog[i].name);
            if (!v || !v->bound) { ok = eval_fail(err, "condition '%s' has no value (unbound)", prog[i].name); break; }
            st[sp++] = v->value;
            break;
        }
        case OP_NOT:
            if (sp < 1) { ok = eval_fail(err, "VM stack underflow at %s", "NOT_COND"); break; }
            st[sp - 1] = (st[sp - 1] == 0);
            break;
        case OP_HALT: break;
        default: {
            static const char *sym[] = { 0, 0, "<", ">", "<=", ">=", "==", "!=", "&&", "||" };
            if (sp < 2) { ok = eval_fail(err, "VM stack underflow at %s", OPNAMES[prog[i].op]); break; }
            st[sp - 2] = apply_binary(sym[prog[i].op], st[sp - 2], st[sp - 1]);
            sp--;
        }
        }
    }
    if (ok && sp != 1) ok = eval_fail(err, "VM finished with %s values on the stack (expected 1)", sp ? "extra" : "no");
    if (ok) *out = st[0];
    free(st);
    return ok;
}
