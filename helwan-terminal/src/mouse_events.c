#include "terminal_window.h"
#include <string.h>

// ---------------------------------------------------------------- الروابط

#define HELWAN_PCRE2_MULTILINE 0x00000400u

static const char *URL_PATTERN = "(?:https?|ftp|file)://[^\\s<>\"'`\\[\\]{}|\\\\^]+";

void helwan_setup_links(VteTerminal *terminal) {
    GError *err = NULL;
    VteRegex *re = vte_regex_new_for_match(URL_PATTERN, -1, HELWAN_PCRE2_MULTILINE, &err);
    if (!re) {
        g_warning("Helwan Terminal: URL regex failed: %s", err ? err->message : "?");
        g_clear_error(&err);
        return;
    }
    gint tag = vte_terminal_match_add_regex(terminal, re, 0);
    vte_terminal_match_set_cursor_name(terminal, tag, "pointer");
    vte_regex_unref(re);
}

// إزالة علامات الترقيم الزائدة من آخر الرابط
static gchar *clean_url(const char *raw) {
    gchar *url = g_strdup(raw);
    gsize len = strlen(url);
    while (len > 0 && strchr(".,;:!?)", url[len - 1])) url[--len] = '\0';
    return url;
}

// الرابط تحت المؤشر (OSC 8 أولاً ثم النمط). يرجع نصاً جديداً أو NULL
static gchar *link_at_event(VteTerminal *terminal, GdkEventButton *event) {
    gchar *h = vte_terminal_hyperlink_check_event(terminal, (GdkEvent *)event);
    if (h) return h;
    gint tag = 0;
    gchar *m = vte_terminal_match_check_event(terminal, (GdkEvent *)event, &tag);
    if (!m) return NULL;
    gchar *clean = clean_url(m);
    g_free(m);
    return clean;
}

static void open_link(GtkWidget *widget, const char *uri, guint32 time) {
    GError *err = NULL;
    GtkWindow *parent = GTK_WINDOW(gtk_widget_get_toplevel(widget));
    if (!gtk_show_uri_on_window(parent, uri, time, &err)) {
        g_warning("Helwan Terminal: cannot open %s: %s", uri, err ? err->message : "?");
        g_clear_error(&err);
    }
}

// ---------------------------------------------------------------- القائمة

static void on_copy(GtkMenuItem *item, VteTerminal *t) { (void)item; vte_terminal_copy_clipboard_format(t, VTE_FORMAT_TEXT); }
static void on_paste(GtkMenuItem *item, VteTerminal *t) { (void)item; vte_terminal_paste_clipboard(t); }
static void on_select_all(GtkMenuItem *item, VteTerminal *t) { (void)item; vte_terminal_select_all(t); }
static void on_new_tab_item(GtkMenuItem *item, VteTerminal *t) {
    (void)item;
    HelwanTerminalWindow *w = helwan_window_of(GTK_WIDGET(t));
    if (w) on_new_tab_button_clicked(NULL, w);
}
static void on_prefs_item(GtkMenuItem *item, VteTerminal *t) {
    (void)item;
    HelwanTerminalWindow *w = helwan_window_of(GTK_WIDGET(t));
    if (w) create_preferences_dialog(w);
}
static void on_open_link_item(GtkMenuItem *item, GtkWidget *widget) {
    const char *url = g_object_get_data(G_OBJECT(item), "helwan-url");
    if (url) open_link(widget, url, gtk_get_current_event_time());
}
static void on_copy_link_item(GtkMenuItem *item, gpointer unused) {
    (void)unused;
    const char *url = g_object_get_data(G_OBJECT(item), "helwan-url");
    if (url) gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), url, -1);
}

static gboolean destroy_menu_idle(gpointer menu) {
    gtk_widget_destroy(GTK_WIDGET(menu));
    g_object_unref(menu);
    return G_SOURCE_REMOVE;
}
static void on_menu_deactivate(GtkMenuShell *menu, gpointer unused) {
    (void)unused;
    g_idle_add(destroy_menu_idle, menu);   // بعد انتهاء الـ activate (يحرر مرجعنا)
}

static GtkWidget *add_item(GtkWidget *menu, const char *label, GCallback cb, gpointer data, gboolean sensitive) {
    GtkWidget *item = gtk_menu_item_new_with_label(label);
    g_signal_connect(item, "activate", cb, data);
    gtk_widget_set_sensitive(item, sensitive);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    return item;
}

