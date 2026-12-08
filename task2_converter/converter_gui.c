
#include <gtk/gtk.h>
#include <string.h>
#include "expr.h"

typedef struct {
    GtkWidget *infix, *values, *pfin, *postfix, *prefix, *result, *steps;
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
static void show_error(App *a, const ExprError *e, const char *src) {
    char line[260];
    snprintf(line, sizeof line, "ERROR [%s]: %s", err_name(e->code), e->msg);
    set_result(a, line, "err");
    StrBuf sb; sb_init(&sb);
    sb_printf(&sb, "[%s]\n%s\n", err_name(e->code), e->msg);
    if (src && e->pos >= 0) sb_printf(&sb, "\n%s\n%*s^ position %d\n", src, e->pos, "", e->pos + 1);
    set_text(a->steps, sb.data);
    sb_free(&sb);
}

/* Convert: tokenize -> postfix -> prefix, with both stack traces. Returns 1 on success. */
static int do_convert(App *a, TokenList *pf_out) {
    const char *src = gtk_entry_get_text(GTK_ENTRY(a->infix));
    gtk_entry_set_text(GTK_ENTRY(a->postfix), "");
    gtk_entry_set_text(GTK_ENTRY(a->prefix), "");
    set_result(a, "", NULL);
    TokenList in, pf, pre;
    ExprError e;
    StrBuf tr, s;
    sb_init(&tr); sb_init(&s);
    int good = 0;
    if (!tokenize_infix(src, &in, &e) ||
        !(sb_printf(&tr, "--- Infix to Postfix ---\n"), infix_to_postfix(&in, &pf, &tr, &e))) {
        show_error(a, &e, src);
        goto done;
    }
    tokens_to_string(&pf, &s);
    gtk_entry_set_text(GTK_ENTRY(a->postfix), s.data);
    sb_printf(&tr, "\n--- Infix to Prefix ---\n");
    if (!infix_to_prefix(&in, &pre, &tr, &e)) { show_error(a, &e, src); goto done; }
    sb_clear(&s);
    tokens_to_string(&pre, &s);
    gtk_entry_set_text(GTK_ENTRY(a->prefix), s.data);
    set_text(a->steps, tr.data);
    set_result(a, "converted OK - press Evaluate", "ok");
    if (pf_out) *pf_out = pf;
    good = 1;
done:
    sb_free(&tr); sb_free(&s);
    return good;
}

static void on_convert(GtkButton *b, gpointer d) { (void)b; do_convert((App *)d, NULL); }

/* Evaluate: the "Postfix to evaluate" box if filled, otherwise the converted infix. */
static void on_evaluate(GtkButton *b, gpointer d) {
    (void)b;
    App *a = (App *)d;
    const char *pfin = gtk_entry_get_text(GTK_ENTRY(a->pfin));
    TokenList pf;
    ExprError e;
    VarTable vt;
    var_init(&vt);
    if (!var_parse(&vt, gtk_entry_get_text(GTK_ENTRY(a->values)), &e)) { show_error(a, &e, NULL); return; }
    char label[200];
    if (pfin[0]) {
        if (!tokenize_postfix(pfin, &pf, &e)) { show_error(a, &e, pfin); return; }
        snprintf(label, sizeof label, "(eval of postfix: %s)", pfin);
    } else {
        if (!do_convert(a, &pf)) return;
        snprintf(label, sizeof label, "(eval of converted infix)");
    }
    StrBuf tr; sb_init(&tr);
    sb_printf(&tr, "--- Postfix evaluation ---\n");
    double r;
    if (!eval_postfix(&pf, &vt, &r, &tr, &e)) {
        show_error(a, &e, pfin[0] ? pfin : NULL);
        StrBuf all; sb_init(&all);
        sb_printf(&all, "%s\n[%s] %s\n", tr.data, err_name(e.code), e.msg);   /* keep the steps up to the failure */
        set_text(a->steps, all.data);
        sb_free(&all);
    } else {
        char out[260];
        snprintf(out, sizeof out, "%g   %s", r, label);
        set_result(a, out, "ok");
        set_text(a->steps, tr.data);
    }
    sb_free(&tr);
}

static void on_clear(GtkButton *b, gpointer d) {
    (void)b;
    App *a = (App *)d;
    gtk_entry_set_text(GTK_ENTRY(a->infix), "");
    gtk_entry_set_text(GTK_ENTRY(a->values), "");
    gtk_entry_set_text(GTK_ENTRY(a->pfin), "");
    gtk_entry_set_text(GTK_ENTRY(a->postfix), "");
    gtk_entry_set_text(GTK_ENTRY(a->prefix), "");
    set_result(a, "", NULL);
    set_text(a->steps, "");
}

static GtkWidget *row(GtkGrid *g, int r, const char *text, GtkWidget *field) {
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_set_size_request(l, 150, -1);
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
    gtk_window_set_title(GTK_WINDOW(win), "Infix to Postfix / Prefix Converter");
    gtk_window_set_default_size(GTK_WINDOW(win), 900, 760);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);
    gtk_container_add(GTK_CONTAINER(win), vbox);

    GtkWidget *title = gtk_label_new("Infix to Postfix / Prefix Converter");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "title");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);

    GtkWidget *gridw = gtk_grid_new();
    GtkGrid *g = GTK_GRID(gridw);
    gtk_grid_set_row_spacing(g, 6);
    gtk_grid_set_column_spacing(g, 6);
    app.infix  = row(g, 0, "Infix expression:", gtk_entry_new());
    app.values = row(g, 1, "Values (optional):", gtk_entry_new());
    app.pfin   = row(g, 2, "Postfix to evaluate:", gtk_entry_new());

    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(bb), TRUE);
    GtkWidget *b1 = gtk_button_new_with_label("Convert");
    GtkWidget *b2 = gtk_button_new_with_label("Evaluate");
    GtkWidget *b3 = gtk_button_new_with_label("Clear");
    gtk_box_pack_start(GTK_BOX(bb), b1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bb), b2, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bb), b3, TRUE, TRUE, 0);
    gtk_grid_attach(g, bb, 1, 3, 1, 1);

    app.postfix = row(g, 4, "Postfix:", output_entry());
    app.prefix  = row(g, 5, "Prefix:",  output_entry());
    app.result  = row(g, 6, "Result:",  output_entry());
    gtk_box_pack_start(GTK_BOX(vbox), gridw, FALSE, FALSE, 0);

    GtkWidget *t = gtk_label_new("Stack steps");
    gtk_label_set_xalign(GTK_LABEL(t), 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(t), "pane-title");
    gtk_box_pack_start(GTK_BOX(vbox), t, FALSE, FALSE, 0);
    app.steps = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.steps), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.steps), 8);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(sw), app.steps);
    gtk_box_pack_start(GTK_BOX(vbox), sw, TRUE, TRUE, 0);

    g_signal_connect(b1, "clicked", G_CALLBACK(on_convert), &app);
    g_signal_connect(b2, "clicked", G_CALLBACK(on_evaluate), &app);
    g_signal_connect(b3, "clicked", G_CALLBACK(on_clear), &app);
    g_signal_connect(app.infix, "activate", G_CALLBACK(on_convert), &app);

    gtk_entry_set_text(GTK_ENTRY(app.infix), "(A + B) * C - D / E");
    gtk_entry_set_text(GTK_ENTRY(app.values), "A=5, B=3, C=2, D=8, E=4");
    gtk_entry_set_text(GTK_ENTRY(app.pfin), "8 4 2 * + 6 -");

    gtk_widget_show_all(win);
    if (shot_path) {
        do_convert(&app, NULL);
        on_evaluate(NULL, &app);
        g_timeout_add(900, take_shot, win);
    }
    gtk_main();
    return 0;
}
