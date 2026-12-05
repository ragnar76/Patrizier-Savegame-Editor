/*
 * main_gtk.c - GTK3-Oberflaeche fuer den Patrizier-Savegame-Editor
 *
 * Die komplette Logik zum Lesen/Schreiben des Savegames steckt in
 * patrizier.c. Diese Datei enthaelt nur die Oberflaeche und kann spaeter
 * durch eine GEM-Oberflaeche fuer den Atari ersetzt werden.
 */
#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

#include "patrizier.h"

typedef struct {
    PsdSave   save;
    gboolean  loaded, dirty, updating;
    char     *path;

    GtkWidget *window, *notebook, *status, *btn_save, *btn_saveas;

    /* Reiter Spieler */
    GtkWidget *ent_first, *ent_last, *spin_kontor;

    /* Reiter Schiffe */
    GtkListStore *ship_store;
    GtkWidget *ship_view, *combo_filter, *ship_detail;
    GtkWidget *ent_sname, *lbl_pos, *spin_cash, *spin_cap, *spin_cond, *lbl_sum;
    GtkWidget *spin_goods[PSD_GOODS_COUNT];
    int        cur_ship;

    /* Reiter Staedte */
    GtkWidget *combo_city, *lbl_guild;
    GtkWidget *spin_stock[PSD_GOODS_COUNT];
    GtkWidget *spin_kstock[PSD_GOODS_COUNT];
    int        cur_city;
} App;

enum { COL_IDX, COL_NAME, COL_OWNER, COL_CAP, COL_COND, COL_LOC, N_COLS };

/* Auswahl der Schiffsliste (Reihenfolge = Eintraege in combo_filter) */
enum { FILTER_OWN, FILTER_IN_USE, FILTER_ALL };

/* ------------------------------------------------------------------ */
/* Hilfsfunktionen                                                     */
/* ------------------------------------------------------------------ */

static void set_status(App *a, const char *fmt, ...) G_GNUC_PRINTF(2, 3);
static void set_status(App *a, const char *fmt, ...)
{
    va_list ap;
    char *msg;
    va_start(ap, fmt);
    msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    gtk_label_set_text(GTK_LABEL(a->status), msg);
    g_free(msg);
}

static void update_title(App *a)
{
    char *base = a->path ? g_path_get_basename(a->path) : g_strdup("(keine Datei)");
    char *t = g_strdup_printf("%sPatrizier Savegame-Editor \xE2\x80\x93 %s",
                              a->dirty ? "* " : "", base);
    gtk_window_set_title(GTK_WINDOW(a->window), t);
    g_free(t);
    g_free(base);
}

static void set_dirty(App *a, gboolean d)
{
    a->dirty = d;
    update_title(a);
}

static GtkWidget *make_spin(double min, double max)
{
    GtkWidget *s = gtk_spin_button_new_with_range(min, max, 1);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(s), TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(s), 10);
    gtk_entry_set_alignment(GTK_ENTRY(s), 1.0f);
    return s;
}

static GtkWidget *make_label(const char *text)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    return l;
}

/*
 * Wert in ein Eingabefeld setzen, ohne ihn zu kappen: Liegt der geladene
 * Wert ausserhalb [lo, hi], wird der Bereich bis zu diesem Wert erweitert.
 * Sonst wuerde die Anzeige einen falschen Wert zeigen.
 */
static void spin_show(GtkWidget *w, double v, double lo, double hi)
{
    GtkSpinButton *sp = GTK_SPIN_BUTTON(w);
    gtk_spin_button_set_range(sp, v < lo ? v : lo, v > hi ? v : hi);
    gtk_spin_button_set_value(sp, v);
}

/* Stadtname zu einem Index; ungueltige Indizes nicht auf 0..15 falten */
static void city_label(App *a, unsigned idx, char *out, size_t outsz)
{
    if (idx < (unsigned)PSD_CITY_COUNT)
        psd_city_name(&a->save, (int)idx, out, outsz);
    else
        g_snprintf(out, outsz, "? (%u)", idx);
}

/* Hinweis, wenn Zeichen nicht in den Atari-Zeichensatz passen */
static void report_replaced(App *a, int n)
{
    if (n > 0)
        set_status(a, "Hinweis: %d Zeichen gibt es im Atari-Zeichensatz nicht, "
                      "sie wurden als \"?\" gespeichert.", n);
}

static void flush_focus_spin(App *a)
{
    GtkWidget *f = gtk_window_get_focus(GTK_WINDOW(a->window));
    if (f && GTK_IS_SPIN_BUTTON(f))
        gtk_spin_button_update(GTK_SPIN_BUTTON(f));
}

