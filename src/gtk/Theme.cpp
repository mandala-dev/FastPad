#include "Theme.h"
#include "Preferences.h"
#include <string>

bool editorUsesDarkTheme()
{
    if (!Preferences::get().flag("system-theme", false))
        return Preferences::get().flag("dark", true);
    gboolean dark = FALSE;
    gchar* name = nullptr;
    g_object_get(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", &dark, "gtk-theme-name", &name, nullptr);
    gchar* lower = g_ascii_strdown(name ? name : "", -1);
    bool result = dark || std::string_view(lower).find("dark") != std::string_view::npos ||
                  std::string_view(lower) == "highcontrastinverse";
    g_free(lower);
    g_free(name);
    return result;
}

void applyThemePreference(GtkApplication* app)
{
    auto* settings = gtk_settings_get_default();
    constexpr auto property = "gtk-application-prefer-dark-theme";
    if (!Preferences::get().flag("system-theme", false))
    {
        g_object_set(settings, property, Preferences::get().flag("dark", true), nullptr);
        return;
    }
    auto* desktop = static_cast<GSettings*>(g_object_get_data(G_OBJECT(app), "desktop-interface"));
    auto* scheme = desktop ? g_settings_get_string(desktop, "color-scheme") : nullptr;
    if (g_strcmp0(scheme, "prefer-dark") == 0 || g_strcmp0(scheme, "prefer-light") == 0)
        g_object_set(settings, property, g_str_equal(scheme, "prefer-dark"), nullptr);
    else
        gtk_settings_reset_property(settings, property);
    g_free(scheme);
}

void monitorTheme(GtkApplication* app, void (*refresh)(GtkApplication*))
{
    auto* source = g_settings_schema_source_get_default();
    auto* schema = source ? g_settings_schema_source_lookup(source, "org.gnome.desktop.interface", TRUE) : nullptr;
    if (schema && g_settings_schema_has_key(schema, "color-scheme"))
    {
        auto* desktop = g_settings_new_full(schema, nullptr, nullptr);
        g_object_set_data_full(G_OBJECT(app), "desktop-interface", desktop, g_object_unref);
        g_signal_connect_object(desktop, "changed::color-scheme", G_CALLBACK(+[](GSettings*, gchar*, GtkApplication* app) {
            if (Preferences::get().flag("system-theme", false))
                applyThemePreference(app);
        }), app, G_CONNECT_DEFAULT);
    }
    if (schema)
        g_settings_schema_unref(schema);
    applyThemePreference(app);
    for (auto signal : {"notify::gtk-theme-name", "notify::gtk-application-prefer-dark-theme"})
        g_signal_connect_object(gtk_settings_get_default(), signal, G_CALLBACK(refresh), app, G_CONNECT_SWAPPED);
}
