#ifndef HELWAN_TERMINAL_WINDOW_H
#define HELWAN_TERMINAL_WINDOW_H

#include <gtk/gtk.h>
#include <vte/vte.h>

#ifndef HELWAN_VERSION
#define HELWAN_VERSION "0.2.0"
#endif
#ifndef HELWAN_DATADIR
#define HELWAN_DATADIR "/usr/share"
#endif

#define HELWAN_DEFAULT_FONT "JetBrains Mono, Fira Code, Cascadia Mono, Hack, DejaVu Sans Mono, Noto Sans Mono, monospace 11"
#define HELWAN_DEFAULT_FONT_SIZE 11.0

// تعريف النوع الأساسي
G_DECLARE_FINAL_TYPE(HelwanTerminalWindow, helwan_terminal_window, HELWAN, TERMINAL_WINDOW, GtkWindow)

struct _HelwanTerminalWindow {
    GtkWindow parent_instance;
    GtkWidget *notebook;
    GtkWidget *header_bar;
    gboolean   hold;         // --hold: لا تغلق التبويب بعد انتهاء الأمر
    gboolean   rgba;         // الشاشة تدعم الشفافية الحقيقية
    gchar     *fixed_title;  // --title
};

struct _HelwanTerminalWindowClass {
    GtkWindowClass parent_class;
};

// خيارات سطر الأوامر
typedef struct {
    gchar   *workdir;
    gchar   *title;
    gboolean hold;
    gchar  **command;   // NULL = شل تفاعلي
} HelwanOptions;

// ألوان
typedef struct {
    const char *id;
    const char *name;
    const char *fg;
    const char *bg;
    const char *cursor;
    const char *accent;
    const char *palette[16];
} HelwanScheme;

extern int helwan_exit_status;

// الإعدادات (config.c)
void    helwan_config_init(void);
gchar  *helwan_cfg_get_string(const char *key, const char *def);
gint    helwan_cfg_get_int(const char *key, gint def);
gdouble helwan_cfg_get_double(const char *key, gdouble def);
gboolean helwan_cfg_get_bool(const char *key, gboolean def);
void    helwan_cfg_set_string(const char *key, const char *value);
void    helwan_cfg_set_int(const char *key, gint value);
void    helwan_cfg_set_double(const char *key, gdouble value);
void    helwan_cfg_set_bool(const char *key, gboolean value);

// الثيمات (themes.c)
guint               helwan_scheme_count(void);
const HelwanScheme *helwan_scheme_get(guint index);
const HelwanScheme *helwan_scheme_find(const char *id);
void                helwan_apply_scheme(VteTerminal *terminal, const HelwanScheme *scheme, double opacity);
void                helwan_update_css(const HelwanScheme *scheme);

// النافذة والتبويبات (terminal_window.c / tabs.c)
GtkWidget *create_terminal_window(const HelwanOptions *opts);
GtkWidget *helwan_terminal_window_new_tab(HelwanTerminalWindow *self, char * const *command_to_execute, const char *workdir);
void       helwan_terminal_window_close_page(HelwanTerminalWindow *self, GtkWidget *page);
VteTerminal *helwan_terminal_window_get_current_vte(HelwanTerminalWindow *self);
HelwanTerminalWindow *helwan_window_of(GtkWidget *widget);
gchar     *helwan_vte_get_cwd(VteTerminal *terminal);
void       helwan_terminal_window_new_window(HelwanTerminalWindow *self);
void       helwan_terminal_window_apply_settings(HelwanTerminalWindow *self);
void       helwan_terminal_window_apply_settings_ex(HelwanTerminalWindow *self, const char *scheme_id, double opacity);

// الخطوط (font_settings.c)
const char *helwan_font_string(void);
void apply_font_string(VteTerminal *terminal, const char *font_string);
void helwan_set_font_string(const char *font_string);
void increase_font_size(VteTerminal *terminal);
void decrease_font_size(VteTerminal *terminal);
void reset_font_size(VteTerminal *terminal);

// الكيبورد والماوس
gboolean on_terminal_key_press(GtkWidget *widget, GdkEventKey *event, HelwanTerminalWindow *window);
gboolean on_terminal_button_press(GtkWidget *widget, GdkEventButton *event, VteTerminal *terminal);
gboolean on_terminal_scroll(GtkWidget *widget, GdkEventScroll *event, VteTerminal *terminal);
void     helwan_setup_links(VteTerminal *terminal);
void     helwan_setup_drop(VteTerminal *terminal);

// الأزرار
void on_new_tab_button_clicked(GtkButton *button, HelwanTerminalWindow *window);
void create_preferences_dialog(HelwanTerminalWindow *window);
void on_preferences_button_clicked(GtkButton *button, HelwanTerminalWindow *window);
void on_about_button_clicked(GtkButton *button, HelwanTerminalWindow *window);
void on_help_button_clicked(GtkButton *button, HelwanTerminalWindow *window);

#endif