/* ------------------------------------------------------------------ */
/* Reiter Spieler                                                      */
/* ------------------------------------------------------------------ */

static void fill_player_tab(App *a)
{
    char buf[64];
    a->updating = TRUE;
    psd_player_first(&a->save, PSD_HUMAN_PLAYER, buf, sizeof buf);
    gtk_entry_set_text(GTK_ENTRY(a->ent_first), buf);
    psd_player_last(&a->save, PSD_HUMAN_PLAYER, buf, sizeof buf);
    gtk_entry_set_text(GTK_ENTRY(a->ent_last), buf);
    spin_show(a->spin_kontor, (double)psd_kontor_get(&a->save),
              (double)PSD_KONTOR_UI_MIN, (double)PSD_KONTOR_UI_MAX);
    a->updating = FALSE;
}

static void on_first_changed(GtkEditable *e, gpointer data)
{
    App *a = data;
    if (a->updating || !a->loaded) return;
    report_replaced(a, psd_player_set_first(&a->save, PSD_HUMAN_PLAYER,
                                            gtk_entry_get_text(GTK_ENTRY(e))));
    set_dirty(a, TRUE);
}

static void on_last_changed(GtkEditable *e, gpointer data)
{
    App *a = data;
    if (a->updating || !a->loaded) return;
    report_replaced(a, psd_player_set_last(&a->save, PSD_HUMAN_PLAYER,
                                           gtk_entry_get_text(GTK_ENTRY(e))));
    set_dirty(a, TRUE);
}

static void on_kontor_changed(GtkSpinButton *s, gpointer data)
{
    App *a = data;
    if (a->updating || !a->loaded) return;
    psd_kontor_set(&a->save, (int32_t)gtk_spin_button_get_value_as_int(s));
    set_dirty(a, TRUE);
}

static GtkWidget *build_player_tab(App *a)
{
    GtkWidget *grid = gtk_grid_new();
    GtkWidget *note;
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 16);

    a->ent_first = gtk_entry_new();
    a->ent_last  = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(a->ent_first), PSD_PLAYER_NAMEBUF - 1);
    gtk_entry_set_max_length(GTK_ENTRY(a->ent_last),  PSD_PLAYER_NAMEBUF - 1);
    a->spin_kontor = make_spin((double)PSD_KONTOR_UI_MIN, (double)PSD_KONTOR_UI_MAX);

    gtk_grid_attach(GTK_GRID(grid), make_label("Vorname:"),  0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->ent_first,            1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Nachname:"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->ent_last,             1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Kontor-Guthaben:"), 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->spin_kontor,          1, 2, 1, 1);

    note = make_label("Namen: bis zu 11 Zeichen. Das Kontor-Guthaben kann negativ "
                      "sein (Schulden).\nBargeld der Schiffe und Waren stehen im "
                      "Reiter \xE2\x80\x9ESchiffe\xE2\x80\x9C.");
    gtk_grid_attach(GTK_GRID(grid), note, 0, 3, 2, 1);

    g_signal_connect(a->ent_first, "changed", G_CALLBACK(on_first_changed), a);
    g_signal_connect(a->ent_last,  "changed", G_CALLBACK(on_last_changed),  a);
    g_signal_connect(a->spin_kontor, "value-changed", G_CALLBACK(on_kontor_changed), a);
    return grid;
}

/* ------------------------------------------------------------------ */
/* Reiter Schiffe                                                      */
/* ------------------------------------------------------------------ */

static void ship_row_values(App *a, int idx, char *name, size_t nsz,
                            char *loc, size_t lsz)
{
    psd_ship_name(&a->save, idx, name, nsz);
    city_label(a, psd_ship_location(&a->save, idx), loc, lsz);
}

/* Besitzer als Nachname des Haendlers, "-" ohne Besitzer */
static void ship_owner_label(App *a, int idx, char *out, size_t outsz)
{
    int p = psd_ship_owner(&a->save, idx);
    if (p < 0)
        g_strlcpy(out, "-", outsz);
    else
        psd_player_last(&a->save, p, out, outsz);
}

static gboolean ship_visible(App *a, int idx)
{
    switch (gtk_combo_box_get_active(GTK_COMBO_BOX(a->combo_filter))) {
    case FILTER_ALL:    return TRUE;
    case FILTER_IN_USE: return psd_ship_in_use(&a->save, idx) != 0;
    default:            return psd_ship_is_human(&a->save, idx) != 0;
    }
}

