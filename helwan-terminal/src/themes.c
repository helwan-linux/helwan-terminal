#include "terminal_window.h"
#include <string.h>

// ثيمات الألوان: fg, bg, cursor, accent ثم 16 لون (8 عادية + 8 ساطعة)
static const HelwanScheme schemes[] = {
    { "helwan-dark", "Helwan Dark", "#d6deeb", "#11141c", "#4fd1c5", "#4fd1c5",
      { "#1c2030", "#ff6b81", "#7bd88f", "#ffd479", "#6cb6ff", "#c792ea", "#4fd1c5", "#cfd7e6",
        "#4a5270", "#ff8fa3", "#9be8ab", "#ffe29a", "#8ecbff", "#d9b0f5", "#7fe5db", "#ffffff" } },
    { "tokyo-night", "Tokyo Night", "#c0caf5", "#1a1b26", "#c0caf5", "#7aa2f7",
      { "#15161e", "#f7768e", "#9ece6a", "#e0af68", "#7aa2f7", "#bb9af7", "#7dcfff", "#a9b1d6",
        "#414868", "#f7768e", "#9ece6a", "#e0af68", "#7aa2f7", "#bb9af7", "#7dcfff", "#c0caf5" } },
    { "dracula", "Dracula", "#f8f8f2", "#282a36", "#f8f8f2", "#bd93f9",
      { "#21222c", "#ff5555", "#50fa7b", "#f1fa8c", "#bd93f9", "#ff79c6", "#8be9fd", "#f8f8f2",
        "#6272a4", "#ff6e6e", "#69ff94", "#ffffa5", "#d6acff", "#ff92df", "#a4ffff", "#ffffff" } },
    { "nord", "Nord", "#d8dee9", "#2e3440", "#d8dee9", "#88c0d0",
      { "#3b4252", "#bf616a", "#a3be8c", "#ebcb8b", "#81a1c1", "#b48ead", "#88c0d0", "#e5e9f0",
        "#4c566a", "#bf616a", "#a3be8c", "#ebcb8b", "#81a1c1", "#b48ead", "#8fbcbb", "#eceff4" } },
    { "one-dark", "One Dark", "#abb2bf", "#282c34", "#528bff", "#61afef",
      { "#282c34", "#e06c75", "#98c379", "#e5c07b", "#61afef", "#c678dd", "#56b6c2", "#abb2bf",
        "#5c6370", "#e06c75", "#98c379", "#e5c07b", "#61afef", "#c678dd", "#56b6c2", "#ffffff" } },
    { "gruvbox-dark", "Gruvbox Dark", "#ebdbb2", "#282828", "#ebdbb2", "#fabd2f",
      { "#282828", "#cc241d", "#98971a", "#d79921", "#458588", "#b16286", "#689d6a", "#a89984",
        "#928374", "#fb4934", "#b8bb26", "#fabd2f", "#83a598", "#d3869b", "#8ec07c", "#ebdbb2" } },
    { "solarized-dark", "Solarized Dark", "#93a1a1", "#002b36", "#93a1a1", "#268bd2",
      { "#073642", "#dc322f", "#859900", "#b58900", "#268bd2", "#d33682", "#2aa198", "#eee8d5",
        "#586e75", "#cb4b16", "#859900", "#b58900", "#268bd2", "#6c71c4", "#2aa198", "#fdf6e3" } },
    { "helwan-light", "Helwan Light", "#2b303b", "#fafafa", "#2b6cb0", "#2b6cb0",
      { "#2b303b", "#d1365a", "#2e9e5b", "#b58900", "#2b6cb0", "#8e44ad", "#1a9a94", "#cfd7e6",
        "#65737e", "#e0506f", "#3fb56e", "#d19a00", "#3b82d6", "#a05bc4", "#2bb3ac", "#ffffff" } },
};

guint helwan_scheme_count(void) { return G_N_ELEMENTS(schemes); }

const HelwanScheme *helwan_scheme_get(guint index) {
    return index < G_N_ELEMENTS(schemes) ? &schemes[index] : &schemes[0];
}

const HelwanScheme *helwan_scheme_find(const char *id) {
    if (id) {
        for (guint i = 0; i < G_N_ELEMENTS(schemes); i++)
            if (strcmp(schemes[i].id, id) == 0) return &schemes[i];
    }
    return &schemes[0];
}

