#include "Appearance.h"
#include "Theme.h"
#include "Language.h"
#include "../CaptureIndicators.h"
#include "Preferences.h"
#include "../EditorHistory.h"
#include "../ControlCharacterDisplay.h"
#include "Scintilla.h"
#include <algorithm>

void applyEditorTheme(GtkWidget* widget, Scintilla::ScintillaCall& editor)
{
    bool smoothing = Preferences::get().flag("font-smoothing", false);
    auto* options = cairo_font_options_create();
    cairo_font_options_set_antialias(options, smoothing ? CAIRO_ANTIALIAS_SUBPIXEL : CAIRO_ANTIALIAS_NONE);
    gtk_widget_set_font_options(widget, options);
    cairo_font_options_destroy(options);
    editor.SetFontQuality(smoothing ? Scintilla::FontQuality::QualityLcdOptimized : Scintilla::FontQuality::QualityNonAntialiased);
    // Scintilla stores colours in ABGR byte order.
    const bool dark = editorUsesDarkTheme();
    configureControlCharacterDisplay(editor, dark);
    CaptureIndicators::configure(editor, [dark](int color) { return dark ? darkColor(color) : color; });
    const int background = dark ? 0x141312 : 0xFFFFFF;
    editor.StyleSetBack(STYLE_DEFAULT, background);
    editor.StyleSetFore(STYLE_DEFAULT, dark ? 0xD9D1C9 : 0x151515);
    auto* font = pango_font_description_from_string(Preferences::get().font().c_str());
    const char* family = pango_font_description_get_family(font);
    if (family)
        editor.StyleSetFont(STYLE_DEFAULT, family);
    editor.StyleSetBold(STYLE_DEFAULT, pango_font_description_get_weight(font) >= PANGO_WEIGHT_BOLD);
    editor.StyleSetItalic(STYLE_DEFAULT, pango_font_description_get_style(font) != PANGO_STYLE_NORMAL);
    auto size = pango_font_description_get_size(font);
    if (size > 0)
        editor.StyleSetSizeFractional(STYLE_DEFAULT, static_cast<int>(100.0 * size / PANGO_SCALE));
    pango_font_description_free(font);
    editor.StyleClearAll();
    applyRightMargin(editor);
    applyIndentationGuides(editor);
    editor.StyleSetFore(STYLE_INDENTGUIDE, dark ? 0x514C47 : 0xC8C8C8);
    editor.SetEdgeColour(dark ? 0x484441 : 0xCCCCCC);
    editor.StyleSetFore(STYLE_LINENUMBER, 0x898885);
    editor.StyleSetFore(STYLE_BRACELIGHT, dark ? 0x9FE59A : 0x006600);
    editor.StyleSetBold(STYLE_BRACELIGHT, true);
    editor.StyleSetFore(STYLE_BRACEBAD, dark ? 0x727BFF : 0x0000BB);
    editor.StyleSetBold(STYLE_BRACEBAD, true);
    editor.SetFoldMarginColour(true, background);
    editor.SetFoldMarginHiColour(true, background);
    editor.SetCaretLineVisibleAlways(true);
    editor.SetCaretLineHighlightSubLine(false);
    editor.SetCaretLineFrame(1);
    editor.SetCaretLineLayer(Scintilla::Layer::UnderText);
    using Scintilla::Element;
    if (dark)
    {
        editor.SetElementColour(Element::List, 0xFFBBBBBB);
        editor.SetElementColour(Element::ListBack, 0xFF0F0F0F);
        editor.SetElementColour(Element::ListSelected, 0xFFBBBBBB);
        editor.SetElementColour(Element::ListSelectedBack, 0xFF505050);
    }
    else
    {
        for (auto element : {Element::List, Element::ListBack, Element::ListSelected, Element::ListSelectedBack})
            editor.ResetElementColour(element);
    }
    editor.SetElementColour(Scintilla::Element::CaretLineBack, dark ? 0x50FFFFFF : 0x50000000);
    editor.SetElementColour(Scintilla::Element::Caret, dark ? 0xFFBFBEBB : 0xFF151515);
    editor.SetElementColour(Scintilla::Element::SelectionBack, dark ? 0xFF826727 : 0xFFFFCE99);
    editor.SetElementColour(Scintilla::Element::SelectionInactiveBack, dark ? 0xFF534537 : 0xFFDFDFDF);
    editor.SetElementColour(Scintilla::Element::CaretAdditional, dark ? 0xFFD9D1C9 : 0xFF500000);
    editor.CallTipSetBack(dark ? 0x363330 : 0xE1FFFF);
    editor.CallTipSetFore(dark ? 0xD9D1C9 : 0x151515);
    editor.ResetElementColour(Scintilla::Element::SelectionText);
}

bool chooseEditorFont(GtkWindow* parent)
{
    auto* dialog = gtk_font_chooser_dialog_new("Editor Font", parent);
    auto* chooser = GTK_FONT_CHOOSER(dialog);
#if GTK_CHECK_VERSION(3, 24, 0)
    gtk_font_chooser_set_level(chooser, static_cast<GtkFontChooserLevel>(GTK_FONT_CHOOSER_LEVEL_STYLE | GTK_FONT_CHOOSER_LEVEL_SIZE));
#endif
    gtk_font_chooser_set_font(chooser, Preferences::get().font().c_str());
    gtk_font_chooser_set_preview_text(chooser, "int main() { return 0; }");
    bool accepted = gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK;
    if (accepted)
    {
        auto* font = gtk_font_chooser_get_font(chooser);
        if (font)
            Preferences::get().setFont(font);
        else
            accepted = false;
        g_free(font);
    }
    gtk_widget_destroy(dialog);
    return accepted;
}

void applyIndentationGuides(Scintilla::ScintillaCall& editor)
{
    editor.SetIndentationGuides(Preferences::get().flag("indentation-guides", true) ?
        Scintilla::IndentView::LookBoth : Scintilla::IndentView::None);
}

void applyRightMargin(Scintilla::ScintillaCall& editor)
{
    int column = std::clamp(Preferences::get().number("right-margin", 0), 0, 500);
    editor.SetEdgeColumn(column);
    editor.SetEdgeMode(column ? Scintilla::EdgeVisualStyle::Line : Scintilla::EdgeVisualStyle::None);
}

bool chooseRightMargin(GtkWindow* parent)
{
    auto* dialog = gtk_dialog_new_with_buttons("Right Margin", parent, GTK_DIALOG_MODAL,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Apply", GTK_RESPONSE_ACCEPT, nullptr);
    auto* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(row), 12);
    auto* label = gtk_label_new_with_mnemonic("_Column (0 to hide)");
    auto* spin = gtk_spin_button_new_with_range(0, 500, 1);
    gtk_label_set_mnemonic_widget(GTK_LABEL(label), spin);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), Preferences::get().number("right-margin", 0));
    gtk_entry_set_activates_default(GTK_ENTRY(spin), TRUE);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    gtk_container_add(GTK_CONTAINER(row), label);
    gtk_container_add(GTK_CONTAINER(row), spin);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), row);
    gtk_widget_show_all(dialog);
    bool accepted = gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT;
    if (accepted)
    {
        gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
        Preferences::get().setNumber("right-margin", gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin)));
    }
    gtk_widget_destroy(dialog);
    return accepted;
}