static void rebuild_ship_list(App *a)
{
    int i, keep = a->cur_ship;
    GtkTreeIter it;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(a->ship_view));
    GtkTreeIter keep_it;
    gboolean have_keep = FALSE;

    a->updating = TRUE;
    gtk_list_store_clear(a->ship_store);
    for (i = 0; i < PSD_SHIP_COUNT; i++) {
        char name[64], loc[40], owner[40];
        if (!ship_visible(a, i)) continue;
        ship_row_values(a, i, name, sizeof name, loc, sizeof loc);
        ship_owner_label(a, i, owner, sizeof owner);
        gtk_list_store_append(a->ship_store, &it);
        gtk_list_store_set(a->ship_store, &it,
                           COL_IDX, i, COL_NAME, name, COL_OWNER, owner,
                           COL_CAP, (int)psd_ship_capacity(&a->save, i),
                           COL_COND, (int)psd_ship_condition(&a->save, i),
                           COL_LOC, loc, -1);
        if (i == keep) { keep_it = it; have_keep = TRUE; }
    }
    a->updating = FALSE;
    if (have_keep)
        gtk_tree_selection_select_iter(sel, &keep_it);
    else
        a->cur_ship = -1;   /* nicht mehr sichtbar -> nicht mehr bearbeitbar */
}

static void update_ship_row(App *a)
{
    GtkTreeIter it;
    GtkTreeModel *m;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(a->ship_view));
    char name[64], loc[40];
    if (a->cur_ship < 0 || !gtk_tree_selection_get_selected(sel, &m, &it)) return;
    ship_row_values(a, a->cur_ship, name, sizeof name, loc, sizeof loc);
    gtk_list_store_set(a->ship_store, &it,
                       COL_NAME, name,
                       COL_CAP, (int)psd_ship_capacity(&a->save, a->cur_ship),
                       COL_COND, (int)psd_ship_condition(&a->save, a->cur_ship),
                       COL_LOC, loc, -1);
}

static void update_load_sum(App *a)
{
    char *m, *detail;
    PsdShipSpace sp;
    if (a->cur_ship < 0) return;
    /* Laderaum so berechnen wie das Spiel (siehe psd_ship_space) */
    psd_ship_space(&a->save, a->cur_ship, &sp);
    detail = g_strdup_printf("Waren %d + Feld 0x20: %d + Feld 0x32: %d + "
                             "Besatzungszuschlag %d",
                             sp.goods, sp.reserved, sp.extra, sp.crew_extra);
    if (sp.free_raw < 0)
        m = g_markup_printf_escaped(
            "<span foreground=\"#c00000\">Frei laut Spiel: 0 von %d Last "
            "(\xC3\xBC" "berladen um %d!)</span>\n<small>%s</small>",
            sp.capacity, -sp.free_raw, detail);
    else
        m = g_markup_printf_escaped(
            "Frei laut Spiel: %d von %d Last\n<small>%s</small>",
            sp.free_space, sp.capacity, detail);
    gtk_label_set_markup(GTK_LABEL(a->lbl_sum), m);
    g_free(m);
    g_free(detail);
}

static void fill_ship_detail(App *a)
{
    int s = a->cur_ship, g;
    char name[64], loc[40], dst[40], *t;

    if (s < 0) {
        gtk_widget_set_sensitive(a->ship_detail, FALSE);
        return;
    }
    gtk_widget_set_sensitive(a->ship_detail, TRUE);
    a->updating = TRUE;
    psd_ship_name(&a->save, s, name, sizeof name);
    gtk_entry_set_text(GTK_ENTRY(a->ent_sname), name);
    city_label(a, psd_ship_location(&a->save, s), loc, sizeof loc);
    city_label(a, psd_ship_destination(&a->save, s), dst, sizeof dst);
    t = g_strdup_printf("Schiff Nr. %d \xE2\x80\x93 Standort: %s, Ziel: %s", s, loc, dst);
    gtk_label_set_text(GTK_LABEL(a->lbl_pos), t);
    g_free(t);
    {
        int32_t cash = psd_ship_cash_get(&a->save, s);
        spin_show(a->spin_cash, (double)cash, 0, (double)PSD_CASH_UI_MAX);
        if (cash > PSD_CASH_UI_MAX)
            set_status(a, "Achtung: %ld Bargeld an Bord. Ab 32767 Ã Warenpreis "
                       "sperrt das Spiel den Kauf (Ã" "berlauf). Empfohlen: "
                       "hÃ¶" "chstens %ld.", (long)cash, (long)PSD_CASH_UI_MAX);
    }
    spin_show(a->spin_cap, (double)psd_ship_capacity(&a->save, s), 0, 999);
    spin_show(a->spin_cond, (double)psd_ship_condition(&a->save, s), 0, 255);
    for (g = 0; g < PSD_GOODS_COUNT; g++)
        spin_show(a->spin_goods[g], (double)psd_ship_good_get(&a->save, s, g),
                  0, PSD_WORD_MAX);
    a->updating = FALSE;
    update_load_sum(a);
}

