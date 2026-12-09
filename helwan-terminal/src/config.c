#include "terminal_window.h"

static GSettings *cfg = NULL;
static GSettingsSchema *cfg_schema = NULL;

// يعمل حتى لو الـ schema غير مثبتة أو قديمة (بدون crash): نرجع للقيم الافتراضية
void helwan_config_init(void) {
    if (cfg) return;
    GSettingsSchemaSource *src = g_settings_schema_source_get_default();
    if (!src) return;
    cfg_schema = g_settings_schema_source_lookup(src, "org.helwan_terminal.gschema", TRUE);
    if (!cfg_schema) {
        g_warning("Helwan Terminal: GSettings schema not installed, using defaults.");
        return;
    }
    cfg = g_settings_new_full(cfg_schema, NULL, NULL);
}

static gboolean has_key(const char *key) {
    return cfg && cfg_schema && g_settings_schema_has_key(cfg_schema, key);
}

gchar *helwan_cfg_get_string(const char *key, const char *def) {
    return has_key(key) ? g_settings_get_string(cfg, key) : g_strdup(def);
}
gint helwan_cfg_get_int(const char *key, gint def) {
    return has_key(key) ? g_settings_get_int(cfg, key) : def;
}
gdouble helwan_cfg_get_double(const char *key, gdouble def) {
    return has_key(key) ? g_settings_get_double(cfg, key) : def;
}
gboolean helwan_cfg_get_bool(const char *key, gboolean def) {
    return has_key(key) ? g_settings_get_boolean(cfg, key) : def;
}
void helwan_cfg_set_string(const char *key, const char *value) {
    if (has_key(key)) g_settings_set_string(cfg, key, value);
}
void helwan_cfg_set_int(const char *key, gint value) {
    if (has_key(key)) g_settings_set_int(cfg, key, value);
}
void helwan_cfg_set_double(const char *key, gdouble value) {
    if (has_key(key)) g_settings_set_double(cfg, key, value);
}
void helwan_cfg_set_bool(const char *key, gboolean value) {
    if (has_key(key)) g_settings_set_boolean(cfg, key, value);
}
