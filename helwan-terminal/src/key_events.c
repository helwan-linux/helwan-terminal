#include "terminal_window.h"
#include <gdk/gdkkeysyms.h>

// هل الزر المضغوط هو الحرف المطلوب في أي تخطيط كيبورد؟ (يعمل مع العربي وCaps Lock)
static gboolean key_is(const GdkEventKey *e, guint want) {
    if (gdk_keyval_to_lower(e->keyval) == want) return TRUE;

    gboolean found = FALSE;
    GdkKeymapKey *keys = NULL;
    guint *keyvals = NULL;
    gint n = 0;
    GdkKeymap *map = gdk_keymap_get_for_display(gdk_display_get_default());
    if (gdk_keymap_get_entries_for_keycode(map, e->hardware_keycode, &keys, &keyvals, &n)) {
        for (gint i = 0; i < n; i++) {
            if (gdk_keyval_to_lower(keyvals[i]) == want) { found = TRUE; break; }
        }
        g_free(keys);
        g_free(keyvals);
    }
    return found;
}

static void toggle_fullscreen(HelwanTerminalWindow *window) {
    GdkWindow *gw = gtk_widget_get_window(GTK_WIDGET(window));
    if (gw && (gdk_window_get_state(gw) & GDK_WINDOW_STATE_FULLSCREEN))
        gtk_window_unfullscreen(GTK_WINDOW(window));
    else
        gtk_window_fullscreen(GTK_WINDOW(window));
}

gboolean on_terminal_key_press(GtkWidget *widget, GdkEventKey *event, HelwanTerminalWindow *window) {
    VteTerminal *vte = VTE_TERMINAL(widget);
    guint mods = event->state & gtk_accelerator_get_default_mod_mask();
    const guint CS = GDK_CONTROL_MASK | GDK_SHIFT_MASK;
    GtkNotebook *nb = GTK_NOTEBOOK(window->notebook);

    if (mods == CS) {
        if (key_is(event, GDK_KEY_c)) { vte_terminal_copy_clipboard_format(vte, VTE_FORMAT_TEXT); return TRUE; }
        if (key_is(event, GDK_KEY_v)) { vte_terminal_paste_clipboard(vte); return TRUE; }
        if (key_is(event, GDK_KEY_a)) { vte_terminal_select_all(vte); return TRUE; }
        if (key_is(event, GDK_KEY_t)) { on_new_tab_button_clicked(NULL, window); return TRUE; }
        if (key_is(event, GDK_KEY_n)) { helwan_terminal_window_new_window(window); return TRUE; }
        if (key_is(event, GDK_KEY_w)) {
            helwan_terminal_window_close_page(window, gtk_widget_get_parent(widget));
            return TRUE;
        }
        if (event->keyval == GDK_KEY_Page_Up || event->keyval == GDK_KEY_Page_Down) {
            gint cur = gtk_notebook_get_current_page(nb);
            gint n = gtk_notebook_get_n_pages(nb);
            gint to = event->keyval == GDK_KEY_Page_Up ? cur - 1 : cur + 1;
            if (to >= 0 && to < n)
                gtk_notebook_reorder_child(nb, gtk_notebook_get_nth_page(nb, cur), to);
            return TRUE;
        }
    }

    if (mods == GDK_CONTROL_MASK) {
        if (event->keyval == GDK_KEY_Insert) { vte_terminal_copy_clipboard_format(vte, VTE_FORMAT_TEXT); return TRUE; }
        if (event->keyval == GDK_KEY_Page_Up)   { gtk_notebook_prev_page(nb); return TRUE; }
        if (event->keyval == GDK_KEY_Page_Down) { gtk_notebook_next_page(nb); return TRUE; }
    }
    if (mods == GDK_SHIFT_MASK && event->keyval == GDK_KEY_Insert) {
        vte_terminal_paste_clipboard(vte);
        return TRUE;
    }

    // Alt+1..9: الانتقال للتبويب
    if (mods == GDK_MOD1_MASK && event->keyval >= GDK_KEY_1 && event->keyval <= GDK_KEY_9) {
        gint idx = event->keyval - GDK_KEY_1;
        if (idx < gtk_notebook_get_n_pages(nb)) {
            gtk_notebook_set_current_page(nb, idx);
            return TRUE;
        }
    }

    if (event->keyval == GDK_KEY_F11 && mods == 0) { toggle_fullscreen(window); return TRUE; }

    // الزووم: Ctrl + / - / 0 (يشمل لوحة الأرقام)
    if ((mods & GDK_CONTROL_MASK) && !(mods & GDK_MOD1_MASK)) {
        if (key_is(event, GDK_KEY_plus) || key_is(event, GDK_KEY_equal) || event->keyval == GDK_KEY_KP_Add) {
            increase_font_size(vte); return TRUE;
        }
        if (key_is(event, GDK_KEY_minus) || key_is(event, GDK_KEY_underscore) || event->keyval == GDK_KEY_KP_Subtract) {
            decrease_font_size(vte); return TRUE;
        }
        if (key_is(event, GDK_KEY_0) || event->keyval == GDK_KEY_KP_0) {
            reset_font_size(vte); return TRUE;
        }
    }

    return FALSE;
}