static void on_ship_selected(GtkTreeSelection *sel, gpointer data)
{
    App *a = data;
    GtkTreeModel *m;
    GtkTreeIter it;
    int idx;

    if (a->updating) return;
    if (gtk_tree_selection_get_selected(sel, &m, &it)) {
        gtk_tree_model_get(m, &it, COL_IDX, &idx, -1);
        a->cur_ship = idx;
    } else {
        a->cur_ship = -1;
    }
    fill_ship_detail(a);
}

static void on_filter_changed(GtkComboBox *b, gpointer data)
{
    App *a = data;
    (void)b;
    if (a->loaded) {
        rebuild_ship_list(a);
        fill_ship_detail(a);
    }
}

static void on_sname_changed(GtkEditable *e, gpointer data)
{
    App *a = data;
    if (a->updating || a->cur_ship < 0) return;
    report_replaced(a, psd_ship_set_name(&a->save, a->cur_ship,
                                         gtk_entry_get_text(GTK_ENTRY(e))));
    update_ship_row(a);
    set_dirty(a, TRUE);
}

static void on_cash_changed(GtkSpinButton *s, gpointer data)
{
    App *a = data;
    if (a->updating || a->cur_ship < 0) return;
    psd_ship_cash_set(&a->save, a->cur_ship,
                      (int32_t)gtk_spin_button_get_value_as_int(s));
    set_dirty(a, TRUE);
}

static void on_cap_changed(GtkSpinButton *s, gpointer data)
{
    App *a = data;
    if (a->updating || a->cur_ship < 0) return;
    psd_ship_set_capacity(&a->save, a->cur_ship,
                          (uint16_t)gtk_spin_button_get_value_as_int(s));
    update_ship_row(a);
    update_load_sum(a);
    set_dirty(a, TRUE);
}

static void on_cond_changed(GtkSpinButton *s, gpointer data)
{
    App *a = data;
    if (a->updating || a->cur_ship < 0) return;
    psd_ship_set_condition(&a->save, a->cur_ship,
                           (uint16_t)gtk_spin_button_get_value_as_int(s));
    update_ship_row(a);
    set_dirty(a, TRUE);
}

static void on_ship_good_changed(GtkSpinButton *s, gpointer data)
{
    App *a = g_object_get_data(G_OBJECT(s), "app");
    int g = GPOINTER_TO_INT(data);
    if (a->updating || a->cur_ship < 0) return;
    if (psd_ship_good_set(&a->save, a->cur_ship, g,
                          (uint16_t)gtk_spin_button_get_value_as_int(s)) != 0) {
        set_status(a, "Menge \xC3\xBC" "ber %d wird nicht \xC3\xBC" "bernommen "
                      "(das Spiel rechnet mit Vorzeichen).", PSD_WORD_MAX);
        return;
    }
    update_load_sum(a);
    set_dirty(a, TRUE);
}