gboolean on_terminal_button_press(GtkWidget *widget, GdkEventButton *event, VteTerminal *terminal) {
    // Ctrl + click: فتح الرابط
    if (event->type == GDK_BUTTON_PRESS && event->button == GDK_BUTTON_PRIMARY &&
        (event->state & GDK_CONTROL_MASK)) {
        gchar *url = link_at_event(terminal, event);
        if (url) {
            open_link(widget, url, event->time);
            g_free(url);
            return TRUE;
        }
        return FALSE;
    }

    if (event->type == GDK_BUTTON_PRESS && event->button == GDK_BUTTON_SECONDARY) {
        GtkWidget *menu = gtk_menu_new();
        g_object_ref_sink(menu);

        gchar *url = link_at_event(terminal, event);
        if (url) {
            GtkWidget *o = add_item(menu, "Open Link", G_CALLBACK(on_open_link_item), widget, TRUE);
            g_object_set_data_full(G_OBJECT(o), "helwan-url", g_strdup(url), g_free);
            GtkWidget *c = add_item(menu, "Copy Link", G_CALLBACK(on_copy_link_item), NULL, TRUE);
            g_object_set_data_full(G_OBJECT(c), "helwan-url", g_strdup(url), g_free);
            gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
            g_free(url);
        }

        add_item(menu, "Copy", G_CALLBACK(on_copy), terminal, vte_terminal_get_has_selection(terminal));
        GtkClipboard *clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
        add_item(menu, "Paste", G_CALLBACK(on_paste), terminal, gtk_clipboard_wait_is_text_available(clip));
        add_item(menu, "Select All", G_CALLBACK(on_select_all), terminal, TRUE);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
        add_item(menu, "New Tab", G_CALLBACK(on_new_tab_item), terminal, TRUE);
        add_item(menu, "Preferences", G_CALLBACK(on_prefs_item), terminal, TRUE);

        g_signal_connect(menu, "deactivate", G_CALLBACK(on_menu_deactivate), NULL);
        gtk_widget_show_all(menu);
        gtk_menu_popup_at_pointer(GTK_MENU(menu), (GdkEvent *)event);
        return TRUE;
    }
    return FALSE;
}

// ---------------------------------------------------------------- Ctrl + عجلة الماوس = زووم

gboolean on_terminal_scroll(GtkWidget *widget, GdkEventScroll *event, VteTerminal *terminal) {
    (void)widget;
    if (!(event->state & GDK_CONTROL_MASK)) return FALSE;

    gboolean up = FALSE, down = FALSE;
    if (event->direction == GDK_SCROLL_UP) up = TRUE;
    else if (event->direction == GDK_SCROLL_DOWN) down = TRUE;
    else if (event->direction == GDK_SCROLL_SMOOTH) {
        if (event->delta_y < 0) up = TRUE;
        else if (event->delta_y > 0) down = TRUE;
    }
    if (up) increase_font_size(terminal);
    else if (down) decrease_font_size(terminal);
    return up || down;
}

// ---------------------------------------------------------------- سحب وإفلات الملفات

static void on_drag_data_received(GtkWidget *widget, GdkDragContext *ctx, gint x, gint y,
                                  GtkSelectionData *data, guint info, guint time, VteTerminal *terminal) {
    (void)ctx; (void)x; (void)y; (void)info; (void)time;
    g_signal_stop_emission_by_name(widget, "drag-data-received");

    gchar **uris = gtk_selection_data_get_uris(data);
    if (uris) {
        GString *s = g_string_new(NULL);
        for (int i = 0; uris[i]; i++) {
            gchar *path = g_filename_from_uri(uris[i], NULL, NULL);
            gchar *q = g_shell_quote(path ? path : uris[i]);
            g_string_append(s, q);
            g_string_append_c(s, ' ');
            g_free(q);
            g_free(path);
        }
        vte_terminal_paste_text(terminal, s->str);
        g_string_free(s, TRUE);
        g_strfreev(uris);
        return;
    }
    guchar *text = gtk_selection_data_get_text(data);
    if (text) {
        vte_terminal_paste_text(terminal, (const char *)text);
        g_free(text);
    }
}

void helwan_setup_drop(VteTerminal *terminal) {
    static const GtkTargetEntry targets[] = {
        { (gchar *)"text/uri-list", 0, 0 },
        { (gchar *)"text/plain", 0, 1 },
        { (gchar *)"UTF8_STRING", 0, 1 },
    };
    gtk_drag_dest_set(GTK_WIDGET(terminal), GTK_DEST_DEFAULT_ALL, targets, G_N_ELEMENTS(targets), GDK_ACTION_COPY);
    g_signal_connect(terminal, "drag-data-received", G_CALLBACK(on_drag_data_received), terminal);
}