void helwan_apply_scheme(VteTerminal *terminal, const HelwanScheme *scheme, double opacity) {
    GdkRGBA fg, bg, cursor, palette[16];
    gdk_rgba_parse(&fg, scheme->fg);
    gdk_rgba_parse(&bg, scheme->bg);
    gdk_rgba_parse(&cursor, scheme->cursor);
    for (int i = 0; i < 16; i++) gdk_rgba_parse(&palette[i], scheme->palette[i]);

    bg.alpha = CLAMP(opacity, 0.0, 1.0);   // الشفافية للخلفية فقط، النص يبقى واضح
    vte_terminal_set_colors(terminal, &fg, &bg, palette, 16);
    vte_terminal_set_color_cursor(terminal, &cursor);
}

static void to_hex(double r, double g, double b, char out[8]) {
    g_snprintf(out, 8, "#%02x%02x%02x", (int)(CLAMP(r, 0, 1) * 255 + 0.5),
               (int)(CLAMP(g, 0, 1) * 255 + 0.5), (int)(CLAMP(b, 0, 1) * 255 + 0.5));
}

// CSS لشريط العنوان والتبويبات حسب الثيم
void helwan_update_css(const HelwanScheme *scheme) {
    static GtkCssProvider *provider = NULL;
    GdkRGBA fg, bg;
    gdk_rgba_parse(&fg, scheme->fg);
    gdk_rgba_parse(&bg, scheme->bg);

    char bar[8], text[8];
    const double k = 0.07;  // مزج بسيط بين الخلفية والنص ليتميز الشريط
    to_hex(bg.red * (1 - k) + fg.red * k, bg.green * (1 - k) + fg.green * k,
           bg.blue * (1 - k) + fg.blue * k, bar);
    to_hex(fg.red, fg.green, fg.blue, text);

    gchar *css = g_strdup_printf(
        "window.helwan-window { background-color: transparent; }\n"
        "window.helwan-window headerbar { background: %1$s; color: %2$s; border: none;"
        "  border-bottom: 1px solid alpha(%2$s, 0.10); box-shadow: none; }\n"
        "window.helwan-window headerbar .title, window.helwan-window headerbar label { color: %2$s; font-weight: 600; }\n"
        "window.helwan-window headerbar button { color: %2$s; background: transparent; border: none;"
        "  box-shadow: none; text-shadow: none; border-radius: 8px; }\n"
        "window.helwan-window headerbar button:hover { background: alpha(%3$s, 0.22); }\n"
        "window.helwan-window notebook > header { background: %1$s; border: none; padding: 0 4px; }\n"
        "window.helwan-window notebook > header > tabs > tab { padding: 3px 10px; margin: 3px 2px;"
        "  border: none; border-radius: 8px; background: transparent; color: alpha(%2$s, 0.65); min-height: 0; }\n"
        "window.helwan-window notebook > header > tabs > tab:hover { background: alpha(%2$s, 0.08); }\n"
        "window.helwan-window notebook > header > tabs > tab:checked { background: alpha(%3$s, 0.22);"
        "  color: %2$s; box-shadow: inset 0 -2px %3$s; }\n"
        "window.helwan-window notebook > header > tabs > tab label { color: inherit; }\n"
        "window.helwan-window notebook > header > tabs > tab button { padding: 0; min-width: 18px;"
        "  min-height: 18px; border-radius: 9px; color: inherit; background: transparent; border: none; box-shadow: none; }\n"
        "window.helwan-window notebook > header > tabs > tab button:hover { background: alpha(%2$s, 0.15); }\n"
        "window.helwan-window notebook > stack, window.helwan-window scrolledwindow { background: transparent; }\n",
        bar, text, scheme->accent);

    if (!provider) {
        provider = gtk_css_provider_new();
        GdkScreen *screen = gdk_screen_get_default();
        if (screen)
            gtk_style_context_add_provider_for_screen(screen, GTK_STYLE_PROVIDER(provider),
                                                      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    GError *err = NULL;
    if (!gtk_css_provider_load_from_data(provider, css, -1, &err)) {
        g_warning("Helwan Terminal CSS: %s", err ? err->message : "unknown error");
        g_clear_error(&err);
    }
    g_free(css);
}