static GtkWidget *build_ship_tab(App *a)
{
    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *grid, *frame, *ggrid;
    GtkCellRenderer *r;
    GtkTreeViewColumn *col;
    static const char *titles[] = { "Nr.", "Name", "Besitzer", "Last", "Zust.", "Standort" };
    int g;

    gtk_container_set_border_width(GTK_CONTAINER(hbox), 12);

    /* Liste links */
    a->combo_filter = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(a->combo_filter),
                                   "Nur eigene Schiffe");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(a->combo_filter),
                                   "Alle Schiffe in Betrieb (auch KI)");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(a->combo_filter),
                                   "Alle 200 Eintr\xC3\xA4ge");
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->combo_filter), FILTER_OWN);
    a->ship_store = gtk_list_store_new(N_COLS, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING,
                                       G_TYPE_INT, G_TYPE_INT, G_TYPE_STRING);
    a->ship_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->ship_store));
    {
        int cols[] = { COL_IDX, COL_NAME, COL_OWNER, COL_CAP, COL_COND, COL_LOC };
        int i;
        for (i = 0; i < N_COLS; i++) {
            r = gtk_cell_renderer_text_new();
            col = gtk_tree_view_column_new_with_attributes(titles[i], r, "text",
                                                           cols[i], NULL);
            gtk_tree_view_column_set_sort_column_id(col, cols[i]);
            gtk_tree_view_append_column(GTK_TREE_VIEW(a->ship_view), col);
        }
    }
    gtk_container_add(GTK_CONTAINER(scroll), a->ship_view);
    gtk_widget_set_size_request(scroll, 480, -1);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_box_pack_start(GTK_BOX(left), a->combo_filter, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(hbox), left, FALSE, TRUE, 0);

    /* Details rechts */
    a->ship_detail = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);

    a->lbl_pos   = make_label("");
    a->ent_sname = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(a->ent_sname), PSD_SHIP_MAXNAME);
    a->spin_cash = make_spin(0, (double)PSD_CASH_UI_MAX);
    a->spin_cap  = make_spin(0, 999);
    a->spin_cond = make_spin(0, 255);

    gtk_grid_attach(GTK_GRID(grid), a->lbl_pos,                0, 0, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Name:"),       0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->ent_sname,              1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Bargeld:"),    0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->spin_cash,              1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Kapazit\xC3\xA4t (Last):"), 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->spin_cap,               1, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), make_label("Zustand (ungepr\xC3\xBC" "ft):"), 0, 4, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), a->spin_cond,              1, 4, 1, 1);
    {
        char *t = g_strdup_printf(
            "Gekauft wird nur mit dem Bargeld an Bord, nicht mit dem Kontor.\n"
            "Mehr als etwa %ld an Bord kann im Spiel den Kauf sperren:\n"
            "Bargeld \xC3\xB7 Preis darf %ld nicht \xC3\xBC" "bersteigen.",
            (long)PSD_CASH_UI_MAX, (long)PSD_BUY_QTY_MAX);
        GtkWidget *hint = make_label(t);
        g_free(t);
        gtk_grid_attach(GTK_GRID(grid), hint, 0, 5, 2, 1);
    }
    gtk_box_pack_start(GTK_BOX(a->ship_detail), grid, FALSE, FALSE, 0);

    frame = gtk_frame_new("Ladung");
    ggrid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(ggrid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(ggrid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(ggrid), 8);
    for (g = 0; g < PSD_GOODS_COUNT; g++) {
        int row = g % 6, colp = g / 6;
        a->spin_goods[g] = make_spin(0, PSD_WORD_MAX);
        gtk_entry_set_width_chars(GTK_ENTRY(a->spin_goods[g]), 6);
        g_object_set_data(G_OBJECT(a->spin_goods[g]), "app", a);
        gtk_grid_attach(GTK_GRID(ggrid), make_label(psd_good_names[g]),
                        colp * 2, row, 1, 1);
        gtk_grid_attach(GTK_GRID(ggrid), a->spin_goods[g], colp * 2 + 1, row, 1, 1);
        g_signal_connect(a->spin_goods[g], "value-changed",
                         G_CALLBACK(on_ship_good_changed), GINT_TO_POINTER(g));
    }
    gtk_container_add(GTK_CONTAINER(frame), ggrid);
    gtk_box_pack_start(GTK_BOX(a->ship_detail), frame, FALSE, FALSE, 0);

    a->lbl_sum = make_label("");
    gtk_box_pack_start(GTK_BOX(a->ship_detail), a->lbl_sum, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->ship_detail),
        make_label("Hinweis: \xE2\x80\x9ENur eigene Schiffe\xE2\x80\x9C zeigt die Schiffe, "
                   "die dir laut Besitzerfeld geh\xC3\xB6ren.\n"
                   "Waren im Kontor bearbeitest du im Reiter St\xC3\xA4" "dte."),
        FALSE, FALSE, 0);
    gtk_widget_set_sensitive(a->ship_detail, FALSE);
    gtk_box_pack_start(GTK_BOX(hbox), a->ship_detail, TRUE, TRUE, 0);

    g_signal_connect(a->combo_filter, "changed", G_CALLBACK(on_filter_changed), a);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->ship_view)),
                     "changed", G_CALLBACK(on_ship_selected), a);
    g_signal_connect(a->ent_sname, "changed", G_CALLBACK(on_sname_changed), a);
    g_signal_connect(a->spin_cash, "value-changed", G_CALLBACK(on_cash_changed), a);
    g_signal_connect(a->spin_cap,  "value-changed", G_CALLBACK(on_cap_changed),  a);
    g_signal_connect(a->spin_cond, "value-changed", G_CALLBACK(on_cond_changed), a);
    return hbox;
}

