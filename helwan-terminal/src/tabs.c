#include "terminal_window.h"
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>

typedef struct {
    const HelwanScheme *scheme;
    double opacity;
    gchar *font;
    VteCursorShape shape;
    VteCursorBlinkMode blink;
    gint scrollback;
} TabStyle;

// ---------------------------------------------------------------- مساعدات

static VteTerminal *page_vte(GtkWidget *page) {
    return page ? VTE_TERMINAL(g_object_get_data(G_OBJECT(page), "helwan-vte")) : NULL;
}

HelwanTerminalWindow *helwan_window_of(GtkWidget *widget) {
    GtkWidget *top = gtk_widget_get_toplevel(widget);
    return (top && HELWAN_IS_TERMINAL_WINDOW(top)) ? HELWAN_TERMINAL_WINDOW(top) : NULL;
}

VteTerminal *helwan_terminal_window_get_current_vte(HelwanTerminalWindow *self) {
    gint n = gtk_notebook_get_current_page(GTK_NOTEBOOK(self->notebook));
    if (n < 0) return NULL;
    return page_vte(gtk_notebook_get_nth_page(GTK_NOTEBOOK(self->notebook), n));
}

static gboolean in_flatpak(void) {
    return g_file_test("/.flatpak-info", G_FILE_TEST_EXISTS);
}

// المجلد الحالي للتبويب: OSC 7 أولاً، وإلا /proc/<pid>/cwd (يعمل مع أي شل)
gchar *helwan_vte_get_cwd(VteTerminal *terminal) {
    const char *uri = vte_terminal_get_current_directory_uri(terminal);
    if (uri) {
        gchar *path = g_filename_from_uri(uri, NULL, NULL);
        if (path && g_file_test(path, G_FILE_TEST_IS_DIR)) return path;
        g_free(path);
    }
    gint pid = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(terminal), "helwan-pid"));
    if (pid > 0 && !in_flatpak()) {
        gchar *link = g_strdup_printf("/proc/%d/cwd", pid);
        gchar *target = g_file_read_link(link, NULL);
        g_free(link);
        if (target && g_file_test(target, G_FILE_TEST_IS_DIR)) return target;
        g_free(target);
    }
    return NULL;
}

void helwan_terminal_window_new_window(HelwanTerminalWindow *self) {
    VteTerminal *vte = helwan_terminal_window_get_current_vte(self);
    gchar *cwd = vte ? helwan_vte_get_cwd(vte) : NULL;
    gchar *exe = g_file_read_link("/proc/self/exe", NULL);
    gchar *argv[5] = { exe ? exe : (gchar *)"helwan-terminal", NULL, NULL, NULL, NULL };
    if (cwd) { argv[1] = (gchar *)"--working-directory"; argv[2] = cwd; }
    g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
    g_free(cwd);
    g_free(exe);
}

// ---------------------------------------------------------------- العنوان

static void update_title(HelwanTerminalWindow *win, VteTerminal *vte) {
    GtkWidget *page = gtk_widget_get_parent(GTK_WIDGET(vte));
    GtkWidget *label = page ? g_object_get_data(G_OBJECT(page), "helwan-label") : NULL;

    const char *t = vte_terminal_get_window_title(vte);
    gchar *title = (t && *t) ? g_strdup(t) : NULL;
    if (!title) {
        gchar *cwd = helwan_vte_get_cwd(vte);
        title = cwd ? g_path_get_basename(cwd) : g_strdup("Terminal");
        g_free(cwd);
    }
    if (win->fixed_title && *win->fixed_title) {
        if (label) gtk_label_set_text(GTK_LABEL(label), win->fixed_title);
    } else if (label) {
        gtk_label_set_text(GTK_LABEL(label), title);
    }

    if (helwan_terminal_window_get_current_vte(win) == vte) {
        const char *shown = (win->fixed_title && *win->fixed_title) ? win->fixed_title : title;
        gtk_header_bar_set_title(GTK_HEADER_BAR(win->header_bar), shown);
    }
    g_free(title);
}

static void on_title_changed(VteTerminal *vte, gpointer user_data) {
    HelwanTerminalWindow *win = helwan_window_of(GTK_WIDGET(vte));
    (void)user_data;
    if (win) update_title(win, vte);
}

static void on_switch_page(GtkNotebook *nb, GtkWidget *page, guint num, HelwanTerminalWindow *win) {
    (void)nb; (void)num;
    VteTerminal *vte = page_vte(page);
    if (!vte) return;
    update_title(win, vte);
    gtk_widget_grab_focus(GTK_WIDGET(vte));
}

