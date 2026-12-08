/*
 * moisture_gui.c - GTK3 front end for the Moisture Rule Compiler.
 * Layout follows the assignment screenshot: rule/values rows, three buttons,
 * traversal + result rows, then the AST pane and the TAC / Stack-VM pane.
 *   ./moisture_gui                       interactive
 *   ./moisture_gui --shot out.png        fill sample data, save a screenshot, quit
 */
#include <gtk/gtk.h>
#include <string.h>
#include "ast.h"

typedef struct {
    GtkWidget *rule, *values, *pre, *in, *post, *info, *result, *tree, *code;
    Node *root;
} App;

static const char *CSS =
    "window { background: #f3f4f8; }"
    ".title { background: #e3e5ec; padding: 9px; font-weight: bold; }"
    ".rowlabel { background: #e3e5ec; padding: 7px 10px; }"
    ".pane-title { background: #e3e5ec; padding: 5px 10px; font-size: 9pt; }"
    ".err { color: #b00020; font-weight: bold; }"
    ".ok { color: #1b6e2d; font-weight: bold; }"
    "textview { font-family: monospace; font-size: 10pt; }";

static void set_text(GtkWidget *tv, const char *s) {
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv)), s, -1);
}
static void set_result(App *a, const char *text, const char *cls) {
    GtkStyleContext *c = gtk_widget_get_style_context(a->result);
    gtk_style_context_remove_class(c, "err");
    gtk_style_context_remove_class(c, "ok");
    if (cls) gtk_style_context_add_class(c, cls);
    gtk_entry_set_text(GTK_ENTRY(a->result), text);
}
static void clear_outputs(App *a) {
    gtk_entry_set_text(GTK_ENTRY(a->pre), "");
    gtk_entry_set_text(GTK_ENTRY(a->in), "");
    gtk_entry_set_text(GTK_ENTRY(a->post), "");
    gtk_entry_set_text(GTK_ENTRY(a->info), "");
    set_result(a, "", NULL);
    set_text(a->tree, "");
    set_text(a->code, "");
}
static void show_error(App *a, const char *src, const AstError *err, const char *kind) {
    char line[300];
    snprintf(line, sizeof line, "ERROR: %s", err->msg);
    set_result(a, line, "err");
    StrBuf sb; sb_init(&sb);
    sb_printf(&sb, "%s\n%s\n", kind, err->msg);
    if (err->pos >= 0) sb_printf(&sb, "\n%s\n%*s^ position %d\n", src, err->pos, "", err->pos + 1);
    set_text(a->tree, sb.data);
    sb_free(&sb);
}

static void refresh_code(App *a, const Env *env) {
    StrBuf sb; sb_init(&sb);
    ast_gen_tac(a->root, env, &sb);
    sb_printf(&sb, "\n");
    int n; Instr *prog = vm_compile(a->root, &n);
    vm_listing(prog, n, env, &sb);
    free(prog);
    set_text(a->code, sb.data);
    sb_free(&sb);
}

static int do_compile(App *a) {
    clear_outputs(a);
    ast_destroy(a->root);                 /* release the previous tree before building a new one */
    a->root = NULL;
    const char *src = gtk_entry_get_text(GTK_ENTRY(a->rule));
    Env known; env_init_known(&known);
    AstError err;
    Node *r = ast_parse(src, &known, &err);
    if (!r) { show_error(a, src, &err, "Compile failed"); return 0; }
    a->root = r;
    StrBuf pre, in, post, tree;
    sb_init(&pre); sb_init(&in); sb_init(&post); sb_init(&tree);
    ast_preorder(r, &pre); ast_inorder(r, &in); ast_postorder(r, &post); ast_print_tree(r, &tree);
    gtk_entry_set_text(GTK_ENTRY(a->pre), pre.data);
    gtk_entry_set_text(GTK_ENTRY(a->in), in.data);
    gtk_entry_set_text(GTK_ENTRY(a->post), post.data);
    char info[96];
    snprintf(info, sizeof info, "nodes = %d, height = %d", ast_count(r), ast_height(r));
    gtk_entry_set_text(GTK_ENTRY(a->info), info);
    set_text(a->tree, tree.data);
    Env blank = known;
    refresh_code(a, &blank);
    set_result(a, "compiled OK - press Evaluate", "ok");
    sb_free(&pre); sb_free(&in); sb_free(&post); sb_free(&tree);
    return 1;
}

static void on_compile(GtkButton *b, gpointer d) { (void)b; do_compile((App *)d); }

static void on_evaluate(GtkButton *b, gpointer d) {
    (void)b;
    App *a = (App *)d;
    if (!do_compile(a)) return;
    Env env; env_init_known(&env);
    char msg[160];
    if (!env_parse_assignments(&env, gtk_entry_get_text(GTK_ENTRY(a->values)), msg, sizeof msg)) {
        AstError e = { 0, "", -1 };
        snprintf(e.msg, sizeof e.msg, "%s", msg);
        show_error(a, "", &e, "Bad values");
        return;
    }
    double r; AstError err;
    if (!ast_eval(a->root, &env, &r, &err)) { show_error(a, gtk_entry_get_text(GTK_ENTRY(a->rule)), &err, "Evaluation failed"); return; }
    char out[48];
    snprintf(out, sizeof out, "%d (%s)", r != 0, r != 0 ? "TRUE" : "FALSE");
    set_result(a, out, "ok");
    refresh_code(a, &env);
}

