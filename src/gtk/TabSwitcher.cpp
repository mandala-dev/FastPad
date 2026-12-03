#include "TabSwitcher.h"
#include <algorithm>
#include <vector>
#include <string>
#include <unordered_map>

namespace
{
struct Switcher
{
    GtkNotebook* book;
    std::vector<GtkWidget*> recent;
    GtkWidget* popup{};
    GtkListBox* list{};
    int index{};

    void dismiss()
    {
        if (popup)
            gtk_widget_destroy(popup);
        popup = nullptr;
    }

    bool cycle(bool backwards)
    {
        if (recent.size() < 2)
            return false;
        if (!popup)
        {
            popup = gtk_popover_new(GTK_WIDGET(book));
            gtk_popover_set_modal(GTK_POPOVER(popup), false);
            gtk_popover_set_position(GTK_POPOVER(popup), GTK_POS_BOTTOM);
            GdkRectangle anchor{gtk_widget_get_allocated_width(GTK_WIDGET(book)) / 2, 0, 1, 1};
            gtk_popover_set_pointing_to(GTK_POPOVER(popup), &anchor);
            list = GTK_LIST_BOX(gtk_list_box_new());
            gtk_container_add(GTK_CONTAINER(popup), GTK_WIDGET(list));
            auto titleFor = [](GtkWidget* page) {
                return GTK_LABEL(g_object_get_data(G_OBJECT(page), "tab-title"));
            };
            auto baseName = [](GtkLabel* title) {
                std::string name = gtk_label_get_text(title);
                return name.starts_with("* ") ? name.substr(2) : name;
            };
            std::unordered_map<std::string, int> counts;
            for (auto* page : recent)
                ++counts[baseName(titleFor(page))];
            for (auto* page : recent)
            {
                auto* title = titleFor(page);
                std::string text = gtk_label_get_text(title);
                if (counts[baseName(title)] > 1)
                {
                    auto* path = gtk_widget_get_tooltip_text(GTK_WIDGET(title));
                    if (path && g_path_is_absolute(path))
                    {
                        auto* parent = g_path_get_dirname(path);
                        text += " (" + std::string(parent) + ")";
                        g_free(parent);
                    }
                    g_free(path);
                }
                auto* label = gtk_label_new(text.c_str());
                gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
                gtk_label_set_max_width_chars(GTK_LABEL(label), 72);
                gtk_widget_set_tooltip_text(label, text.c_str());
                gtk_widget_set_halign(label, GTK_ALIGN_START);
                gtk_widget_set_margin_start(label, 10);
                gtk_widget_set_margin_end(label, 10);
                gtk_list_box_insert(list, label, -1);
            }
            index = 0;
            gtk_widget_show_all(popup);
        }
        int count = static_cast<int>(recent.size());
        index = (index + (backwards ? -1 : 1) + count) % count;
        gtk_list_box_select_row(list, gtk_list_box_get_row_at_index(list, index));
        return true;
    }
};
}

void installTabSwitcher(GtkWindow* frame, GtkNotebook* book)
{
    auto* state = new Switcher{book};
    g_object_set_data_full(G_OBJECT(frame), "tab-switcher", state, [](gpointer data) { delete static_cast<Switcher*>(data); });
    g_signal_connect(book, "switch-page", G_CALLBACK(+[](GtkNotebook*, GtkWidget* page, guint, gpointer data) {
        auto& state = *static_cast<Switcher*>(data);
        state.dismiss();
        std::erase(state.recent, page);
        state.recent.insert(state.recent.begin(), page);
    }), state);
    g_signal_connect(book, "page-removed", G_CALLBACK(+[](GtkNotebook*, GtkWidget* page, guint, gpointer data) {
        auto& state = *static_cast<Switcher*>(data);
        state.dismiss();
        std::erase(state.recent, page);
    }), state);
    g_signal_connect(frame, "key-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventKey* key, gpointer data) -> gboolean {
        auto& state = *static_cast<Switcher*>(data);
        if (state.popup && key->keyval == GDK_KEY_Escape)
        {
            state.dismiss();
            return TRUE;
        }
        auto mods = key->state & gtk_accelerator_get_default_mod_mask();
        if ((mods == GDK_CONTROL_MASK || mods == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) &&
            (key->keyval == GDK_KEY_Tab || key->keyval == GDK_KEY_ISO_Left_Tab))
            return state.cycle(mods & GDK_SHIFT_MASK);
        return FALSE;
    }), state);
    g_signal_connect(frame, "key-release-event", G_CALLBACK(+[](GtkWidget*, GdkEventKey* key, gpointer data) -> gboolean {
        auto& state = *static_cast<Switcher*>(data);
        if (!state.popup || (key->keyval != GDK_KEY_Control_L && key->keyval != GDK_KEY_Control_R))
            return FALSE;
        int target = gtk_notebook_page_num(state.book, state.recent[state.index]);
        state.dismiss();
        gtk_notebook_set_current_page(state.book, target);
        return TRUE;
    }), state);
    g_signal_connect(frame, "focus-out-event", G_CALLBACK(+[](GtkWidget*, GdkEventFocus*, gpointer data) -> gboolean {
        static_cast<Switcher*>(data)->dismiss();
        return FALSE;
    }), state);
}