/* ------------------------------------------------------------------ */
/* Reiter Staedte                                                      */
/* ------------------------------------------------------------------ */

static void fill_city_tab(App *a)
{
    int g;
    char guild[40], *t;
    a->updating = TRUE;
    psd_city_guild(&a->save, a->cur_city, guild, sizeof guild);
    t = g_strdup_printf("Gilde: %s", guild);
    gtk_label_set_text(GTK_LABEL(a->lbl_guild), t);
    g_free(t);
    for (g = 0; g < PSD_GOODS_COUNT; g++)
        spin_show(a->spin_stock[g],
                  (double)psd_city_stock_get(&a->save, a->cur_city, g),
                  0, PSD_WORD_MAX);
    for (g = 0; g < PSD_GOODS_COUNT; g++)
        spin_show(a->spin_kstock[g],
                  (double)psd_kontor_stock_get(&a->save, a->cur_city, g),
                  0, PSD_WORD_MAX);
    a->updating = FALSE;
}

static void on_city_changed(GtkComboBox *c, gpointer data)
{
    App *a = data;
    int i = gtk_combo_box_get_active(c);
    if (i < 0 || !a->loaded) return;
    a->cur_city = i;
    fill_city_tab(a);
}

static void on_stock_changed(GtkSpinButton *s, gpointer data)
{
    App *a = g_object_get_data(G_OBJECT(s), "app");
    int g = GPOINTER_TO_INT(data);
    if (a->updating || !a->loaded) return;
    if (psd_city_stock_set(&a->save, a->cur_city, g,
                           (uint16_t)gtk_spin_button_get_value_as_int(s)) != 0) {
        set_status(a, "Menge \xC3\xBC" "ber %d wird nicht \xC3\xBC" "bernommen "
                      "(das Spiel rechnet mit Vorzeichen).", PSD_WORD_MAX);
        return;
    }
    set_dirty(a, TRUE);
}

static void on_kstock_changed(GtkSpinButton *s, gpointer data)
{
    App *a = g_object_get_data(G_OBJECT(s), "app");
    int g = GPOINTER_TO_INT(data);
    int v;
    if (a->updating || !a->loaded) return;
    v = gtk_spin_button_get_value_as_int(s);
    if (psd_kontor_stock_set(&a->save, a->cur_city, g, (uint16_t)v) != 0) {
        set_status(a, "Menge \xC3\xBC" "ber %d wird nicht \xC3\xBC" "bernommen "
                      "(das Spiel rechnet mit Vorzeichen).", PSD_WORD_MAX);
        return;
    }
    if (v > PSD_KONTOR_HINT)
        set_status(a, "Hinweis: Mehr als %d im Kontor ist im Spiel ungetestet.",
                   PSD_KONTOR_HINT);
    set_dirty(a, TRUE);
}

/* Rahmen mit 18 Mengenfeldern (Warenlager, Kontorlager) */
static GtkWidget *build_goods_frame(App *a, const char *title, GtkWidget **spins,
                                    GCallback cb)
{
    GtkWidget *frame = gtk_frame_new(title);
    GtkWidget *grid = gtk_grid_new();
    int g;

    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 8);
    for (g = 0; g < PSD_GOODS_COUNT; g++) {
        int row = g % 6, colp = g / 6;
        spins[g] = make_spin(0, PSD_WORD_MAX);
        gtk_entry_set_width_chars(GTK_ENTRY(spins[g]), 7);
        g_object_set_data(G_OBJECT(spins[g]), "app", a);
        gtk_grid_attach(GTK_GRID(grid), make_label(psd_good_names[g]),
                        colp * 2, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), spins[g], colp * 2 + 1, row, 1, 1);
        g_signal_connect(spins[g], "value-changed", cb, GINT_TO_POINTER(g));
    }
    gtk_container_add(GTK_CONTAINER(frame), grid);
    return frame;
}

static void fill_city_combo(App *a)
{
    int i;
    char name[40];
    a->updating = TRUE;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(a->combo_city));
    for (i = 0; i < PSD_CITY_COUNT; i++) {
        psd_city_name(&a->save, i, name, sizeof name);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(a->combo_city), name);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->combo_city), a->cur_city);
    a->updating = FALSE;
}