static void update_tabs_visibility(HelwanTerminalWindow *self) {
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(self->notebook),
                               gtk_notebook_get_n_pages(GTK_NOTEBOOK(self->notebook)) > 1);
}

// ---------------------------------------------------------------- المظهر

static void load_style(TabStyle *st, const char *scheme_id, double opacity) {
    gchar *id = scheme_id ? g_strdup(scheme_id) : helwan_cfg_get_string("color-scheme", "helwan-dark");
    st->scheme = helwan_scheme_find(id);
    g_free(id);

    st->opacity = opacity >= 0 ? opacity : helwan_cfg_get_double("opacity", 0.92);
    st->font = g_strdup(helwan_font_string());

    gchar *shape = helwan_cfg_get_string("cursor-shape", "block");
    st->shape = !strcmp(shape, "ibeam") ? VTE_CURSOR_SHAPE_IBEAM
              : !strcmp(shape, "underline") ? VTE_CURSOR_SHAPE_UNDERLINE
              : VTE_CURSOR_SHAPE_BLOCK;
    g_free(shape);
    st->blink = helwan_cfg_get_bool("cursor-blink", TRUE) ? VTE_CURSOR_BLINK_ON : VTE_CURSOR_BLINK_OFF;
    st->scrollback = CLAMP(helwan_cfg_get_int("scrollback-lines", 10000), 0, 1000000);
}

static void apply_style(VteTerminal *vte, const TabStyle *st) {
    apply_font_string(vte, st->font);
    helwan_apply_scheme(vte, st->scheme, st->opacity);
    vte_terminal_set_cursor_shape(vte, st->shape);
    vte_terminal_set_cursor_blink_mode(vte, st->blink);
    vte_terminal_set_scrollback_lines(vte, st->scrollback);
    vte_terminal_set_scroll_on_keystroke(vte, TRUE);
    vte_terminal_set_scroll_on_output(vte, FALSE);
    vte_terminal_set_mouse_autohide(vte, TRUE);
    vte_terminal_set_audible_bell(vte, FALSE);
    vte_terminal_set_allow_hyperlink(vte, TRUE);
    vte_terminal_set_cell_height_scale(vte, 1.05);
    vte_terminal_set_word_char_exceptions(vte, "-,./?%&#:_=+@~");
}

void helwan_terminal_window_apply_settings_ex(HelwanTerminalWindow *self, const char *scheme_id, double opacity) {
    TabStyle st;
    load_style(&st, scheme_id, opacity);
    if (!self->rgba) st.opacity = 1.0;   // بدون compositor لا توجد شفافية حقيقية

    helwan_update_css(st.scheme);

    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(self->notebook));
    for (gint i = 0; i < n; i++) {
        VteTerminal *vte = page_vte(gtk_notebook_get_nth_page(GTK_NOTEBOOK(self->notebook), i));
        if (vte) apply_style(vte, &st);
    }
    g_free(st.font);
}

void helwan_terminal_window_apply_settings(HelwanTerminalWindow *self) {
    helwan_terminal_window_apply_settings_ex(self, NULL, -1.0);
}

// ---------------------------------------------------------------- تشغيل الشل

static const char *find_commands_script(gchar **owned) {
    *owned = NULL;
    const char *env = g_getenv("HELWAN_COMMANDS_FILE");
    if (env && g_file_test(env, G_FILE_TEST_IS_REGULAR)) return env;

    *owned = g_build_filename(HELWAN_DATADIR, "helwan-terminal", "helwan-commands.sh", NULL);
    if (g_file_test(*owned, G_FILE_TEST_IS_REGULAR)) return *owned;
    g_free(*owned);

    const char * const *dirs = g_get_system_data_dirs();
    for (int i = 0; dirs && dirs[i]; i++) {
        *owned = g_build_filename(dirs[i], "helwan-terminal", "helwan-commands.sh", NULL);
        if (g_file_test(*owned, G_FILE_TEST_IS_REGULAR)) return *owned;
        g_free(*owned);
    }
    *owned = NULL;
    return NULL;
}

