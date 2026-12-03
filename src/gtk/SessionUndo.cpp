#include "SessionUndo.h"
#include "TextFormat.h"
#include "../EditorHistory.h"
#include <limits>
#include <vector>

namespace
{
std::string fingerprint(Scintilla::ScintillaCall& editor)
{
    return contentDigest({static_cast<const char*>(editor.CharacterPointer()), static_cast<size_t>(editor.Length())});
}

struct Edit
{
    int type;
    gint64 position;
    std::string text;
};

bool validStep(const Edit& edit, bool reverse, gint64& length)
{
    if (edit.position < 0 || edit.position > length) return false;
    auto size = static_cast<gint64>(edit.text.size());
    bool insertion = (edit.type & 0xff) == 0;
    if (insertion != reverse)
    {
        if (size > std::numeric_limits<gint64>::max() - length) return false;
        length += size;
    }
    else
    {
        if (size > length - edit.position) return false;
        length -= size;
    }
    return true;
}
}

std::string sessionUndoHistory(Scintilla::ScintillaCall& editor)
{
    int count = editor.UndoActions();
    if (count == 0 || editor.UndoSequence() != 0) return {};
    GVariantBuilder edits;
    g_variant_builder_init(&edits, G_VARIANT_TYPE("a(ixs)"));
    for (int i = 0; i < count; ++i)
    {
        int type = editor.UndoActionType(i);
        if ((type & 0xff) > 1)
        {
            g_variant_builder_clear(&edits);
            return {};
        }
        auto bytes = editor.UndoActionText(i);
        auto* encoded = g_base64_encode(reinterpret_cast<const guchar*>(bytes.data()), bytes.size());
        g_variant_builder_add(&edits, "(ixs)", type, static_cast<gint64>(editor.UndoActionPosition(i)), encoded);
        g_free(encoded);
    }
    auto* value = g_variant_ref_sink(g_variant_new("(siiiia(ixs))", fingerprint(editor).c_str(),
        editor.UndoCurrent(), editor.UndoSavePoint(), editor.UndoDetach(), editor.UndoTentative(), &edits));
    auto* serialized = g_variant_print(value, FALSE);
    std::string result(serialized);
    g_free(serialized);
    g_variant_unref(value);
    return result;
}

bool restoreSessionUndo(Scintilla::ScintillaCall& editor, const std::string& history)
{
    if (history.empty()) return false;
    auto* value = g_variant_parse(G_VARIANT_TYPE("(siiiia(ixs))"), history.c_str(), nullptr, nullptr, nullptr);
    if (!value) return false;
    int current, savePoint, detach, tentative;
    const char* hash;
    GVariantIter* iterator;
    g_variant_get(value, "(&siiiia(ixs))", &hash, &current, &savePoint, &detach, &tentative, &iterator);
    auto count = g_variant_iter_n_children(iterator);
    auto inRange = [count](int i) { return i == -1 || (i >= 0 && static_cast<gsize>(i) <= count); };
    bool valid = count && count <= G_MAXINT && current >= 0 && inRange(current) && inRange(savePoint) &&
                 inRange(detach) && inRange(tentative) && fingerprint(editor) == hash;
    std::vector<Edit> edits;
    int type;
    gint64 position;
    const char* encoded;
    while (valid && g_variant_iter_next(iterator, "(ix&s)", &type, &position, &encoded))
    {
        valid = (type & ~0x101) == 0;
        gsize size;
        auto* bytes = g_base64_decode(encoded, &size);
        edits.push_back({type, position, size ? std::string(reinterpret_cast<char*>(bytes), size) : std::string()});
        g_free(bytes);
    }
    g_variant_iter_free(iterator);
    g_variant_unref(value);
    gint64 length = editor.Length();
    for (int i = current; valid && i > 0; --i) valid = validStep(edits[i - 1], true, length);
    for (const auto& edit : edits)
        if (!valid || !validStep(edit, false, length)) return false;
    if (!valid) return false;
    editor.EmptyUndoBuffer();
    for (const auto& edit : edits)
    {
        editor.PushUndoActionType(edit.type, edit.position);
        editor.ChangeLastUndoActionText(edit.text.size(), edit.text.data());
    }
    editor.SetUndoSavePoint(savePoint);
    editor.SetUndoDetach(detach);
    editor.SetUndoTentative(tentative);
    editor.SetUndoCurrent(current);
    return true;
}
