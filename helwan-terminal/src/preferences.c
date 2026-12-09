#include "terminal_window.h"
#include <string.h>

typedef struct {
    HelwanTerminalWindow *window;
    GtkWidget *font, *scheme, *opacity, *cursor, *blink, *scrollback;
    GtkWidget *width, *height, *shell, *helwan_cmds;
} PrefsWidgets;

static const char *cursor_ids[] = { "block", "ibeam", "underline" };

static gboolean monospace_only(const PangoFontFamily *family, const PangoFontFace *face, gpointer data) {
    (void)face; (void)data;
    return pango_font_family_is_monospace((PangoFontFamily *)family);
}

// معاينة فورية للثيم والشفافية
static void on_preview_changed(GtkWidget *w, PrefsWidgets *p) {
    (void)w;
    gint idx = gtk_combo_box_get_active(GTK_COMBO_BOX(p->scheme));
    const HelwanScheme *s = helwan_scheme_get(idx < 0 ? 0 : idx);
    helwan_terminal_window_apply_settings_ex(p->window, s->id, gtk_range_get_value(GTK_RANGE(p->opacity)));
}

static void save_and_apply(PrefsWidgets *p) {
    gchar *font = gtk_font_chooser_get_font(GTK_FONT_CHOOSER(p->font));
    if (font && *font) helwan_set_font_string(font);
    g_free(font);

    gint idx = gtk_combo_box_get_active(GTK_COMBO_BOX(p->scheme));
    helwan_cfg_set_string("color-scheme", helwan_scheme_get(idx < 0 ? 0 : idx)->id);
    helwan_cfg_set_double("opacity", gtk_range_get_value(GTK_RANGE(p->opacity)));

    gint c = gtk_combo_box_get_active(GTK_COMBO_BOX(p->cursor));
    helwan_cfg_set_string("cursor-shape", cursor_ids[c < 0 ? 0 : c]);
    helwan_cfg_set_bool("cursor-blink", gtk_switch_get_active(GTK_SWITCH(p->blink)));
    helwan_cfg_set_int("scrollback-lines", gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(p->scrollback)));

    gint w = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(p->width));
    gint h = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(p->height));
    helwan_cfg_set_int("window-width", w);
    helwan_cfg_set_int("window-height", h);
    gtk_window_resize(GTK_WINDOW(p->window), w, h);

    helwan_cfg_set_string("shell", gtk_entry_get_text(GTK_ENTRY(p->shell)));
    helwan_cfg_set_bool("use-helwan-commands", gtk_switch_get_active(GTK_SWITCH(p->helwan_cmds)));

    helwan_terminal_window_apply_settings(p->window);
}

static void add_row(GtkWidget *grid, int row, const char *label, GtkWidget *w) {
    GtkWidget *l = gtk_label_new(label);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_widget_set_halign(w, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(w, TRUE);
    gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), w, 1, row, 1, 1);
}

// إنشاء نافذة الإعدادات
void create_preferences_dialog(HelwanTerminalWindow *window) {
    PrefsWidgets p = { 0 };
    p.window = window;

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Preferences", GTK_WINDOW(window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Apply", GTK_RESPONSE_APPLY,
                                                    "OK", GTK_RESPONSE_OK,
                                                    NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 14);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid, TRUE, TRUE, 0);

    int row = 0;

    p.font = gtk_font_button_new_with_font(helwan_font_string());
    gtk_font_chooser_set_filter_func(GTK_FONT_CHOOSER(p.font), monospace_only, NULL, NULL);
    add_row(grid, row++, "Font:", p.font);

    p.scheme = gtk_combo_box_text_new();
    gchar *cur_scheme = helwan_cfg_get_string("color-scheme", "helwan-dark");
    gint active = 0;
    for (guint i = 0; i < helwan_scheme_count(); i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p.scheme), helwan_scheme_get(i)->name);
        if (!strcmp(helwan_scheme_get(i)->id, cur_scheme)) active = i;
    }
    g_free(cur_scheme);
    gtk_combo_box_set_active(GTK_COMBO_BOX(p.scheme), active);
    add_row(grid, row++, "Color scheme:", p.scheme);

    p.opacity = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.3, 1.0, 0.01);
    gtk_scale_set_digits(GTK_SCALE(p.opacity), 2);
    gtk_range_set_value(GTK_RANGE(p.opacity), helwan_cfg_get_double("opacity", 0.92));
    add_row(grid, row++, "Opacity:", p.opacity);

    p.cursor = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p.cursor), "Block");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p.cursor), "I-Beam");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p.cursor), "Underline");
    gchar *shape = helwan_cfg_get_string("cursor-shape", "block");
    gint sidx = 0;
    for (int i = 0; i < 3; i++) if (!strcmp(shape, cursor_ids[i])) sidx = i;
    g_free(shape);
    gtk_combo_box_set_active(GTK_COMBO_BOX(p.cursor), sidx);
    add_row(grid, row++, "Cursor shape:", p.cursor);

    p.blink = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(p.blink), helwan_cfg_get_bool("cursor-blink", TRUE));
    gtk_widget_set_halign(p.blink, GTK_ALIGN_START);
    add_row(grid, row++, "Cursor blink:", p.blink);

    p.scrollback = gtk_spin_button_new_with_range(0, 1000000, 1000);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(p.scrollback), helwan_cfg_get_int("scrollback-lines", 10000));
    add_row(grid, row++, "Scrollback lines:", p.scrollback);

    p.width = gtk_spin_button_new_with_range(200, 10000, 10);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(p.width), helwan_cfg_get_int("window-width", 900));
    add_row(grid, row++, "Window width:", p.width);

    p.height = gtk_spin_button_new_with_range(120, 10000, 10);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(p.height), helwan_cfg_get_int("window-height", 600));
    add_row(grid, row++, "Window height:", p.height);

    p.shell = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(p.shell), "auto ($SHELL)");
    gchar *shell = helwan_cfg_get_string("shell", "");
    gtk_entry_set_text(GTK_ENTRY(p.shell), shell);
    g_free(shell);
    add_row(grid, row++, "Shell:", p.shell);

    p.helwan_cmds = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(p.helwan_cmds), helwan_cfg_get_bool("use-helwan-commands", TRUE));
    gtk_widget_set_halign(p.helwan_cmds, GTK_ALIGN_START);
    gtk_widget_set_tooltip_text(p.helwan_cmds, "Multilingual package commands (bash only). Applies to new tabs.");
    add_row(grid, row++, "Helwan commands:", p.helwan_cmds);

    g_signal_connect(p.scheme, "changed", G_CALLBACK(on_preview_changed), &p);
    g_signal_connect(p.opacity, "value-changed", G_CALLBACK(on_preview_changed), &p);

    gtk_widget_show_all(dialog);

    for (;;) {
        gint response = gtk_dialog_run(GTK_DIALOG(dialog));
        if (response == GTK_RESPONSE_APPLY) {
            save_and_apply(&p);
            continue;
        }
        if (response == GTK_RESPONSE_OK) save_and_apply(&p);
        else helwan_terminal_window_apply_settings(window);   // إلغاء/Escape/إغلاق: نرجع للمحفوظ
        break;
    }

    gtk_widget_destroy(dialog);
}

// Callback لزر Preferences
void on_preferences_button_clicked(GtkButton *button, HelwanTerminalWindow *window) {
    (void)button;
    create_preferences_dialog(window);
}