// يبني argv: أمر مخصص، أو شل المستخدم تلقائياً (bash يحمّل أوامر حلوان)
static gchar **build_argv(char * const *command, const char *workdir, const char **spawn_workdir) {
    GPtrArray *a = g_ptr_array_new();
    *spawn_workdir = workdir;

    if (in_flatpak()) {
        // داخل Flatpak: نشغّل الشل/الأمر على النظام الحقيقي ليرى كل البرامج
        g_ptr_array_add(a, g_strdup("flatpak-spawn"));
        g_ptr_array_add(a, g_strdup("--host"));
        g_ptr_array_add(a, g_strdup("--watch-bus"));
        g_ptr_array_add(a, g_strdup("--env=TERM=xterm-256color"));
        g_ptr_array_add(a, g_strdup("--env=COLORTERM=truecolor"));
        if (workdir) g_ptr_array_add(a, g_strdup_printf("--directory=%s", workdir));
        *spawn_workdir = NULL;
        if (command && command[0]) {
            for (int i = 0; command[i]; i++) g_ptr_array_add(a, g_strdup(command[i]));
        } else {
            g_ptr_array_add(a, g_strdup("sh"));
            g_ptr_array_add(a, g_strdup("-c"));
            g_ptr_array_add(a, g_strdup("s=$(getent passwd \"$(id -u)\" | cut -d: -f7); exec \"${s:-/bin/bash}\" -l"));
        }
    } else if (command && command[0]) {
        for (int i = 0; command[i]; i++) g_ptr_array_add(a, g_strdup(command[i]));
    } else {
        gchar *custom = helwan_cfg_get_string("shell", "");
        const char *env_shell = g_getenv("SHELL");
        gchar *shell = NULL;
        if (custom && *custom) shell = g_find_program_in_path(custom);
        if (!shell && env_shell && *env_shell) shell = g_find_program_in_path(env_shell);
        if (!shell) shell = g_find_program_in_path("bash");
        if (!shell) shell = g_strdup("/bin/sh");
        g_free(custom);

        gchar *base = g_path_get_basename(shell);
        gchar *script = NULL;
        const char *script_path = NULL;
        if (!strcmp(base, "bash") && helwan_cfg_get_bool("use-helwan-commands", TRUE))
            script_path = find_commands_script(&script);

        g_ptr_array_add(a, shell);
        if (script_path) {
            g_ptr_array_add(a, g_strdup("--rcfile"));
            g_ptr_array_add(a, g_strdup(script_path));
            g_ptr_array_add(a, g_strdup("-i"));
        }
        g_free(script);
        g_free(base);
    }
    g_ptr_array_add(a, NULL);
    return (gchar **)g_ptr_array_free(a, FALSE);
}

static gchar **build_envp(void) {
    gchar **envp = g_get_environ();
    envp = g_environ_setenv(envp, "TERM", "xterm-256color", TRUE);
    envp = g_environ_setenv(envp, "COLORTERM", "truecolor", TRUE);
    envp = g_environ_setenv(envp, "TERM_PROGRAM", "helwan-terminal", TRUE);
    envp = g_environ_setenv(envp, "TERM_PROGRAM_VERSION", HELWAN_VERSION, TRUE);
    envp = g_environ_unsetenv(envp, "COLUMNS");
    envp = g_environ_unsetenv(envp, "LINES");
    envp = g_environ_unsetenv(envp, "TERMCAP");
    return envp;
}

static void on_spawn_done(VteTerminal *vte, GPid pid, GError *error, gpointer user_data) {
    (void)user_data;
    if (error) {
        gchar *msg = g_strdup_printf("\r\nHelwan Terminal: failed to start: %s\r\n", error->message);
        vte_terminal_feed(vte, msg, -1);
        g_free(msg);
        return;
    }
    g_object_set_data(G_OBJECT(vte), "helwan-pid", GINT_TO_POINTER(pid));
}

// ---------------------------------------------------------------- إغلاق التبويبات

void helwan_terminal_window_close_page(HelwanTerminalWindow *self, GtkWidget *page) {
    GtkNotebook *nb = GTK_NOTEBOOK(self->notebook);
    gint num = gtk_notebook_page_num(nb, page);
    if (num != -1) gtk_notebook_remove_page(nb, num);

    if (gtk_notebook_get_n_pages(nb) == 0) gtk_widget_destroy(GTK_WIDGET(self));
    else update_tabs_visibility(self);
}

static void on_tab_close_button_clicked(GtkButton *button, gpointer page) {
    (void)button;
    HelwanTerminalWindow *win = helwan_window_of(GTK_WIDGET(page));
    if (win) helwan_terminal_window_close_page(win, GTK_WIDGET(page));
}