static GtkWidget *build_city_tab(App *a)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);

    gtk_container_set_border_width(GTK_CONTAINER(vbox), 12);
    a->combo_city = gtk_combo_box_text_new();
    a->lbl_guild = make_label("");
    gtk_box_pack_start(GTK_BOX(top), make_label("Stadt:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), a->combo_city, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), a->lbl_guild, FALSE, FALSE, 12);
    gtk_box_pack_start(GTK_BOX(vbox), top, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox),
        build_goods_frame(a, "Warenlager der Stadt", a->spin_stock,
                          G_CALLBACK(on_stock_changed)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox),
        build_goods_frame(a, "Dein Kontorlager in dieser Stadt", a->spin_kstock,
                          G_CALLBACK(on_kstock_changed)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox),
        make_label("Das Kontorlager ist nur in St\xC3\xA4" "dten mit eigenem Kontor "
                   "sinnvoll (bei dir: Heimatstadt).\n"
                   "Gekauft wird nicht aus dem Kontor, sondern mit dem Bargeld an Bord."),
        FALSE, FALSE, 0);
    g_signal_connect(a->combo_city, "changed", G_CALLBACK(on_city_changed), a);
    return vbox;
}

/* ------------------------------------------------------------------ */
/* Datei-Operationen                                                   */
/* ------------------------------------------------------------------ */

static void show_error(App *a, const char *title, const char *msg)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->window), GTK_DIALOG_MODAL,
                                          GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                          "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", msg);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

static void refresh_all(App *a)
{
    a->cur_ship = -1;
    a->cur_city = (a->cur_city >= 0 && a->cur_city < PSD_CITY_COUNT) ? a->cur_city : 0;
    fill_player_tab(a);
    fill_city_combo(a);
    fill_city_tab(a);
    rebuild_ship_list(a);
    fill_ship_detail(a);
    gtk_widget_set_sensitive(a->notebook, TRUE);
    gtk_widget_set_sensitive(a->btn_save, TRUE);
    gtk_widget_set_sensitive(a->btn_saveas, TRUE);
}

static gboolean load_file(App *a, const char *path)
{
    char err[160];
    PsdSave *tmp = g_new(PsdSave, 1);
    if (psd_load(tmp, path, err, sizeof err) != 0) {
        g_free(tmp);
        show_error(a, "Datei konnte nicht geladen werden", err);
        return FALSE;
    }
    memcpy(&a->save, tmp, sizeof(PsdSave));
    g_free(tmp);
    g_free(a->path);
    a->path = g_strdup(path);
    a->loaded = TRUE;
    refresh_all(a);
    set_dirty(a, FALSE);
    set_status(a, "Geladen: %s", path);
    return TRUE;
}

static char *choose_file(App *a, gboolean save)
{
    GtkWidget *d = gtk_file_chooser_dialog_new(
        save ? "Speichern unter" : "Savegame \xC3\xB6" "ffnen",
        GTK_WINDOW(a->window),
        save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Abbrechen", GTK_RESPONSE_CANCEL,
        save ? "_Speichern" : "_\xC3\x96" "ffnen", GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *f1 = gtk_file_filter_new(), *f2 = gtk_file_filter_new();
    char *res = NULL;

    gtk_file_filter_set_name(f1, "Patrizier-Spielst\xC3\xA4nde (*.PSD)");
    gtk_file_filter_add_pattern(f1, "*.PSD");
    gtk_file_filter_add_pattern(f1, "*.psd");
    gtk_file_filter_set_name(f2, "Alle Dateien");
    gtk_file_filter_add_pattern(f2, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f1);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f2);
    if (save) {
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
        if (a->path)
            gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(d), a->path);
    }
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT)
        res = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    gtk_widget_destroy(d);
    return res;
}

static gboolean do_save(App *a, const char *path)
{
    char err[160];
    flush_focus_spin(a);
    if (psd_make_backup(path) != 0) {
        show_error(a, "Sicherungskopie fehlgeschlagen",
                   "Die .bak-Datei konnte nicht angelegt werden. Es wurde nichts "
                   "gespeichert.");
        return FALSE;
    }
    if (psd_save(&a->save, path, err, sizeof err) != 0) {
        show_error(a, "Speichern fehlgeschlagen", err);
        return FALSE;
    }
    if (!a->path || strcmp(a->path, path) != 0) {
        g_free(a->path);
        a->path = g_strdup(path);
    }
    set_dirty(a, FALSE);
    set_status(a, "Gespeichert: %s", path);
    return TRUE;
}

