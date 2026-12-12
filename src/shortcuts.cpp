#include "shortcuts.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QSet>
#include <QStringList>

namespace Shortcuts {
namespace {

const char *kStartMarker = "-- >>> nexus-managed-shortcuts >>>";
const char *kEndMarker = "-- <<< nexus-managed-shortcuts <<<";

QHash<int, QString> keyCodeNames()
{
    QHash<int, QString> names;
    const QString digits = "1234567890";
    for (int i = 0; i < digits.size(); ++i)
        names.insert(10 + i, QString(digits.at(i)));
    names.insert(20, "MINUS");
    names.insert(21, "EQUAL");
    names.insert(22, "BACKSPACE");
    names.insert(23, "TAB");
    names.insert(24, "Q"); names.insert(25, "W"); names.insert(26, "E");
    names.insert(27, "R"); names.insert(28, "T"); names.insert(29, "Y");
    names.insert(30, "U"); names.insert(31, "I"); names.insert(32, "O");
    names.insert(33, "P");
    names.insert(34, "BRACKETLEFT");
    names.insert(35, "BRACKETRIGHT");
    names.insert(36, "RETURN");
    names.insert(38, "A"); names.insert(39, "S"); names.insert(40, "D");
    names.insert(41, "F"); names.insert(42, "G"); names.insert(43, "H");
    names.insert(44, "J"); names.insert(45, "K"); names.insert(46, "L");
    names.insert(47, "SEMICOLON");
    names.insert(48, "APOSTROPHE");
    names.insert(49, "GRAVE");
    names.insert(51, "BACKSLASH");
    names.insert(52, "Z"); names.insert(53, "X"); names.insert(54, "C");
    names.insert(55, "V"); names.insert(56, "B"); names.insert(57, "N");
    names.insert(58, "M");
    names.insert(59, "COMMA");
    names.insert(60, "PERIOD");
    names.insert(61, "SLASH");
    names.insert(65, "SPACE");
    names.insert(9, "ESCAPE");
    names.insert(67, "F1"); names.insert(68, "F2"); names.insert(69, "F3");
    names.insert(70, "F4"); names.insert(71, "F5"); names.insert(72, "F6");
    names.insert(73, "F7"); names.insert(74, "F8"); names.insert(75, "F9");
    names.insert(76, "F10"); names.insert(95, "F11"); names.insert(96, "F12");
    names.insert(110, "HOME");
    names.insert(111, "UP");
    names.insert(112, "PAGEUP");
    names.insert(113, "LEFT");
    names.insert(114, "RIGHT");
    names.insert(115, "END");
    names.insert(116, "DOWN");
    names.insert(117, "PAGEDOWN");
    names.insert(118, "INSERT");
    names.insert(119, "DELETE");
    return names;
}

const QHash<int, QString> &keyCodeTable()
{
    static const QHash<int, QString> names = keyCodeNames();
    return names;
}

QString aliasKey(const QString &key)
{
    const QString upper = key.toUpper();
    if (upper == "~")
        return "GRAVE";
    if (upper == ",")
        return "COMMA";
    if (upper == ".")
        return "PERIOD";
    if (upper == "/")
        return "SLASH";
    if (upper == "-")
        return "MINUS";
    if (upper == "=")
        return "EQUAL";
    if (upper == ";")
        return "SEMICOLON";
    if (upper == "'")
        return "APOSTROPHE";
    if (upper == "\\")
        return "BACKSLASH";
    if (upper == "[")
        return "BRACKETLEFT";
    if (upper == "]")
        return "BRACKETRIGHT";
    return upper;
}

struct ParsedChord {
    int modmask = 0;
    QString key;
};

ParsedChord parseChord(const QString &keys)
{
    ParsedChord parsed;
    const QStringList parts = keys.split('+');
    for (QString part : parts) {
        part = part.trimmed();
        if (part.isEmpty())
            continue;
        const QString upper = part.toUpper();
        if (upper == "SUPER" || upper == "META" || upper == "WIN")
            parsed.modmask |= 64;
        else if (upper == "CTRL" || upper == "CONTROL")
            parsed.modmask |= 4;
        else if (upper == "ALT" || upper == "MOD1")
            parsed.modmask |= 8;
        else if (upper == "SHIFT")
            parsed.modmask |= 1;
        else
            parsed.key = part;
    }
    return parsed;
}

QString modsText(int modmask)
{
    QStringList parts;
    if (modmask & 64)
        parts << "SUPER";
    if (modmask & 4)
        parts << "CTRL";
    if (modmask & 8)
        parts << "ALT";
    if (modmask & 1)
        parts << "SHIFT";
    return parts.join(" + ");
}

bool containsAny(const QString &text, const QStringList &needles)
{
    for (const QString &needle : needles)
        if (text.contains(needle))
            return true;
    return false;
}

} // namespace

QString canonicalKey(const QString &key)
{
    QString value = key.trimmed();
    if (value.startsWith("code:", Qt::CaseInsensitive)) {
        const int number = value.mid(5).toInt();
        const auto it = keyCodeTable().constFind(number);
        if (it != keyCodeTable().constEnd())
            return it.value();
        return "CODE:" + QString::number(number);
    }
    return aliasKey(value);
}

QString displayKey(const QString &key)
{
    QString value = key.trimmed();
    if (value.startsWith("code:", Qt::CaseInsensitive)) {
        const int number = value.mid(5).toInt();
        const auto it = keyCodeTable().constFind(number);
        if (it != keyCodeTable().constEnd())
            return it.value();
        return "code:" + QString::number(number);
    }

    const QString lower = value.toLower();
    static const QHash<QString, QString> aliases{
        {"grave", "GRAVE"}, {"comma", "COMMA"}, {"period", "PERIOD"},
        {"slash", "SLASH"}, {"minus", "MINUS"}, {"equal", "EQUAL"},
        {"semicolon", "SEMICOLON"}, {"apostrophe", "APOSTROPHE"},
        {"backslash", "BACKSLASH"}, {"bracketleft", "BRACKETLEFT"},
        {"bracketright", "BRACKETRIGHT"}, {"return", "RETURN"},
        {"enter", "RETURN"}, {"space", "SPACE"}, {"tab", "TAB"},
        {"escape", "ESCAPE"}, {"backspace", "BACKSPACE"}, {"delete", "DELETE"},
        {"home", "HOME"}, {"end", "END"}, {"pageup", "PAGEUP"},
        {"pagedown", "PAGEDOWN"}, {"insert", "INSERT"}, {"print", "PRINT"},
        {"left", "LEFT"}, {"right", "RIGHT"}, {"up", "UP"}, {"down", "DOWN"},
        {"menu", "MENU"}
    };
    const auto alias = aliases.constFind(lower);
    if (alias != aliases.constEnd())
        return alias.value();
    if (value.size() == 1 && value.at(0).isLetterOrNumber())
        return value.toUpper();
    return value;
}

QString canonicalChord(const QString &keys)
{
    const ParsedChord parsed = parseChord(keys);
    QString result;
    if (parsed.modmask & 64)
        result += "SUPER+";
    if (parsed.modmask & 4)
        result += "CTRL+";
    if (parsed.modmask & 8)
        result += "ALT+";
    if (parsed.modmask & 1)
        result += "SHIFT+";
    result += canonicalKey(parsed.key);
    return result;
}

QString displayChord(const QString &keys)
{
    const ParsedChord parsed = parseChord(keys);
    const QString mods = modsText(parsed.modmask);
    const QString key = displayKey(parsed.key);
    if (mods.isEmpty())
        return key;
    return mods + " + " + key;
}

QString categoryFor(const QString &description, bool custom)
{
    if (custom)
        return "Custom";

    const QString text = description.toLower();
    if (containsAny(text, {"workspace", "scratchpad", "quake console", "monitor"}))
        return "Workspaces";
    if (containsAny(text, {"volume", "mute", "brightness", "backlight", "media",
                           "track", "microphone", "touchpad", "dictation",
                           "input language"}))
        return "Media & input";
    if (containsAny(text, {"terminal", "browser", "file manager", "editor",
                           "calculator", "music", "signal", "obsidian", "omawrite",
                           "passwords", "chatgpt", "grok", "calendar", "email",
                           "youtube", "whatsapp", "messages", "photos", "maps",
                           "docker", "activity", "agent", "emojis", "theme",
                           "background", "keybindings", "menu"}))
        return "Apps & menus";
    if (containsAny(text, {"window", "full screen", "full width", "focus", "swap",
                           "layout", "pop", "pseudo", "resize", "minimize",
                           "close", "tile", "floating", "group", "transparency",
                           "gaps", "split"}))
        return "Windows";
    if (containsAny(text, {"lock", "power", "screenshot", "screenrecording",
                           "notification", "reminder", "time", "battery", "weather",
                           "clipboard", "copy", "paste", "cut", "select all",
                           "zoom", "share", "transcode", "bar panel", "top bar"}))
        return "System";
    return "Other";
}

int categoryRank(const QString &category)
{
    if (category == "Apps & menus")
        return 0;
    if (category == "Windows")
        return 1;
    if (category == "Workspaces")
        return 2;
    if (category == "Media & input")
        return 3;
    if (category == "System")
        return 4;
    if (category == "Custom")
        return 5;
    return 6;
}

QString luaQuote(const QString &value)
{
    QString result;
    result.reserve(value.size() + 2);
    result += '"';
    for (const QChar character : value) {
        switch (character.unicode()) {
        case '\\': result += "\\\\"; break;
        case '"': result += "\\\""; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default: result += character; break;
        }
    }
    result += '"';
    return result;
}

QString baseId(const QString &keys, const QString &description)
{
    const QByteArray digest = QCryptographicHash::hash(
        (keys + QChar(0x1f) + description).toUtf8(), QCryptographicHash::Sha1).toHex();
    return "base-" + QString::fromLatin1(digest.left(12));
}

QString borrowFileFor(const QString &description)
{
    if (description == "Select all" || description == "Universal copy"
        || description == "Universal paste" || description == "Universal cut") {
        return "default/hypr/bindings/clipboard.lua";
    }
    if (description == "Direct input for the terminal prefix")
        return "default/hypr/bindings/input-method.lua";
    if (description == "Zoom in" || description == "Reset zoom")
        return "default/hypr/bindings/utilities.lua";
    return {};
}

QString optionsToLua(const QJsonObject &options)
{
    QStringList enabled;
    const QStringList keys{"locked", "repeating", "mouse", "release", "transparent",
                           "ignore_mods", "non_consuming", "long_press", "click", "drag"};
    for (const QString &key : keys)
        if (options.value(key).toBool(false))
            enabled << QString("%1 = true").arg(key);
    if (enabled.isEmpty())
        return {};
    return "{ " + enabled.join(", ") + " }";
}

QString managedBlock(const QJsonObject &metadata)
{
    const QJsonArray overrides = metadata.value("overrides").toArray();
    const QJsonArray customs = metadata.value("custom").toArray();
    if (overrides.isEmpty() && customs.isEmpty())
        return {};

    bool needsBorrow = false;
    for (const auto &entry : overrides) {
        if (entry.toObject().value("kind").toString() == "borrow") {
            needsBorrow = true;
            break;
        }
    }

    QString block;
    block += QString(kStartMarker) + "\n";
    block += "-- Generated by Nexus from ~/.config/nexus/keybindings.json. Edit shortcuts in Nexus.\n";

    if (needsBorrow) {
        block += "local function nexus_borrow(relative, description)\n";
        block += "  local saved = o.bind\n";
        block += "  local found = nil\n";
        block += "  o.bind = function(_, desc, action, options)\n";
        block += "    if desc == description and found == nil then\n";
        block += "      found = { action = action, options = options }\n";
        block += "    end\n";
        block += "  end\n";
        block += "  local ok, err = pcall(dofile, (os.getenv(\"OMARCHY_PATH\") or \"/usr/share/omarchy\") .. \"/\" .. relative)\n";
        block += "  o.bind = saved\n";
        block += "  if not ok then error(\"Nexus: \" .. tostring(err)) end\n";
        block += "  return found\n";
        block += "end\n";
    }

    int borrowIndex = 0;
    for (const auto &entry : overrides) {
        const QJsonObject item = entry.toObject();
        const QString sourceKeys = item.value("sourceKeys").toString();
        const QString keys = item.value("keys").toString();
        const QString description = item.value("description").toString();
        const QString kind = item.value("kind").toString();
        const QString action = item.value("action").toString();
        const QJsonObject options = item.value("options").toObject();

        if (sourceKeys.isEmpty() || keys.isEmpty() || description.isEmpty())
            continue;
        block += QString("hl.unbind(%1)\n").arg(luaQuote(sourceKeys));

        if (kind == "borrow") {
            QString file = item.value("borrowFile").toString();
            if (file.isEmpty())
                file = borrowFileFor(description);
            ++borrowIndex;
            const QString variable = QString("nexus_borrowed_%1").arg(borrowIndex);
            block += QString("local %1 = nexus_borrow(%2, %3)\n")
                         .arg(variable, luaQuote(file), luaQuote(description));
            block += QString("if %1 == nil then error(%2) end\n")
                         .arg(variable, luaQuote("Nexus: could not borrow " + description));
            block += QString("o.bind(%1, %2, %3.action, %3.options)\n")
                         .arg(luaQuote(keys), luaQuote(description), variable);
        } else if (kind == "exec") {
            const QString optionsText = optionsToLua(options);
            block += QString("o.bind(%1, %2, %3%4)\n")
                         .arg(luaQuote(keys), luaQuote(description), luaQuote(action),
                              optionsText.isEmpty() ? QString() : ", " + optionsText);
        } else if (kind == "lua") {
            const QString optionsText = optionsToLua(options);
            block += QString("o.bind(%1, %2, %3%4)\n")
                         .arg(luaQuote(keys), luaQuote(description), action,
                              optionsText.isEmpty() ? QString() : ", " + optionsText);
        }
    }

    for (const auto &entry : customs) {
        const QJsonObject item = entry.toObject();
        const QString keys = item.value("keys").toString();
        const QString description = item.value("description").toString();
        const QString command = item.value("command").toString();
        if (keys.isEmpty() || description.isEmpty() || command.isEmpty())
            continue;
        block += QString("o.bind(%1, %2, %3)\n")
                     .arg(luaQuote(keys), luaQuote(description), luaQuote(command));
    }

    block += QString(kEndMarker) + "\n";
    return block;
}

QString stripManagedBlock(const QString &content, bool *found, QString &error)
{
    if (found)
        *found = false;
    const int start = content.indexOf(kStartMarker);
    if (start < 0)
        return content;
    const int end = content.indexOf(kEndMarker, start);
    if (end < 0) {
        error = "The Nexus shortcut block has no end marker.";
        return content;
    }

    const int lineStart = content.lastIndexOf('\n', start) + 1;
    int lineEnd = content.indexOf('\n', end);
    if (lineEnd < 0)
        lineEnd = content.size();
    else
        ++lineEnd;

    QString before = content.left(lineStart);
    QString after = content.mid(lineEnd);
    if (before.endsWith("\n\n") && after.startsWith("\n"))
        after.remove(0, 1);

    if (found)
        *found = true;
    return before + after;
}

QString withManagedBlock(const QString &content, const QString &block, QString &error)
{
    bool found = false;
    QString stripped = stripManagedBlock(content, &found, error);
    if (!error.isEmpty())
        return content;
    if (block.isEmpty())
        return stripped;

    if (!stripped.isEmpty() && !stripped.endsWith('\n'))
        stripped += '\n';
    if (!stripped.isEmpty() && !stripped.endsWith("\n\n"))
        stripped += '\n';
    stripped += block;
    if (!stripped.endsWith('\n'))
        stripped += '\n';
    return stripped;
}

} // namespace Shortcuts
