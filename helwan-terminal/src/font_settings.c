#include "terminal_window.h"
#include <string.h>

static gchar *cached_font_string = NULL;

const char *helwan_font_string(void) {
    if (!cached_font_string)
        cached_font_string = helwan_cfg_get_string("font-family", HELWAN_DEFAULT_FONT);
    if (!cached_font_string || !*cached_font_string) {
        g_free(cached_font_string);
        cached_font_string = g_strdup(HELWAN_DEFAULT_FONT);
    }
    return cached_font_string;
}

void helwan_set_font_string(const char *font_string) {
    if (!font_string || !*font_string) return;
    g_free(cached_font_string);
    cached_font_string = g_strdup(font_string);
    helwan_cfg_set_string("font-family", cached_font_string);
}

void apply_font_string(VteTerminal *terminal, const char *font_string) {
    PangoFontDescription *desc = pango_font_description_from_string(font_string);
    vte_terminal_set_font(terminal, desc);
    pango_font_description_free(desc);
}

// تغيير حجم الخط: يطبَّق على كل التبويبات ويُحفظ
static void change_size(VteTerminal *terminal, double delta, gboolean reset) {
    PangoFontDescription *desc = pango_font_description_from_string(helwan_font_string());
    double size = (double)pango_font_description_get_size(desc) / PANGO_SCALE;
    if (size <= 0) size = HELWAN_DEFAULT_FONT_SIZE;

    size = reset ? HELWAN_DEFAULT_FONT_SIZE : CLAMP(size + delta, 4.0, 72.0);
    pango_font_description_set_size(desc, (gint)(size * PANGO_SCALE));

    gchar *s = pango_font_description_to_string(desc);
    pango_font_description_free(desc);
    helwan_set_font_string(s);
    g_free(s);

    HelwanTerminalWindow *win = helwan_window_of(GTK_WIDGET(terminal));
    if (win) helwan_terminal_window_apply_settings(win);
    else apply_font_string(terminal, helwan_font_string());
}

void increase_font_size(VteTerminal *terminal) { change_size(terminal, 1.0, FALSE); }
void decrease_font_size(VteTerminal *terminal) { change_size(terminal, -1.0, FALSE); }
void reset_font_size(VteTerminal *terminal)    { change_size(terminal, 0.0, TRUE); }