static gboolean confirm_discard(App *a)
{
    GtkWidget *d;
    int r;
    if (!a->dirty) return TRUE;
    d = gtk_message_dialog_new(GTK_WINDOW(a->window), GTK_DIALOG_MODAL,
                               GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                               "Es gibt ungespeicherte \xC3\x84nderungen.");
    gtk_dialog_add_buttons(GTK_DIALOG(d), "_Verwerfen", GTK_RESPONSE_REJECT,
                           "_Abbrechen", GTK_RESPONSE_CANCEL,
                           "_Speichern", GTK_RESPONSE_ACCEPT, NULL);
    r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r == GTK_RESPONSE_ACCEPT) {
        if (a->path) return do_save(a, a->path);
        {
            char *p = choose_file(a, TRUE);
            gboolean ok = p ? do_save(a, p) : FALSE;
            g_free(p);
            return ok;
        }
    }
    return r == GTK_RESPONSE_REJECT;
}

static void on_open(GtkButton *b, gpointer data)
{
    App *a = data;
    char *p;
    (void)b;
    if (!confirm_discard(a)) return;
    p = choose_file(a, FALSE);
    if (p) { load_file(a, p); g_free(p); }
}

static void on_save(GtkButton *b, gpointer data)
{
    App *a = data;
    (void)b;
    if (!a->loaded) return;
    if (a->path) { do_save(a, a->path); return; }
    {
        char *p = choose_file(a, TRUE);
        if (p) { do_save(a, p); g_free(p); }
    }
}

static void on_saveas(GtkButton *b, gpointer data)
{
    App *a = data;
    char *p;
    (void)b;
    if (!a->loaded) return;
    p = choose_file(a, TRUE);
    if (p) { do_save(a, p); g_free(p); }
}

static gboolean on_delete(GtkWidget *w, GdkEvent *e, gpointer data)
{
    App *a = data;
    (void)w; (void)e;
    return !confirm_discard(a);   /* TRUE = Schliessen verhindern */
}

/* ------------------------------------------------------------------ */
/* Hauptfenster                                                        */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    static App app;
    App *a = &app;
    GtkWidget *vbox, *bar;
    GtkAccelGroup *ag;

    gtk_init(&argc, &argv);
    a->cur_ship = -1;

    a->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(a->window), 960, 620);
    g_signal_connect(a->window, "delete-event", G_CALLBACK(on_delete), a);
    g_signal_connect(a->window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(a->window), vbox);

    bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 6);
    {
        GtkWidget *btn_open = gtk_button_new_with_mnemonic("_\xC3\x96" "ffnen\xE2\x80\xA6");
        a->btn_save   = gtk_button_new_with_mnemonic("_Speichern");
        a->btn_saveas = gtk_button_new_with_mnemonic("Speichern _unter\xE2\x80\xA6");
        gtk_box_pack_start(GTK_BOX(bar), btn_open,     FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(bar), a->btn_save,  FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(bar), a->btn_saveas, FALSE, FALSE, 0);
        g_signal_connect(btn_open,      "clicked", G_CALLBACK(on_open),   a);
        g_signal_connect(a->btn_save,   "clicked", G_CALLBACK(on_save),   a);
        g_signal_connect(a->btn_saveas, "clicked", G_CALLBACK(on_saveas), a);
        ag = gtk_accel_group_new();
        gtk_window_add_accel_group(GTK_WINDOW(a->window), ag);
        gtk_widget_add_accelerator(btn_open,    "clicked", ag, GDK_KEY_o,
                                   GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
        gtk_widget_add_accelerator(a->btn_save, "clicked", ag, GDK_KEY_s,
                                   GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    }
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    a->notebook = gtk_notebook_new();
    gtk_notebook_append_page(GTK_NOTEBOOK(a->notebook), build_player_tab(a),
                             gtk_label_new("Spieler"));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->notebook), build_ship_tab(a),
                             gtk_label_new("Schiffe"));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->notebook), build_city_tab(a),
                             gtk_label_new("St\xC3\xA4" "dte"));
    gtk_widget_set_sensitive(a->notebook, FALSE);
    gtk_widget_set_sensitive(a->btn_save, FALSE);
    gtk_widget_set_sensitive(a->btn_saveas, FALSE);
    gtk_box_pack_start(GTK_BOX(vbox), a->notebook, TRUE, TRUE, 0);

    a->status = make_label("Bitte ein Savegame \xC3\xB6" "ffnen.");
    gtk_widget_set_margin_start(a->status, 8);
    gtk_widget_set_margin_top(a->status, 4);
    gtk_widget_set_margin_bottom(a->status, 4);
    gtk_box_pack_start(GTK_BOX(vbox), a->status, FALSE, FALSE, 0);

    update_title(a);
    gtk_widget_show_all(a->window);

    if (argc > 1) load_file(a, argv[1]);

    gtk_main();
    g_free(a->path);
    return 0;
}
