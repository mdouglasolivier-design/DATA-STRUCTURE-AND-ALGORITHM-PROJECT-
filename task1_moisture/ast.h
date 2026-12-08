/*
 * ast.h - Moisture Rule Compiler: Binary Expression Tree (AST) API.
 *
 * A rule such as  (moisture < 35 || dry_soil == 1) && !soil_wet  is stored as
 * a binary tree: leaves are numbers or condition names, internal nodes are
 * operators (&&, ||, !, <, >, <=, >=, ==, !=).  '!' is unary (left child only).
 */
#ifndef AST_H
#define AST_H

#include "strbuf.h"

typedef enum { N_NUM, N_COND, N_OP } NodeKind;

typedef struct Node {
    NodeKind     kind;
    char         op[3];      /* "&&" "||" "!" "<" ">" "<=" ">=" "==" "!=" */
    double       num;        /* value when kind == N_NUM                   */
    char         name[32];   /* condition name when kind == N_COND         */
    struct Node *left, *right;
} Node;

/* ---- node constructors / destructor ---------------------------------- */
Node *ast_num(double v);
Node *ast_cond(const char *name);
Node *ast_op(const char *op, Node *l, Node *r);   /* r == NULL => unary    */
void  ast_destroy(Node *root);                    /* frees whole tree      */

/* ---- environment (symbol table of known condition names) ------------- */
#define MAX_VARS 16
typedef struct { char name[32]; double value; int bound; } Var;
typedef struct { Var vars[MAX_VARS]; int count; } Env;

void env_init_known(Env *e);                      /* moisture, dry_soil, soil_wet (unbound) */
int  env_is_known(const Env *e, const char *name);
int  env_set(Env *e, const char *name, double v); /* 0 if name unknown */
int  env_parse_assignments(Env *e, const char *text, char *err, size_t errsz);

/* ---- errors ------------------------------------------------------------ */
typedef struct { int ok; char msg[160]; int pos; } AstError;  /* pos = 0-based column or -1 */

/* ---- front end --------------------------------------------------------- */
Node *ast_parse(const char *src, const Env *known, AstError *err);

/* ---- evaluation -------------------------------------------------------- */
int ast_eval(const Node *n, const Env *env, double *out, AstError *err);

/* ---- traversals / metrics --------------------------------------------- */
void ast_preorder(const Node *n, StrBuf *sb);
void ast_inorder(const Node *n, StrBuf *sb);
void ast_postorder(const Node *n, StrBuf *sb);
int  ast_count(const Node *n);
int  ast_height(const Node *n);                   /* levels: single node = 1 */
void ast_print_tree(const Node *n, StrBuf *sb);

/* ---- code generation --------------------------------------------------- */
void ast_gen_tac(const Node *n, const Env *env, StrBuf *sb);

typedef enum {
    OP_LOAD_COND, OP_PUSH_VAL,
    OP_CMP_LT, OP_CMP_GT, OP_CMP_LE, OP_CMP_GE, OP_CMP_EQ, OP_CMP_NE,
    OP_AND, OP_OR, OP_NOT, OP_HALT
} OpCode;
typedef struct { OpCode op; char name[32]; double val; } Instr;

Instr *vm_compile(const Node *root, int *n_out);  /* caller frees */
void   vm_listing(const Instr *prog, int n, const Env *env, StrBuf *sb);
int    vm_run(const Instr *prog, int n, const Env *env, double *out, AstError *err);

#endif
