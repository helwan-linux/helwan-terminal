#include "terminal_window.h"
#include <gtk/gtk.h>
#include <vte/vte.h>
#include <string.h>
#include <stdlib.h>

G_DEFINE_TYPE(HelwanTerminalWindow, helwan_terminal_window, GTK_TYPE_WINDOW)

static void helwan_terminal_window_finalize(GObject *object) {
    HelwanTerminalWindow *self = HELWAN_TERMINAL_WINDOW(object);
    g_free(self->fixed_title);
    G_OBJECT_CLASS(helwan_terminal_window_parent_class)->finalize(object);
}

static void helwan_terminal_window_init(HelwanTerminalWindow *self) {
    (void)self;
}

static void helwan_terminal_window_class_init(HelwanTerminalWindowClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = helwan_terminal_window_finalize;
}

static GtkWidget *add_header_button(GtkWidget *header, const char *icon, const char *tooltip,
                                    GCallback cb, gpointer window) {
    GtkWidget *btn = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(btn, tooltip);
    g_signal_connect(btn, "clicked", cb, window);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), btn);
    return btn;
}

// إنشاء النافذة الرئيسية
GtkWidget *create_terminal_window(const HelwanOptions *opts) {
    helwan_config_init();

    gint width  = MAX(helwan_cfg_get_int("window-width", 900), 200);
    gint height = MAX(helwan_cfg_get_int("window-height", 600), 120);

    HelwanTerminalWindow *window = g_object_new(helwan_terminal_window_get_type(),
                                                "title", "Helwan Terminal",
                                                "default-width", width,
                                                "default-height", height,
                                                NULL);
    window->hold = opts->hold;
    window->fixed_title = g_strdup(opts->title);
    gtk_window_set_icon_name(GTK_WINDOW(window), "helwan-terminal");

    // شفافية حقيقية للخلفية فقط (النص يبقى واضح) إن توفر compositor
    GdkScreen *screen = gtk_widget_get_screen(GTK_WIDGET(window));
    GdkVisual *visual = screen ? gdk_screen_get_rgba_visual(screen) : NULL;
    if (visual && gdk_screen_is_composited(screen)) {
        gtk_widget_set_visual(GTK_WIDGET(window), visual);
        window->rgba = TRUE;
    }
    gtk_widget_set_app_paintable(GTK_WIDGET(window), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(GTK_WIDGET(window)), "helwan-window");

    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    // Header bar
    GtkWidget *header_bar = gtk_header_bar_new();
    window->header_bar = header_bar;
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header_bar), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(header_bar), "Helwan Terminal");
    gtk_window_set_titlebar(GTK_WINDOW(window), header_bar);

    add_header_button(header_bar, "list-add-symbolic", "New Tab (Ctrl+Shift+T)",
                      G_CALLBACK(on_new_tab_button_clicked), window);
    add_header_button(header_bar, "preferences-system-symbolic", "Preferences",
                      G_CALLBACK(on_preferences_button_clicked), window);
    add_header_button(header_bar, "help-about-symbolic", "About",
                      G_CALLBACK(on_about_button_clicked), window);
    add_header_button(header_bar, "help-contents-symbolic", "Help",
                      G_CALLBACK(on_help_button_clicked), window);

    // Notebook
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    window->notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(window->notebook), TRUE);
    gtk_notebook_set_tab_pos(GTK_NOTEBOOK(window->notebook), GTK_POS_TOP);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(window->notebook), FALSE);
    gtk_box_pack_start(GTK_BOX(vbox), window->notebook, TRUE, TRUE, 0);

    // CSS حسب الثيم الحالي
    helwan_terminal_window_apply_settings(window);

    // التبويب الأول
    helwan_terminal_window_new_tab(window, opts->command, opts->workdir);
    return GTK_WIDGET(window);
}