static void on_clear(GtkButton *b, gpointer d) {
    (void)b;
    App *a = (App *)d;
    ast_destroy(a->root);
    a->root = NULL;
    gtk_entry_set_text(GTK_ENTRY(a->rule), "");
    gtk_entry_set_text(GTK_ENTRY(a->values), "");
    clear_outputs(a);
}

static void on_destroy(GtkWidget *w, gpointer d) { (void)w; ast_destroy(((App *)d)->root); gtk_main_quit(); }

static GtkWidget *row(GtkGrid *g, int r, const char *text, GtkWidget *field) {
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_set_size_request(l, 120, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "rowlabel");
    gtk_widget_set_hexpand(field, TRUE);
    gtk_grid_attach(g, l, 0, r, 1, 1);
    gtk_grid_attach(g, field, 1, r, 1, 1);
    return field;
}
static GtkWidget *output_entry(void) {
    GtkWidget *e = gtk_entry_new();
    gtk_editable_set_editable(GTK_EDITABLE(e), FALSE);
    return e;
}
static GtkWidget *pane(const char *title, GtkWidget **tv_out) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *t = gtk_label_new(title);
    gtk_widget_set_halign(t, GTK_ALIGN_FILL);
    gtk_label_set_xalign(GTK_LABEL(t), 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(t), "pane-title");
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 8);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_box_pack_start(GTK_BOX(box), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), sw, TRUE, TRUE, 0);
    *tv_out = tv;
    return box;
}

static const char *shot_path = NULL;
static gboolean take_shot(gpointer w) {
    GdkWindow *gw = gtk_widget_get_window(GTK_WIDGET(w));
    GdkPixbuf *pb = gdk_pixbuf_get_from_window(gw, 0, 0, gdk_window_get_width(gw), gdk_window_get_height(gw));
    if (pb) { gdk_pixbuf_save(pb, shot_path, "png", NULL, NULL); g_object_unref(pb); }
    gtk_main_quit();
    return FALSE;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--shot")) shot_path = argv[i + 1];

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    App app; memset(&app, 0, sizeof app);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Moisture Rule Compiler (Binary Tree AST)");
    gtk_window_set_default_size(GTK_WINDOW(win), 900, 780);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), &app);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);
    gtk_container_add(GTK_CONTAINER(win), vbox);

    GtkWidget *title = gtk_label_new("Moisture Rule Compiler (Binary Tree AST)");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "title");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);

    GtkWidget *gridw = gtk_grid_new();
    GtkGrid *g = GTK_GRID(gridw);
    gtk_grid_set_row_spacing(g, 6);
    gtk_grid_set_column_spacing(g, 6);
    app.rule   = row(g, 0, "Moisture Rule:", gtk_entry_new());
    app.values = row(g, 1, "Values (opt):", gtk_entry_new());

    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(bb), TRUE);
    GtkWidget *b1 = gtk_button_new_with_label("Compile AST");
    GtkWidget *b2 = gtk_button_new_with_label("Evaluate");
    GtkWidget *b3 = gtk_button_new_with_label("Clear");
    gtk_box_pack_start(GTK_BOX(bb), b1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bb), b2, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bb), b3, TRUE, TRUE, 0);
    gtk_grid_attach(g, bb, 1, 2, 1, 1);

    app.pre    = row(g, 3, "Pre-order:",  output_entry());
    app.in     = row(g, 4, "In-order:",   output_entry());
    app.post   = row(g, 5, "Post-order:", output_entry());
    app.info   = row(g, 6, "Tree size:",  output_entry());
    app.result = row(g, 7, "Result:",     output_entry());
    gtk_box_pack_start(GTK_BOX(vbox), gridw, FALSE, FALSE, 0);

    GtkWidget *panes = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(panes), TRUE);
    gtk_box_pack_start(GTK_BOX(panes), pane("Moisture AST Binary Tree", &app.tree), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(panes), pane("TAC / Stack VM Output", &app.code), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), panes, TRUE, TRUE, 0);

    g_signal_connect(b1, "clicked", G_CALLBACK(on_compile), &app);
    g_signal_connect(b2, "clicked", G_CALLBACK(on_evaluate), &app);
    g_signal_connect(b3, "clicked", G_CALLBACK(on_clear), &app);
    g_signal_connect(app.rule, "activate", G_CALLBACK(on_compile), &app);
    g_signal_connect(app.values, "activate", G_CALLBACK(on_evaluate), &app);

    /* default sample: the irrigation rule of Question 1(a) and the values of 1(c) */
    gtk_entry_set_text(GTK_ENTRY(app.rule), "(moisture < 35 || dry_soil == 1) && !soil_wet");
    gtk_entry_set_text(GTK_ENTRY(app.values), "moisture=32, dry_soil=0, soil_wet=0");

    gtk_widget_show_all(win);
    if (shot_path) {
        on_evaluate(NULL, &app);
        g_timeout_add(900, take_shot, win);
    }
    gtk_main();
    return 0;
}
