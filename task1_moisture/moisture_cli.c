/*
 * moisture_cli.c - console driver answering Task 1 (a)-(e).
 *   ./moisture_cli                       -> full demo of parts a-e
 *   ./moisture_cli "rule" "moisture=32,dry_soil=0,soil_wet=0"
 */
#include <stdio.h>
#include <string.h>
#include "ast.h"

static void print_error(const char *src, const AstError *err) {
    printf("  ERROR: %s\n", err->msg);
    if (err->pos >= 0) {
        printf("    %s\n    %*s^ (position %d)\n", src, err->pos, "", err->pos + 1);
    }
}

/* Part (a): the irrigation tree is built by hand, node by node. */
static Node *build_irrigation_tree(void) {
    return ast_op("&&",
             ast_op("||",
               ast_op("<",  ast_cond("moisture"), ast_num(35)),
               ast_op("==", ast_cond("dry_soil"), ast_num(1))),
             ast_op("!", ast_cond("soil_wet"), NULL));
}

static void show_orders(const Node *root) {
    StrBuf pre, in, post;
    sb_init(&pre); sb_init(&in); sb_init(&post);
    ast_preorder(root, &pre);
    ast_inorder(root, &in);
    ast_postorder(root, &post);
    printf("  Pre-order : %s\n  In-order  : %s\n  Post-order: %s\n", pre.data, in.data, post.data);
    sb_free(&pre); sb_free(&in); sb_free(&post);
}

static void run_rule(const char *src, const char *values) {
    Env known, env;
    env_init_known(&known);
    env_init_known(&env);
    AstError err;
    printf("Rule: %s\n", src);
    Node *root = ast_parse(src, &known, &err);
    if (!root) { print_error(src, &err); return; }
    char msg[160];
    if (!env_parse_assignments(&env, values, msg, sizeof msg)) { printf("  ERROR: %s\n", msg); ast_destroy(root); return; }
    StrBuf sb; sb_init(&sb);
    ast_print_tree(root, &sb);
    printf("%s", sb.data);
    sb_clear(&sb); show_orders(root); sb_free(&sb);
    double r;
    if (ast_eval(root, &env, &r, &err)) printf("  Result: %d (%s)\n", r != 0, r != 0 ? "TRUE" : "FALSE");
    else print_error(src, &err);
    printf("  Nodes: %d, Height: %d\n", ast_count(root), ast_height(root));
    ast_destroy(root);
}

int main(int argc, char **argv) {
    if (argc >= 2) { run_rule(argv[1], argc >= 3 ? argv[2] : ""); return 0; }

    Env env;
    AstError err;
    StrBuf sb;
    sb_init(&sb);

    printf("=== (a) Build the binary expression tree ===\n");
    printf("Rule: (moisture < 35 || dry_soil == 1) && !soil_wet\n");
    Node *root = build_irrigation_tree();
    ast_print_tree(root, &sb);
    printf("%s\n", sb.data);

    printf("=== (b) Traversals ===\n");
    show_orders(root);

    printf("\n=== (c) Evaluate: moisture=32, dry_soil=0, soil_wet=0 ===\n");
    env_init_known(&env);
    env_set(&env, "moisture", 32); env_set(&env, "dry_soil", 0); env_set(&env, "soil_wet", 0);
    double r;
    if (ast_eval(root, &env, &r, &err))
        printf("  Irrigation needed: %s (%d)\n", r != 0 ? "TRUE" : "FALSE", r != 0);
    sb_clear(&sb);
    ast_gen_tac(root, &env, &sb);
    printf("  --- Three-address code ---\n%s", sb.data);
    int n; Instr *prog = vm_compile(root, &n);
    sb_clear(&sb);
    vm_listing(prog, n, &env, &sb);
    printf("  --- Stack VM program ---\n%s", sb.data);
    if (vm_run(prog, n, &env, &r, &err)) printf("  VM result: %d\n", r != 0);
    free(prog);

    printf("\n=== (d) Node count and height ===\n");
    printf("  Total nodes: %d\n  Height     : %d levels (%d edges)\n",
           ast_count(root), ast_height(root), ast_height(root) - 1);

    ast_destroy(root);   /* every node was malloc'ed: free them all */
    sb_free(&sb);

    printf("\n=== (e) Invalid input handling ===\n");
    Env known;
    env_init_known(&known);
    const char *bad[] = {
        "(moisture < 35",              /* missing ')'            */
        "rain_level > 5",              /* unrecognized name      */
        "moisture < 35 &&",            /* dangling operator      */
        "moisture < 35 ) || dry_soil", /* unmatched ')'          */
        "moisture = 35",               /* '=' instead of '=='    */
        "moisture & dry_soil",         /* single '&'             */
        "moisture @ 5",                /* illegal character      */
        ""                             /* empty rule             */
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        printf("Rule: \"%s\"\n", bad[i]);
        Node *t = ast_parse(bad[i], &known, &err);
        if (t) { printf("  (unexpectedly accepted)\n"); ast_destroy(t); }
        else print_error(bad[i], &err);
    }
    /* Unbound value at evaluation time: soil_wet was never given a value. */
    printf("Rule: \"(moisture < 35 || dry_soil == 1) && !soil_wet\" with only moisture=32\n");
    Env partial; env_init_known(&partial); env_set(&partial, "moisture", 32);
    root = ast_parse("(moisture < 35 || dry_soil == 1) && !soil_wet", &known, &err);
    if (!ast_eval(root, &partial, &r, &err)) print_error("", &err);
    ast_destroy(root);
    return 0;
}