static void on_child_exited(VteTerminal *vte, gint status, gpointer user_data) {
    (void)user_data;
    helwan_exit_status = WIFEXITED(status) ? WEXITSTATUS(status)
                       : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 0;

    HelwanTerminalWindow *win = helwan_window_of(GTK_WIDGET(vte));
    if (!win) return;
    if (win->hold) {
        gchar *msg = g_strdup_printf("\r\n[Process exited with status %d]\r\n", helwan_exit_status);
        vte_terminal_feed(vte, msg, -1);
        g_free(msg);
        return;
    }
    helwan_terminal_window_close_page(win, gtk_widget_get_parent(GTK_WIDGET(vte)));
}

// ---------------------------------------------------------------- تبويب جديد

GtkWidget *helwan_terminal_window_new_tab(HelwanTerminalWindow *self, char * const *command_to_execute, const char *workdir) {
    GtkWidget *vte = vte_terminal_new();
    GtkWidget *page = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(page), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(page), TRUE);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(page), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(page), vte);
    g_object_set_data(G_OBJECT(page), "helwan-vte", vte);

    g_signal_connect(vte, "key-press-event", G_CALLBACK(on_terminal_key_press), self);
    g_signal_connect(vte, "button-press-event", G_CALLBACK(on_terminal_button_press), vte);
    g_signal_connect(vte, "scroll-event", G_CALLBACK(on_terminal_scroll), vte);
    g_signal_connect(vte, "child-exited", G_CALLBACK(on_child_exited), NULL);
    g_signal_connect(vte, "window-title-changed", G_CALLBACK(on_title_changed), NULL);
    g_signal_connect(vte, "current-directory-uri-changed", G_CALLBACK(on_title_changed), NULL);
    helwan_setup_links(VTE_TERMINAL(vte));
    helwan_setup_drop(VTE_TERMINAL(vte));

    // المظهر قبل التشغيل
    TabStyle st;
    load_style(&st, NULL, -1.0);
    if (!self->rgba) st.opacity = 1.0;
    apply_style(VTE_TERMINAL(vte), &st);
    g_free(st.font);

    // التسمية + زر الإغلاق
    GtkWidget *label_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *tab_label = gtk_label_new("Terminal");
    gtk_label_set_ellipsize(GTK_LABEL(tab_label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(GTK_LABEL(tab_label), 22);
    GtkWidget *close_button = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(close_button), GTK_RELIEF_NONE);
    gtk_box_pack_start(GTK_BOX(label_box), tab_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(label_box), close_button, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(page), "helwan-label", tab_label);
    g_signal_connect(close_button, "clicked", G_CALLBACK(on_tab_close_button_clicked), page);

    if (!g_object_get_data(G_OBJECT(self->notebook), "helwan-switch-connected")) {
        g_signal_connect(self->notebook, "switch-page", G_CALLBACK(on_switch_page), self);
        g_object_set_data(G_OBJECT(self->notebook), "helwan-switch-connected", GINT_TO_POINTER(1));
    }

    gint idx = gtk_notebook_append_page(GTK_NOTEBOOK(self->notebook), page, label_box);
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(self->notebook), page, TRUE);
    gtk_widget_show_all(label_box);
    gtk_widget_show_all(page);
    update_tabs_visibility(self);

    // مجلد البداية: المطلوب، وإلا مجلد التبويب الحالي (قبل الإضافة)
    gchar *start_dir = NULL;
    if (workdir && g_file_test(workdir, G_FILE_TEST_IS_DIR)) start_dir = g_strdup(workdir);

    const char *spawn_dir = NULL;
    gchar **argv = build_argv(command_to_execute, start_dir, &spawn_dir);
    gchar **envp = build_envp();
    vte_terminal_spawn_async(VTE_TERMINAL(vte), VTE_PTY_DEFAULT, spawn_dir, argv, envp,
                             G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL,
                             on_spawn_done, NULL);
    g_strfreev(argv);
    g_strfreev(envp);
    g_free(start_dir);

    gtk_notebook_set_current_page(GTK_NOTEBOOK(self->notebook), idx);
    gtk_widget_grab_focus(vte);
    return vte;
}

void on_new_tab_button_clicked(GtkButton *button, HelwanTerminalWindow *window) {
    (void)button;
    VteTerminal *cur = helwan_terminal_window_get_current_vte(window);
    gchar *cwd = cur ? helwan_vte_get_cwd(cur) : NULL;
    helwan_terminal_window_new_tab(window, NULL, cwd);
    g_free(cwd);
}
