#include "backend.h"

#include "settings.h"
#include "shortcuts.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUuid>
#include <QSysInfo>
#include <QTime>
#include <QtConcurrent/QtConcurrent>

#include <algorithm>

namespace {

QString translate(const char *text) {
    return QCoreApplication::translate("Backend", text);
}

QString resolveExecutable(const QString &program) {
    if (program.contains('/'))
        return program;
    const QString found = QStandardPaths::findExecutable(program);
    if (!found.isEmpty())
        return found;
    const QString bundled = "/usr/share/omarchy/bin/" + program;
    if (QFileInfo(bundled).isExecutable())
        return bundled;
    return program;
}

struct Result {
    QString out;
    QString err;
    int code = -1;

    bool ok() const { return code == 0; }
};

Result run(const QString &program, const QStringList &arguments, int timeout = 1500) {
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // Parse every probe in the C locale so labels and numbers are stable.
    environment.insert("LC_ALL", "C");
    process.setProcessEnvironment(environment);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(resolveExecutable(program), arguments);
    if (!process.waitForStarted(500)) {
        Result result;
        result.err = process.errorString();
        return result;
    }
    if (!process.waitForFinished(timeout)) {
        process.kill();
        process.waitForFinished(400);
        Result result;
        result.out = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
        result.err = QString::fromUtf8(process.readAllStandardError()).trimmed();
        return result;
    }
    Result result;
    result.out = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    result.err = QString::fromUtf8(process.readAllStandardError()).trimmed();
    result.code = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    return result;
}

QString readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

bool readJsonObject(const QString &path, QJsonObject &object) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    object = document.object();
    return true;
}

// Omarchy's shell.json uses two-space indentation. Qt only offers four, so
// halve the leading indentation rather than reformatting the user's file.
QByteArray prettyJson2(const QJsonObject &object) {
    const QStringList lines = QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented))
                                  .split('\n');
    QStringList result;
    for (QString line : lines) {
        int spaces = 0;
        while (spaces < line.size() && line.at(spaces) == ' ')
            ++spaces;
        if (spaces > 0)
            line = QString(spaces / 2, ' ') + line.mid(spaces);
        result.append(line);
    }
    return result.join('\n').toUtf8();
}

bool writeJsonObject(const QString &path, const QJsonObject &object,
                     QFileDevice::Permissions permissions, QString &error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        error = file.errorString();
        return false;
    }
    const QByteArray data = prettyJson2(object);
    if (file.write(data) != data.size()) {
        error = translate("Could not write the configuration file.");
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        error = file.errorString();
        return false;
    }
    if (permissions != QFileDevice::Permissions())
        QFile::setPermissions(path, permissions);
    return true;
}

QString idleDuration(int seconds) {
    if (seconds <= 0)
        return translate("Never");
    const int precision = seconds % 60 == 0 ? 0 : 1;
    return QString::number(seconds / 60.0, 'f', precision) + " " + translate("min");
}

QString shellConfigPath() {
    return QDir::homePath() + "/.config/omarchy/shell.json";
}

QString idleConfigPath() {
    return QDir::homePath() + "/.config/nexus/idle.json";
}

QString shortcutBindingsPath() {
    const QByteArray override = qgetenv("NEXUS_BINDINGS_FILE");
    if (!override.isEmpty())
        return QString::fromLocal8Bit(override);
    return QDir::homePath() + "/.config/hypr/bindings.lua";
}

QString shortcutMetadataPath() {
    const QByteArray override = qgetenv("NEXUS_KEYBINDINGS_FILE");
    if (!override.isEmpty())
        return QString::fromLocal8Bit(override);
    return QDir::homePath() + "/.config/nexus/keybindings.json";
}

QString shortcutBackupPath() {
    return shortcutBindingsPath() + ".bak.nexus";
}

bool writeTextFile(const QString &path, const QString &text,
                   QFileDevice::Permissions permissions, QString &error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        error = file.errorString();
        return false;
    }
    const QByteArray data = text.toUtf8();
    if (file.write(data) != data.size()) {
        error = translate("Could not write the configuration file.");
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        error = file.errorString();
        return false;
    }
    if (permissions != QFileDevice::Permissions())
        QFile::setPermissions(path, permissions);
    return true;
}

struct ScannedBinding {
    int modmask = 0;
    QString keys;
    QString key;
    QString description;
    QString kind;
    QString action;
    QJsonObject options;
    bool advanced = false;
};

QList<ScannedBinding> scanShortcuts(QString &error) {
    QFile script(":/keybindings-scan.lua");
    if (!script.open(QIODevice::ReadOnly)) {
        error = translate("Nexus could not read its shortcut scanner.");
        return {};
    }

    QTemporaryFile file(QDir::tempPath() + "/nexus-scan-XXXXXX.lua");
    file.setAutoRemove(true);
    if (!file.open()) {
        error = translate("Nexus could not create its shortcut scanner.");
        return {};
    }
    file.write(script.readAll());
    file.flush();

    const Result result = run("lua", {"-E", file.fileName()}, 15000);
    if (!result.err.isEmpty())
        error = result.err;
    if (result.out.isEmpty()) {
        if (error.isEmpty())
            error = translate("Nexus could not read Omarchy's shortcuts.");
        return {};
    }

    QList<ScannedBinding> bindings;
    const QStringList lines = result.out.split('\n');
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(line.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            if (error.isEmpty())
                error = translate("Nexus received unreadable shortcut data.");
            continue;
        }
        const QJsonObject object = document.object();
        ScannedBinding binding;
        binding.modmask = object.value("modmask").toInt();
        binding.keys = object.value("keys").toString();
        binding.key = object.value("key").toString();
        binding.description = object.value("description").toString();
        binding.kind = object.value("kind").toString();
        binding.action = object.value("action").toString();
        binding.advanced = object.value("advanced").toBool(false);
        const QStringList flags{"locked", "repeating", "mouse", "release", "transparent",
                                "ignore_mods", "non_consuming"};
        for (const QString &flag : flags)
            if (object.value(flag).toBool(false))
                binding.options.insert(flag, true);
        bindings.append(binding);
    }
    if (bindings.isEmpty() && error.isEmpty())
        error = translate("Nexus could not read Omarchy's shortcuts.");
    return bindings;
}

QJsonObject readShortcutMetadata(QString &error) {
    QJsonObject metadata;
    if (QFileInfo::exists(shortcutMetadataPath())) {
        if (!readJsonObject(shortcutMetadataPath(), metadata)) {
            error = translate("Could not read ~/.config/nexus/keybindings.json.");
            return {};
        }
    }
    if (!metadata.value("overrides").isArray())
        metadata.insert("overrides", QJsonArray());
    if (!metadata.value("custom").isArray())
        metadata.insert("custom", QJsonArray());
    if (!metadata.contains("version"))
        metadata.insert("version", 1);
    return metadata;
}

void sortShortcutRows(QVariantList &rows) {
    std::sort(rows.begin(), rows.end(), [](const QVariant &left, const QVariant &right) {
        const QVariantMap a = left.toMap();
        const QVariantMap b = right.toMap();
        const int rankA = Shortcuts::categoryRank(a.value("category").toString());
        const int rankB = Shortcuts::categoryRank(b.value("category").toString());
        if (rankA != rankB)
            return rankA < rankB;
        const int description = QString::compare(a.value("description").toString(),
                                                 b.value("description").toString(),
                                                 Qt::CaseInsensitive);
        if (description != 0)
            return description < 0;
        return QString::compare(a.value("displayKeys").toString(),
                                b.value("displayKeys").toString(),
                                Qt::CaseInsensitive) < 0;
    });
}

QVariantList demoShortcuts() {
    QVariantList rows;
    auto add = [&](const QString &id, const QString &keys, const QString &description,
                   const QString &kind, const QString &action, const QString &category,
                   bool custom, bool overridden, const QJsonObject &options) {
        QVariantMap row;
        row.insert("id", id);
        row.insert("keys", keys);
        row.insert("displayKeys", Shortcuts::displayChord(keys));
        row.insert("description", description);
        row.insert("category", category);
        row.insert("kind", kind);
        row.insert("action", action);
        row.insert("options", options);
        row.insert("sourceKeys", keys);
        row.insert("sourceDescription", description);
        row.insert("custom", custom);
        row.insert("overridden", overridden);
        row.insert("shared", false);
        row.insert("editable", true);
        row.insert("advanced", false);
        row.insert("borrowFile", QString());
        row.insert("overrideId", overridden ? QString("demo-override") : QString());
        row.insert("customId", custom ? QString("demo-custom") : QString());
        rows.append(row);
    };

    const QJsonObject noOptions;
    QJsonObject repeatOptions;
    repeatOptions.insert("locked", true);
    repeatOptions.insert("repeating", true);

    add("base-demo-terminal", "SUPER + RETURN", "Terminal", "exec",
        "omarchy-launch-terminal", "Apps & menus", false, false, noOptions);
    add("base-demo-browser", "SUPER + SHIFT + RETURN", "Browser", "exec",
        "uwsm-app -- chromium", "Apps & menus", false, false, noOptions);
    add("base-demo-files", "SUPER + SHIFT + F", "File manager", "exec",
        "uwsm-app -- nautilus", "Apps & menus", false, false, noOptions);
    add("base-demo-keybindings", "SUPER + K", "Keybindings", "exec",
        "omarchy-menu-keybindings", "Apps & menus", false, false, noOptions);
    add("base-demo-theme", "SUPER + CTRL + T", "Theme menu", "lua",
        "hl.dsp.global(\"omarchy:menu.theme\")", "Apps & menus", false, false, noOptions);
    add("base-demo-emojis", "SUPER + CTRL + E", "Emojis", "lua",
        "hl.dsp.global(\"omarchy:panel.omarchy.emojis\")", "Apps & menus", false, false, noOptions);

    add("base-demo-close", "SUPER + W", "Close window", "lua",
        "hl.dsp.window.close()", "Windows", false, false, noOptions);
    add("base-demo-fullscreen", "SUPER + F", "Full screen", "lua",
        "hl.dsp.window.fullscreen({ mode = \"fullscreen\" })", "Windows", false, false, noOptions);
    add("base-demo-float", "SUPER + T", "Toggle window floating/tiling", "lua",
        "hl.dsp.window.float({ action = \"toggle\" })", "Windows", false, false, noOptions);
    add("base-demo-focus", "SUPER + LEFT", "Focus on left window", "lua",
        "hl.dsp.focus({ direction = \"l\" })", "Windows", false, false, noOptions);
    add("base-demo-resize", "SUPER + code:20", "Expand window left", "lua",
        "hl.dsp.window.resize({ x = -100, y = 0, relative = true })", "Windows", false, false, noOptions);

    add("base-demo-ws1", "SUPER + code:10", "Switch to workspace 1", "lua",
        "o.workspaces.focus(1)", "Workspaces", false, false, noOptions);
    add("base-demo-move1", "SUPER + SHIFT + code:10", "Move window to workspace 1", "lua",
        "o.workspaces.move_window(1)", "Workspaces", false, false, noOptions);
    add("base-demo-nextws", "SUPER + TAB", "Next workspace", "lua",
        "hl.dsp.focus({ workspace = \"m+1\" })", "Workspaces", false, false, noOptions);
    add("base-demo-scratch", "SUPER + S", "Toggle scratchpad", "lua",
        "hl.dsp.workspace.toggle_special(\"scratchpad\")", "Workspaces", false, false, noOptions);

    add("base-demo-volume", "XF86AudioRaiseVolume", "Volume up", "lua",
        "hl.dsp.global(\"omarchy:audio.raise\")", "Media & input", false, false, repeatOptions);
    add("base-demo-mute", "XF86AudioMute", "Mute", "lua",
        "hl.dsp.global(\"omarchy:audio.mute-toggle\")", "Media & input", false, false, noOptions);
    add("base-demo-brightness", "XF86MonBrightnessUp", "Brightness up", "lua",
        "hl.dsp.global(\"omarchy:brightness.raise\")", "Media & input", false, false, repeatOptions);
    add("base-demo-input", "SUPER + I", "Switch input language", "exec",
        "omarchy-input-method cycle", "Media & input", false, false, noOptions);

    add("base-demo-lock", "SUPER + CTRL + L", "Lock system", "exec",
        "omarchy-system-lock", "System", false, false, noOptions);
    add("base-demo-shot", "PRINT", "Screenshot", "exec",
        "omarchy-capture-screenshot", "System", false, false, noOptions);
    add("base-demo-power", "SUPER + ESCAPE", "System menu", "lua",
        "hl.dsp.global(\"omarchy:menu.system\")", "System", false, false, noOptions);
    add("base-demo-notify", "SUPER + SHIFT + ALT + COMMA", "Open notification history", "lua",
        "hl.dsp.global(\"omarchy:ipc.notifications.showHistory\")", "System", false, false, noOptions);

    add("base-demo-theme-override", "SUPER + CTRL + Y", "Theme menu", "lua",
        "hl.dsp.global(\"omarchy:menu.theme\")", "Apps & menus", false, true, noOptions);
    add("demo-custom", "SUPER + SHIFT + N", "Launch notes", "exec",
        "gtk-launch org.gnome.Notes", "Custom", true, false, noOptions);

    sortShortcutRows(rows);
    return rows;
}

QString capitalize(QString value) {
    if (!value.isEmpty())
        value[0] = value.at(0).toUpper();
    return value;
}

QString formatScale(double scale) {
    QString text = QString::number(scale, 'f', 2);
    while (text.endsWith('0'))
        text.chop(1);
    if (text.endsWith('.'))
        text.chop(1);
    return text;
}

// nmcli escapes the field separator and backslash with a backslash in terse
// mode, so split on unescaped colons and unescape as we go.
QStringList splitTerse(const QString &line) {
    QStringList fields;
    QString current;
    bool escaped = false;
    for (const QChar character : line) {
        if (escaped) {
            current.append(character);
            escaped = false;
        } else if (character == '\\') {
            escaped = true;
        } else if (character == ':') {
            fields.append(current);
            current.clear();
        } else {
            current.append(character);
        }
    }
    fields.append(current);
    return fields;
}

QStringList linesOf(const QString &text) {
    return Settings::splitLines(text);
}

QString firstLine(const QString &text) {
    const auto lines = linesOf(text);
    return lines.isEmpty() ? QString() : lines.first();
}

void appendPactlFallback(QVariantList &options, QVariantMap &nodes, const QString &kind) {
    const QString output = run("pactl", {"--format=json", "list", kind + "s"}).out;
    const auto document = QJsonDocument::fromJson(output.toUtf8());
    if (!document.isArray())
        return;
    for (const auto &value : document.array()) {
        const auto object = value.toObject();
        QVariantMap option;
        const QString name = object.value("name").toString();
        if (name.isEmpty())
            continue;
        option.insert("value", name);
        option.insert("label", object.value("description").toString().isEmpty()
                                   ? name
                                   : object.value("description").toString());
        options.append(option);
        nodes.insert(name, name);
    }
}

void readAudioNodes(QVariantList &sinks, QVariantMap &sinkNodes, QVariantList &sources,
                    QVariantMap &sourceNodes) {
    const QString dump = run("pw-dump", {}, 3000).out;
    const auto document = QJsonDocument::fromJson(dump.toUtf8());
    if (document.isArray()) {
        for (const auto &value : document.array()) {
            const auto object = value.toObject();
            if (object.value("type").toString() != "PipeWire:Interface:Node")
                continue;
            const auto props = object.value("info").toObject().value("props").toObject();
            const QString mediaClass = props.value("media.class").toString();
            if (mediaClass != "Audio/Sink" && mediaClass != "Audio/Source")
                continue;
            const QString name = props.value("node.name").toString();
            if (name.isEmpty())
                continue;
            QString label = props.value("node.description").toString();
            if (label.isEmpty())
                label = props.value("node.nick").toString();
            if (label.isEmpty())
                label = name;
            QVariantMap option;
            option.insert("value", name);
            option.insert("label", label);
            if (mediaClass == "Audio/Sink") {
                sinks.append(option);
                sinkNodes.insert(name, QString::number(object.value("id").toInt()));
            } else {
                sources.append(option);
                sourceNodes.insert(name, QString::number(object.value("id").toInt()));
            }
        }
    }
    if (sinks.isEmpty())
        appendPactlFallback(sinks, sinkNodes, "sink");
    if (sources.isEmpty())
        appendPactlFallback(sources, sourceNodes, "source");
}

QString gpuSummary() {
    const QString output = run("lspci", {}, 2000).out;
    QStringList gpus;
    static const QRegularExpression expression(
        R"((?:VGA compatible controller|3D controller): (.+?)(?: \(rev [^)]+\))?$)");
    for (const auto &line : linesOf(output)) {
        const auto match = expression.match(line);
        if (match.hasMatch())
            gpus.append(match.captured(1).trimmed());
    }
    return gpus.isEmpty() ? translate("Unknown") : gpus.join(" / ");
}

QString fingerprintList(const QString &user) {
    const QString output = run("fprintd-list", {user}, 2000).out;
    if (output.isEmpty())
        return {};
    QStringList fingers;
    static const QRegularExpression expression(R"(^\s*-\s*(\S+)\s*$)");
    for (const auto &line : linesOf(output)) {
        const auto match = expression.match(line);
        if (match.hasMatch())
            fingers.append(match.captured(1));
    }
    return fingers.join(", ");
}

QString updateVersion(const QString &output) {
    static const QRegularExpression expression(R"(->\s*(\S+))");
    const auto match = expression.match(output);
    return match.hasMatch() ? match.captured(1) : QString();
}

} // namespace

Backend::Backend(QObject *parent) : QObject(parent) {
    m_actionTimeout.setSingleShot(true);
    m_actionTimeout.setInterval(20000);
    connect(&m_actionTimeout, &QTimer::timeout, this, [this] {
        if (m_actionProcess.state() != QProcess::NotRunning) {
            m_actionTimedOut = true;
            m_actionProcess.kill();
        }
    });
    connect(&m_actionProcess, &QProcess::finished, this, [this] { finishActionProcess(); });
    connect(&m_actionProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finishActionProcess();
    });

    connect(&m_wifiScanProcess, &QProcess::finished, this, &Backend::finishWifiScan);
    connect(&m_wifiScanProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finishWifiScan();
    });
    connect(&m_wifiConnectProcess, &QProcess::finished, this, &Backend::finishWifiConnect);
    connect(&m_wifiConnectProcess, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart)
                    finishWifiConnect();
            });

    m_updateTimeout.setSingleShot(true);
    m_updateTimeout.setInterval(6000);
    connect(&m_updateTimeout, &QTimer::timeout, this, [this] {
        if (m_updateProcess.state() != QProcess::NotRunning) {
            m_updateTimedOut = true;
            m_updateProcess.kill();
        }
    });
    connect(&m_updateProcess, &QProcess::finished, this, &Backend::finishUpdateCheck);
    connect(&m_updateProcess, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart)
                    finishUpdateCheck();
            });

    m_wifiScanTimeout.setSingleShot(true);
    m_wifiScanTimeout.setInterval(30000);
    connect(&m_wifiScanTimeout, &QTimer::timeout, this, [this] {
        if (m_wifiScanProcess.state() != QProcess::NotRunning) {
            m_wifiScanTimedOut = true;
            m_wifiScanProcess.kill();
        }
    });

    m_wifiConnectTimeout.setSingleShot(true);
    m_wifiConnectTimeout.setInterval(45000);
    connect(&m_wifiConnectTimeout, &QTimer::timeout, this, [this] {
        if (m_wifiConnectProcess.state() != QProcess::NotRunning) {
            m_wifiConnectTimedOut = true;
            m_wifiConnectProcess.kill();
        }
    });

    QTimer::singleShot(0, this, &Backend::refresh);
}

QVariantMap Backend::gather() {
    QVariantMap state;

    // ------------------------------------------------------------ appearance
    const QStringList themes = linesOf(run("omarchy", {"theme", "list"}).out);
    const QStringList fonts = linesOf(run("omarchy", {"font", "list"}).out);
    state.insert("themes", themes);
    state.insert("fonts", fonts);
    state.insert("theme", firstLine(run("omarchy", {"theme", "current"}).out));
    state.insert("background", firstLine(run("omarchy", {"theme", "bg", "current"}).out));
    state.insert("font", firstLine(run("omarchy", {"font", "current"}).out));

    state.insert("barPosition", firstLine(run("omarchy", {"bar", "position"}).out));
    state.insert("barBackground", firstLine(run("omarchy", {"bar", "background"}).out));
    state.insert("barHidden", run("omarchy-toggle-enabled", {"bar-off"}, 700).ok());

    const QString sizeOutput = run("omarchy", {"display", "text", "size"}).out;
    int textSize = Settings::parseTextSizePx(sizeOutput).toInt();
    if (textSize <= 0)
        textSize = 12;
    state.insert("textSize", textSize);
    state.insert("corners", firstLine(run("omarchy", {"hyprland", "corners"}).out));

    state.insert("dockPosition", firstLine(run("omarchy", {"dock", "position"}).out));
    const QString autohide = firstLine(run("omarchy", {"dock", "autohide"}).out);
    state.insert("dockAutohide", autohide == "on" || autohide == "true");

    const QString nightlight = run("omarchy-shell", {"sri.nightlight", "status"}, 900).out;
    const auto nightlightJson = QJsonDocument::fromJson(nightlight.toUtf8()).object();
    if (!nightlightJson.isEmpty()) {
        state.insert("nightlightAvailable", true);
        state.insert("nightlightEnabled", nightlightJson.value("enabled").toBool());
        state.insert("nightlightTemp", nightlightJson.value("temperature").toInt(4000));
    } else {
        state.insert("nightlightAvailable", false);
        state.insert("nightlightEnabled", false);
        state.insert("nightlightTemp", 4000);
    }

    // --------------------------------------------------------------- display
    const QString brightnessText = run("brightnessctl", {"-m"}).out;
    int brightness = Settings::parsePercent(brightnessText);
    if (brightness < 0)
        brightness = 50;
    state.insert("brightness", brightness);

    state.insert("internalDisplayOn",
                 !run("omarchy-toggle-enabled", {"internal-monitor-disable"}, 700).ok());
    state.insert("mirrorOn",
                 run("omarchy-toggle-enabled", {"internal-monitor-mirror"}, 700).ok());

    const QString monitorsJson = run("hyprctl", {"-j", "monitors"}, 1500).out;
    QStringList monitorLines;
    const auto monitors = QJsonDocument::fromJson(monitorsJson.toUtf8()).array();
    for (const auto &value : monitors) {
        const auto monitor = value.toObject();
        if (monitor.value("disabled").toBool())
            continue;
        QString line = monitor.value("name").toString() + " · "
            + QString::number(monitor.value("width").toInt()) + "×"
            + QString::number(monitor.value("height").toInt()) + " · "
            + QString::number(monitor.value("refreshRate").toDouble(), 'f', 0) + " Hz · "
            + formatScale(monitor.value("scale").toDouble(1.0)) + "×";
        monitorLines.append(line);
    }
    state.insert("monitors", monitorLines.isEmpty() ? translate("No monitor reported")
                                                    : monitorLines.join("\n"));

    // ----------------------------------------------------------------- input
    const QString layoutJson = run("hyprctl", {"-j", "getoption", "input:kb_layout"}).out;
    const QString layout =
        QJsonDocument::fromJson(layoutJson.toUtf8()).object().value("str").toString();
    state.insert("keyboardLayout", layout.isEmpty() ? "us" : layout);

    const QString methodJson = run("omarchy", {"input", "method", "status"}, 2000).out;
    const auto method = QJsonDocument::fromJson(methodJson.toUtf8()).object();
    const QString methodName = method.value("installed_method").toString();
    const QString methodLayout = method.value("layout").toString();
    state.insert("inputMethod",
                 (methodName.isEmpty() || methodName == "none" ? translate("None") : methodName)
                     + " · " + (methodLayout.isEmpty() ? translate("Unknown") : methodLayout));

    // --------------------------------------------------------------- network
    const QString radio = firstLine(run("nmcli", {"radio", "wifi"}).out);
    state.insert("wifiEnabled", radio == "enabled");

    QString activeName, activeType, activeDevice;
    const QString activeConnections =
        run("nmcli", {"-t", "-f", "NAME,TYPE,DEVICE", "connection", "show", "--active"}).out;
    for (const auto &line : linesOf(activeConnections)) {
        const auto fields = splitTerse(line);
        if (fields.size() < 3)
            continue;
        const bool wireless = fields.at(1).contains("wireless");
        if (activeName.isEmpty() || wireless) {
            activeName = fields.at(0);
            activeType = fields.at(1);
            activeDevice = fields.at(2);
        }
        if (wireless)
            break;
    }

    const QString networkStatus = run("omarchy", {"network", "status"}, 1500).out;
    int networkSignal = 0;
    if (!networkStatus.isEmpty()) {
        const auto fields = networkStatus.split('\t');
        if (fields.size() >= 3 && !fields.at(1).trimmed().isEmpty()) {
            activeName = fields.at(1).trimmed();
            activeType = fields.at(0) == "wifi" ? "802-11-wireless" : fields.at(0);
            networkSignal = fields.at(2).toInt();
        }
    }
    state.insert("networkName", activeName);
    state.insert("networkType", activeType);
    state.insert("networkSignal", networkSignal);
    state.insert("wifiDevice", activeDevice);
    state.insert("dns", firstLine(run("omarchy", {"dns"}, 1200).out));

    const QString bluetooth = run("bluetoothctl", {"show"}, 1500).out;
    const bool bluetoothOn = bluetooth.contains("Powered: yes");
    state.insert("bluetoothOn", bluetoothOn);
    QStringList bluetoothDevices;
    if (bluetoothOn) {
        const QString devices = run("bluetoothctl", {"devices", "Connected"}, 1500).out;
        for (const auto &line : linesOf(devices)) {
            static const QRegularExpression expression(R"(^Device\s+\S+\s+(.+)$)");
            const auto match = expression.match(line);
            if (match.hasMatch())
                bluetoothDevices.append(match.captured(1).trimmed());
        }
    }
    state.insert("bluetoothDevices", bluetoothDevices);

    // ----------------------------------------------------------------- sound
    const QString sink = firstLine(run("pactl", {"get-default-sink"}).out);
    const QString source = firstLine(run("pactl", {"get-default-source"}).out);
    const QString sinkVolume = run("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}).out;
    const QString sourceVolume = run("wpctl", {"get-volume", "@DEFAULT_AUDIO_SOURCE@"}).out;

    static const QRegularExpression volumeExpression(R"(Volume:\s*([0-9.]+))");
    const auto volumeMatch = volumeExpression.match(sinkVolume);
    int volume = volumeMatch.hasMatch() ? qRound(volumeMatch.captured(1).toDouble() * 100.0) : 0;
    state.insert("volume", qBound(0, volume, 100));
    state.insert("muted", sinkVolume.contains("[MUTED]"));
    state.insert("micMuted", sourceVolume.contains("[MUTED]"));

    QVariantList sinks, sources;
    QVariantMap sinkNodes, sourceNodes;
    readAudioNodes(sinks, sinkNodes, sources, sourceNodes);
    if (!sink.isEmpty() && !sinkNodes.contains(sink)) {
        QVariantMap option;
        option.insert("value", sink);
        option.insert("label", sink);
        sinks.append(option);
    }
    if (!source.isEmpty() && !sourceNodes.contains(source)) {
        QVariantMap option;
        option.insert("value", source);
        option.insert("label", source);
        sources.append(option);
    }
    state.insert("sink", sink);
    state.insert("source", source);
    state.insert("sinks", sinks);
    state.insert("sources", sources);
    state.insert("sinkNodes", sinkNodes);
    state.insert("sourceNodes", sourceNodes);

    // ----------------------------------------------------------------- power
    const QString profile = firstLine(run("powerprofilesctl", {"get"}, 1200).out);
    state.insert("powerProfile", profile.isEmpty() ? "balanced" : profile);
    state.insert("powerProfiles", linesOf(run("omarchy", {"powerprofiles", "list"}, 1200).out));

    const QString battery = run("omarchy", {"battery", "status", "--shell"}, 1200).out;
    if (!battery.isEmpty()) {
        state.insert("batteryPresent", true);
        int percentage = 0;
        QString batteryState, rate;
        for (const auto &line : linesOf(battery)) {
            const auto fields = line.split('\t');
            if (fields.size() < 2)
                continue;
            if (fields.at(0) == "percentage")
                percentage = QString(fields.at(1)).remove('%').toInt();
            else if (fields.at(0) == "state")
                batteryState = capitalize(fields.at(1).trimmed());
            else if (fields.at(0) == "rate")
                rate = fields.at(1).trimmed();
        }
        state.insert("batteryPercent", percentage);
        state.insert("batteryState", batteryState);
        state.insert("batteryRate", rate);
    } else {
        state.insert("batteryPresent", false);
    }

    const QString idle = run("omarchy", {"toggle", "idle", "status"}, 1200).out;
    state.insert("stayAwake",
                 QJsonDocument::fromJson(idle.toUtf8()).object().value("enabled").toBool());

    // Omarchy's shell owns the screensaver and lock timers; Nexus owns the
    // optional power action. Both live in idempotent JSON files.
    QJsonObject shellConfig;
    const bool shellConfigReadable = readJsonObject(shellConfigPath(), shellConfig);
    const QJsonObject shellIdle = shellConfig.value("idle").toObject();
    const int screensaverSeconds = shellConfigReadable && shellIdle.contains("screensaver")
        ? qMax(0, shellIdle.value("screensaver").toInt(150))
        : 150;
    const int lockSeconds = shellConfigReadable && shellIdle.contains("lock")
        ? qMax(0, shellIdle.value("lock").toInt(300))
        : 300;
    state.insert("idleScreensaverSeconds", screensaverSeconds);
    state.insert("idleLockSeconds", lockSeconds);

    QJsonObject nexusIdle;
    const bool nexusIdleReadable = readJsonObject(idleConfigPath(), nexusIdle);
    QString idleAction = nexusIdleReadable ? nexusIdle.value("action").toString("nothing")
                                           : QString("nothing");
    const int idleSeconds = nexusIdleReadable ? qMax(60, nexusIdle.value("seconds").toInt(900)) : 900;
    const bool idleEnabled = nexusIdleReadable && nexusIdle.value("enabled").toBool(false)
        && idleAction != "nothing";
    if (!idleEnabled)
        idleAction = "nothing";
    state.insert("idleAction", idleAction);
    state.insert("idleSeconds", idleSeconds);
    state.insert("idleEnabled", idleEnabled);
    state.insert("hibernateAvailable", run("omarchy-hibernation-available", {}, 1200).ok());

    // ---------------------------------------------------------------- system
    const QString omarchyPackage = run("pacman", {"-Q", "omarchy"}, 1200).out;
    const auto packageFields = omarchyPackage.split(' ');
    const QString omarchyVersion =
        packageFields.size() > 1 ? packageFields.at(1) : translate("Unknown");
    state.insert("omarchyVersion", omarchyVersion);

    // Updates are checked asynchronously after the first paint; the network
    // round trip must not hold the settings window hostage.
    state.insert("channel", firstLine(run("omarchy", {"channel", "current"}).out));

    state.insert("defaultBrowser", firstLine(run("omarchy", {"default", "browser"}).out));
    state.insert("defaultTerminal", firstLine(run("omarchy", {"default", "terminal"}).out));
    state.insert("defaultEditor", firstLine(run("omarchy", {"default", "editor"}).out));
    state.insert("defaultAgent", firstLine(run("omarchy", {"default", "agent"}).out));
    state.insert("browserOptions",
                 QStringList{"chromium", "chrome", "brave", "brave-origin", "edge", "firefox", "zen"});
    state.insert("terminalOptions", QStringList{"alacritty", "foot", "ghostty", "kitty"});
    state.insert("editorOptions",
                 QStringList{"code", "cursor", "zed", "sublime_text", "helix", "vim", "emacs", "nvim"});
    state.insert("agentOptions", QStringList{"pi", "omp", "opencode", "ori", "claude", "codex",
                                             "grok", "openclaw", "agy", "hermes", "copilot",
                                             "crush", "cursor-agent", "muse", "kimi", "qwen",
                                             "dsh", "mcode", "kiro-cli", "freebuff", "kilo",
                                             "devin", "amp", "commandcode"});

    const QString language = firstLine(run("omarchy", {"language"}).out);
    state.insert("language", language.isEmpty() ? "en" : language);
    QVariantList languages;
    const QString languageList = run("omarchy", {"language", "list"}, 1500).out;
    for (const auto &line : linesOf(languageList)) {
        const auto fields = line.split('\t');
        if (fields.size() < 3)
            continue;
        QString label = fields.at(0);
        if (fields.at(0) != fields.at(2))
            label += " · " + fields.at(2);
        QVariantMap option;
        option.insert("value", fields.at(1));
        option.insert("label", label);
        languages.append(option);
    }
    if (languages.isEmpty()) {
        QVariantMap option;
        option.insert("value", "en");
        option.insert("label", "English");
        languages.append(option);
    }
    state.insert("languages", languages);
    state.insert("timezone",
                 firstLine(run("timedatectl", {"show", "-p", "Timezone", "--value"}, 1200).out));

    const QString user = qEnvironmentVariable("USER", qEnvironmentVariable("LOGNAME", "user"));
    state.insert("fingerprints", QStringList{});
    state.insert("fingerprints", fingerprintList(user).split(", ", Qt::SkipEmptyParts));
    state.insert("sudoFingerprint",
                 readFile("/etc/pam.d/sudo").contains("pam_fprintd"));
    state.insert("lockFingerprint",
                 readFile("/etc/pam.d/omarchy-lock-fingerprint").contains("pam_fprintd"));

    if (QStandardPaths::findExecutable("ufw").isEmpty()) {
        state.insert("firewall", "notinstalled");
    } else {
        const QString firewall = firstLine(run("systemctl", {"is-active", "ufw"}, 1200).out);
        state.insert("firewall", firewall.isEmpty() ? "inactive" : firewall);
    }

    QString encryption;
    const QString rootSource = firstLine(run("findmnt", {"-no", "SOURCE", "/"}, 1200).out);
    if (rootSource.contains("/dev/mapper/")) {
        encryption = translate("LUKS encrypted");
    } else if (!rootSource.isEmpty()) {
        const QString types = run("lsblk", {"-sno", "TYPE", rootSource}, 1200).out;
        if (linesOf(types).contains("crypt"))
            encryption = translate("LUKS encrypted");
    }
    state.insert("encryption", encryption);

    const QString host = firstLine(readFile("/sys/class/dmi/id/product_name"));
    state.insert("host", host.isEmpty() ? QSysInfo::machineHostName() : host);

    static const QRegularExpression cpuExpression(R"(^model name\s*:\s*(.+)$)",
                                                  QRegularExpression::MultilineOption);
    const auto cpuMatch = cpuExpression.match(readFile("/proc/cpuinfo"));
    state.insert("cpu", cpuMatch.hasMatch() ? cpuMatch.captured(1).trimmed()
                                            : QSysInfo::currentCpuArchitecture());
    state.insert("gpu", gpuSummary());

    qint64 memoryTotal = 0, memoryAvailable = 0;
    static const QRegularExpression memoryExpression(R"(^(\w+):\s+(\d+) kB)",
                                                     QRegularExpression::MultilineOption);
    auto memoryMatch = memoryExpression.globalMatch(readFile("/proc/meminfo"));
    while (memoryMatch.hasNext()) {
        const auto match = memoryMatch.next();
        if (match.captured(1) == "MemTotal")
            memoryTotal = match.captured(2).toLongLong() * 1024;
        else if (match.captured(1) == "MemAvailable")
            memoryAvailable = match.captured(2).toLongLong() * 1024;
    }
    state.insert("memory", memoryTotal > 0
                     ? Settings::humanBytes(memoryTotal) + " · "
                           + Settings::humanBytes(memoryTotal - memoryAvailable) + " "
                           + translate("used")
                     : translate("Unknown"));

    QString disk = translate("Unknown");
    const QString df = run("df", {"-B1", "--output=used,size", "/"}, 1200).out;
    const auto dfLines = linesOf(df);
    if (dfLines.size() > 1) {
        const auto fields = dfLines.at(1).split(' ', Qt::SkipEmptyParts);
        if (fields.size() >= 2)
            disk = Settings::humanBytes(fields.at(0).toLongLong()) + " / "
                + Settings::humanBytes(fields.at(1).toLongLong());
    }
    state.insert("disk", disk);

    state.insert("kernel", QSysInfo::kernelVersion());
    const QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    state.insert("session",
                 !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                     ? QString("Hyprland (Wayland)")
                     : qEnvironmentVariable("XDG_CURRENT_DESKTOP",
                                            capitalize(sessionType.isEmpty() ? "Wayland" : sessionType)));

    double uptimeSeconds = 0;
    const QString uptime = readFile("/proc/uptime");
    if (!uptime.isEmpty())
        uptimeSeconds = uptime.section(' ', 0, 0).toDouble();
    state.insert("uptime", Settings::formatUptime(uptimeSeconds));

    // Documentation screenshots use neutral data, never this machine's.
    if (qEnvironmentVariableIsSet("NEXUS_DEMO")) {
        state.insert("wifiEnabled", true);
        state.insert("networkName", "AURORA-5G");
        state.insert("networkType", "802-11-wireless");
        state.insert("networkSignal", 92);
        state.insert("volume", 42);
        state.insert("brightness", 68);
        state.insert("batteryPresent", true);
        state.insert("batteryPercent", 87);
        state.insert("batteryState", "Charging");
        state.insert("batteryRate", "12.4W");
        state.insert("theme", "Neon Hud");
        state.insert("background", "Neon Grid");
        state.insert("host", "Nexus Reference NX-7");
        state.insert("cpu", "Nexus Core i9 · 8 cores");
        state.insert("gpu", "Nexus Graphics / Discrete GPU");
        state.insert("memory", "32.0 GiB · 11.4 GiB used");
        state.insert("disk", "284 GiB / 1.0 TiB");
        state.insert("fingerprints", QStringList{"right-index-finger"});
        state.insert("updateAvailable", "4.6.1-1");
        state.insert("language", "en");
        state.insert("monitors", "eDP-1 · 1920×1080 · 60 Hz · 1.5×");
        state.insert("gpu", "Intel UHD Graphics 630 / NVIDIA TU117M");
        state.insert("idleScreensaverSeconds", 150);
        state.insert("idleLockSeconds", 300);
        state.insert("idleAction", "suspend");
        state.insert("idleSeconds", 900);
        state.insert("hibernateAvailable", false);
    }

    return state;
}

void Backend::rebuild() {
    m_sections = Settings::build(m_state);

    QVariantMap vitals;
    vitals.insert("batteryPercent", m_state.value("batteryPercent", 0).toInt());
    vitals.insert("batteryState", m_state.value("batteryState").toString());
    vitals.insert("batteryPresent", m_state.value("batteryPresent", false).toBool());
    vitals.insert("wifiEnabled", m_state.value("wifiEnabled", false).toBool());
    vitals.insert("wifi", m_state.value("networkName").toString());
    vitals.insert("wifiSignal", m_state.value("networkSignal", 0).toInt());
    vitals.insert("volume", m_state.value("volume", 0).toInt());
    vitals.insert("muted", m_state.value("muted", false).toBool());
    vitals.insert("theme", m_state.value("theme").toString());
    vitals.insert("update", m_state.value("updateAvailable").toString());
    vitals.insert("stayAwake", m_state.value("stayAwake", false).toBool());
    vitals.insert("bluetooth", m_state.value("bluetoothOn", false).toBool());
    vitals.insert("language", m_state.value("language", "en").toString());
    vitals.insert("omarchy", m_state.value("omarchyVersion").toString());
    vitals.insert("host", m_state.value("host").toString());
    m_vitals = vitals;

    emit sectionsChanged();
}

void Backend::refresh() {
    if (m_refreshing) {
        m_refreshQueued = true;
        return;
    }
    m_refreshing = true;
    m_loading = true;
    emit loadingChanged();

    auto *watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher] {
        m_state = watcher->result();
        m_refreshing = false;
        m_loading = false;
        m_refreshedAt = QTime::currentTime().toString("HH:mm:ss");
        if (!qEnvironmentVariableIsSet("NEXUS_DEMO")) {
            m_state.insert("updateAvailable", m_updateAvailable);
            m_state.insert("updateUnknown", m_updateUnknown);
        }
        rebuild();
        emit loadingChanged();
        watcher->deleteLater();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (!qEnvironmentVariableIsSet("NEXUS_DEMO") && !m_updateRunning
                && (m_updateCheckedMs == 0 || now - m_updateCheckedMs > 300000))
            checkForUpdates();
        if (m_refreshQueued) {
            m_refreshQueued = false;
            refresh();
        }
    });
    watcher->setFuture(QtConcurrent::run(&Backend::gather));
}

QVariantMap Backend::loadShortcutsData() {
    QVariantMap result;
    if (qEnvironmentVariableIsSet("NEXUS_DEMO")) {
        result.insert("shortcuts", demoShortcuts());
        result.insert("error", QString());
        return result;
    }

    QString error;
    const QJsonObject metadata = readShortcutMetadata(error);
    if (!error.isEmpty()) {
        result.insert("shortcuts", QVariantList());
        result.insert("error", error);
        return result;
    }

    QString scanError;
    const QList<ScannedBinding> scanned = scanShortcuts(scanError);
    if (!scanError.isEmpty())
        error = scanError;
    if (scanned.isEmpty()) {
        result.insert("shortcuts", QVariantList());
        result.insert("error", error);
        return result;
    }

    const QJsonArray overrides = metadata.value("overrides").toArray();
    const QJsonArray customs = metadata.value("custom").toArray();
    const auto findManaged = [](const QJsonArray &array, const QString &keys,
                                const QString &description) {
        for (const auto &value : array) {
            const QJsonObject item = value.toObject();
            if (item.value("description").toString() != description)
                continue;
            if (Shortcuts::canonicalChord(item.value("keys").toString())
                == Shortcuts::canonicalChord(keys))
                return item;
        }
        return QJsonObject();
    };

    QVariantList rows;
    QHash<QString, int> chordCounts;
    for (const ScannedBinding &binding : scanned) {
        const QString description = binding.description.trimmed();
        const QString keys = binding.keys.trimmed();
        const QString key = binding.key.trimmed();
        if (description.isEmpty() || keys.isEmpty() || key.isEmpty())
            continue;
        if (key.compare("code:201", Qt::CaseInsensitive) == 0)
            continue;
        if (key.startsWith("mouse", Qt::CaseInsensitive)
            || key.startsWith("switch", Qt::CaseInsensitive)
            || keys.contains("mouse:", Qt::CaseInsensitive)
            || keys.contains("switch:", Qt::CaseInsensitive)
            || binding.options.value("mouse").toBool(false))
            continue;

        const QJsonObject custom = findManaged(customs, binding.keys, description);
        const QJsonObject override = findManaged(overrides, binding.keys, description);

        QString kind = binding.kind;
        QString action = binding.action;
        QString borrowFile;
        QString sourceKeys = binding.keys;
        QString sourceDescription = description;
        QString overrideId;
        QString customId;
        bool isCustom = false;
        bool isOverridden = false;

        if (!custom.isEmpty()) {
            isCustom = true;
            customId = custom.value("id").toString();
            kind = "exec";
            action = custom.value("command").toString();
        } else if (!override.isEmpty()) {
            isOverridden = true;
            overrideId = override.value("id").toString();
            kind = override.value("kind").toString();
            action = override.value("action").toString();
            borrowFile = override.value("borrowFile").toString();
            sourceKeys = override.value("sourceKeys").toString();
            sourceDescription = override.value("sourceDescription").toString();
            if (sourceKeys.isEmpty())
                sourceKeys = binding.keys;
            if (sourceDescription.isEmpty())
                sourceDescription = description;
            if (kind.isEmpty()) {
                kind = binding.kind;
                action = binding.action;
            }
        } else if (kind.isEmpty()) {
            const QString file = Shortcuts::borrowFileFor(description);
            if (!file.isEmpty()) {
                kind = "borrow";
                action = description;
                borrowFile = file;
            }
        }

        if (kind == "borrow") {
            if (borrowFile.isEmpty())
                borrowFile = Shortcuts::borrowFileFor(description);
            if (action.isEmpty())
                action = description;
        }

        const bool hold = binding.options.value("release").toBool(false)
            || binding.options.value("transparent").toBool(false);
        bool editable = !hold && ((kind == "exec" && !action.isEmpty())
                                  || (kind == "lua" && !action.isEmpty())
                                  || (kind == "borrow" && !borrowFile.isEmpty()));
        if (isCustom && action.isEmpty())
            editable = false;

        QVariantMap row;
        const QString id = !customId.isEmpty() ? customId
            : !overrideId.isEmpty() ? overrideId
            : Shortcuts::baseId(binding.keys, description);
        row.insert("id", id);
        row.insert("keys", binding.keys);
        row.insert("displayKeys", Shortcuts::displayChord(binding.keys));
        row.insert("description", description);
        row.insert("category", isCustom ? QString("Custom")
                                        : Shortcuts::categoryFor(description, false));
        row.insert("kind", kind);
        row.insert("action", action);
        row.insert("options", binding.options);
        row.insert("sourceKeys", sourceKeys);
        row.insert("sourceDescription", sourceDescription);
        row.insert("custom", isCustom);
        row.insert("overridden", isOverridden);
        row.insert("shared", false);
        row.insert("editable", editable);
        row.insert("advanced", kind.isEmpty() || hold);
        row.insert("borrowFile", borrowFile);
        row.insert("overrideId", overrideId);
        row.insert("customId", customId);
        rows.append(row);
        chordCounts[Shortcuts::canonicalChord(binding.keys)] += 1;
    }

    for (auto &value : rows) {
        QVariantMap row = value.toMap();
        if (chordCounts.value(Shortcuts::canonicalChord(row.value("keys").toString())) > 1)
            row.insert("shared", true);
        value = row;
    }

    sortShortcutRows(rows);
    result.insert("shortcuts", rows);
    result.insert("error", error);
    return result;
}

void Backend::refreshShortcuts() {
    if (qEnvironmentVariableIsSet("NEXUS_DEMO")) {
        m_shortcuts = demoShortcuts();
        m_shortcutsError.clear();
        m_shortcutsLoading = false;
        emit shortcutsChanged();
        emit shortcutsLoadingChanged();
        return;
    }
    if (m_shortcutWatcher) {
        m_shortcutRefreshQueued = true;
        return;
    }

    m_shortcutsLoading = true;
    m_shortcutsError.clear();
    emit shortcutsLoadingChanged();
    auto *watcher = new QFutureWatcher<QVariantMap>(this);
    m_shortcutWatcher = watcher;
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher] {
        const QVariantMap data = watcher->result();
        m_shortcuts = data.value("shortcuts").toList();
        m_shortcutsError = data.value("error").toString();
        m_shortcutsLoading = false;
        m_shortcutWatcher = nullptr;
        emit shortcutsChanged();
        emit shortcutsLoadingChanged();
        watcher->deleteLater();
        if (m_shortcutRefreshQueued) {
            m_shortcutRefreshQueued = false;
            refreshShortcuts();
        }
    });
    watcher->setFuture(QtConcurrent::run(&Backend::loadShortcutsData));
}

QVariantMap Backend::shortcutById(const QString &id) const {
    for (const auto &value : m_shortcuts) {
        const QVariantMap row = value.toMap();
        if (row.value("id").toString() == id)
            return row;
    }
    return {};
}

bool Backend::applyShortcutMetadata(const QJsonObject &metadata, const QString &success,
                                    QString &error) {
    const QString bindingsPath = shortcutBindingsPath();
    const QString metadataPath = shortcutMetadataPath();
    if (!QFileInfo::exists(bindingsPath)) {
        error = translate("Could not find ~/.config/hypr/bindings.lua.");
        return false;
    }

    const QString oldBindings = readFile(bindingsPath);
    const QFileDevice::Permissions bindingsPermissions = QFileInfo(bindingsPath).permissions();
    const bool metadataExists = QFileInfo::exists(metadataPath);
    const QString oldMetadata = metadataExists ? readFile(metadataPath) : QString();

    const QString block = Shortcuts::managedBlock(metadata);
    QString mergeError;
    const QString nextBindings = Shortcuts::withManagedBlock(oldBindings, block, mergeError);
    if (!mergeError.isEmpty()) {
        error = mergeError;
        return false;
    }

    const QString backup = shortcutBackupPath();
    if (!QFileInfo::exists(backup) && !QFile::copy(bindingsPath, backup)) {
        error = translate("Could not back up bindings.lua.");
        return false;
    }
    QDir().mkpath(QFileInfo(metadataPath).absolutePath());

    const QFileDevice::Permissions metadataPermissions =
        QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    if (!writeJsonObject(metadataPath, metadata, metadataPermissions, error))
        return false;

    if (!writeTextFile(bindingsPath, nextBindings, bindingsPermissions, error)) {
        QString ignored;
        if (metadataExists)
            writeTextFile(metadataPath, oldMetadata, metadataPermissions, ignored);
        else
            QFile::remove(metadataPath);
        return false;
    }

    const auto restore = [&] {
        QString ignored;
        if (metadataExists)
            writeTextFile(metadataPath, oldMetadata, metadataPermissions, ignored);
        else
            QFile::remove(metadataPath);
        writeTextFile(bindingsPath, oldBindings, bindingsPermissions, ignored);
        run("hyprctl", {"reload"}, 5000);
    };

    const Result reload = run("hyprctl", {"reload"}, 6000);
    if (!reload.ok()) {
        restore();
        error = translate("Hyprland could not reload the new shortcut: %1")
                    .arg(reload.err.isEmpty() ? translate("unknown error") : reload.err);
        return false;
    }
    const Result validation = run("hyprctl", {"configerrors"}, 4000);
    if (!validation.ok() || !validation.out.trimmed().isEmpty()) {
        const QString detail = !validation.out.trimmed().isEmpty()
            ? validation.out.trimmed()
            : (validation.err.isEmpty() ? translate("unknown error") : validation.err);
        restore();
        error = translate("Hyprland rejected the new shortcut: %1. The previous configuration was restored.")
                    .arg(detail.left(500));
        return false;
    }

    emit toast(success, false);
    refreshShortcuts();
    return true;
}

QString Backend::reassignShortcut(const QString &id, const QString &keys) {
    const QVariantMap row = shortcutById(id);
    if (row.isEmpty())
        return translate("That shortcut is not available.");
    if (!row.value("editable").toBool())
        return translate("That shortcut is read-only because it is a shared or hold binding.");

    const QString newKeys = keys.trimmed();
    if (newKeys.isEmpty() || newKeys.contains('\n') || newKeys.contains('\r'))
        return translate("Press a key combination to assign.");
    const QString newChord = Shortcuts::canonicalChord(newKeys);
    if (newChord.isEmpty() || newChord.endsWith('+'))
        return translate("Press a key combination to assign.");
    const QString sourceChord = Shortcuts::canonicalChord(row.value("keys").toString());
    if (newChord == sourceChord)
        return {};

    for (const auto &value : m_shortcuts) {
        const QVariantMap other = value.toMap();
        if (other.value("id").toString() == id)
            continue;
        const QString chord = Shortcuts::canonicalChord(other.value("keys").toString());
        if (chord == sourceChord)
            continue;
        if (chord == newChord) {
            return translate("%1 is already used by %2.")
                .arg(Shortcuts::displayChord(newKeys), other.value("description").toString());
        }
    }

    QString error;
    QJsonObject metadata = readShortcutMetadata(error);
    if (!error.isEmpty())
        return error;
    QJsonArray overrides = metadata.value("overrides").toArray();
    QJsonArray customs = metadata.value("custom").toArray();
    const QString overrideId = row.value("overrideId").toString();
    const QString customId = row.value("customId").toString();

    if (!overrideId.isEmpty()) {
        bool found = false;
        for (int i = 0; i < overrides.size(); ++i) {
            QJsonObject item = overrides.at(i).toObject();
            if (item.value("id").toString() != overrideId)
                continue;
            item.insert("keys", newKeys);
            overrides.replace(i, item);
            found = true;
            break;
        }
        if (!found)
            return translate("That shortcut override is missing from keybindings.json.");
        metadata.insert("overrides", overrides);
    } else if (!customId.isEmpty()) {
        bool found = false;
        for (int i = 0; i < customs.size(); ++i) {
            QJsonObject item = customs.at(i).toObject();
            if (item.value("id").toString() != customId)
                continue;
            item.insert("keys", newKeys);
            customs.replace(i, item);
            found = true;
            break;
        }
        if (!found)
            return translate("That custom shortcut is missing from keybindings.json.");
        metadata.insert("custom", customs);
    } else {
        QString kind = row.value("kind").toString();
        QString action = row.value("action").toString();
        QString borrowFile = row.value("borrowFile").toString();
        if (kind.isEmpty()) {
            const QString file = Shortcuts::borrowFileFor(row.value("description").toString());
            if (file.isEmpty())
                return translate("This Omarchy action cannot be reassigned safely.");
            kind = "borrow";
            action = row.value("description").toString();
            borrowFile = file;
        }
        if (kind == "borrow" && borrowFile.isEmpty())
            borrowFile = Shortcuts::borrowFileFor(row.value("description").toString());

        QJsonObject item;
        item.insert("id", "ovr-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
        item.insert("sourceKeys", row.value("sourceKeys").toString().isEmpty()
                                     ? row.value("keys").toString()
                                     : row.value("sourceKeys").toString());
        item.insert("sourceDescription", row.value("description").toString());
        item.insert("keys", newKeys);
        item.insert("description", row.value("description").toString());
        item.insert("kind", kind);
        item.insert("action", action);
        item.insert("borrowFile", borrowFile);
        item.insert("options", row.value("options").toJsonObject());
        overrides.append(item);
        metadata.insert("overrides", overrides);
    }

    if (!applyShortcutMetadata(metadata,
                               translate("Shortcut reassigned to %1.")
                                   .arg(Shortcuts::displayChord(newKeys)),
                               error)) {
        return error;
    }
    return {};
}

QString Backend::resetShortcut(const QString &id) {
    const QVariantMap row = shortcutById(id);
    if (row.isEmpty())
        return translate("That shortcut is not available.");
    const QString overrideId = row.value("overrideId").toString();
    const QString customId = row.value("customId").toString();
    if (overrideId.isEmpty() && customId.isEmpty())
        return translate("This shortcut already uses the Omarchy default.");

    QString error;
    QJsonObject metadata = readShortcutMetadata(error);
    if (!error.isEmpty())
        return error;

    if (!overrideId.isEmpty()) {
        QJsonArray overrides = metadata.value("overrides").toArray();
        bool found = false;
        for (int i = overrides.size() - 1; i >= 0; --i) {
            if (overrides.at(i).toObject().value("id").toString() == overrideId) {
                overrides.removeAt(i);
                found = true;
            }
        }
        if (!found)
            return translate("That shortcut override is missing from keybindings.json.");
        metadata.insert("overrides", overrides);
    } else {
        QJsonArray customs = metadata.value("custom").toArray();
        bool found = false;
        for (int i = customs.size() - 1; i >= 0; --i) {
            if (customs.at(i).toObject().value("id").toString() == customId) {
                customs.removeAt(i);
                found = true;
            }
        }
        if (!found)
            return translate("That custom shortcut is missing from keybindings.json.");
        metadata.insert("custom", customs);
    }

    if (!applyShortcutMetadata(metadata,
                               customId.isEmpty()
                                   ? translate("Shortcut reset to the Omarchy default.")
                                   : translate("Custom shortcut removed."),
                               error)) {
        return error;
    }
    return {};
}

QString Backend::addShortcut(const QString &keys, const QString &name, const QString &command) {
    const QString newKeys = keys.trimmed();
    const QString shortcutName = name.trimmed();
    const QString shortcutCommand = command.trimmed();
    if (newKeys.isEmpty() || newKeys.contains('\n') || newKeys.contains('\r'))
        return translate("Record a key combination for this shortcut.");
    const QString newChord = Shortcuts::canonicalChord(newKeys);
    if (newChord.isEmpty() || newChord.endsWith('+'))
        return translate("Record a key combination for this shortcut.");
    if (shortcutName.isEmpty())
        return translate("Give the shortcut a name.");
    if (shortcutCommand.isEmpty())
        return translate("Enter the command this shortcut should run.");

    for (const auto &value : m_shortcuts) {
        const QVariantMap other = value.toMap();
        if (Shortcuts::canonicalChord(other.value("keys").toString()) == newChord) {
            return translate("%1 is already used by %2.")
                .arg(Shortcuts::displayChord(newKeys), other.value("description").toString());
        }
    }

    QString error;
    QJsonObject metadata = readShortcutMetadata(error);
    if (!error.isEmpty())
        return error;
    QJsonArray customs = metadata.value("custom").toArray();
    QJsonObject item;
    item.insert("id", "custom-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
    item.insert("keys", newKeys);
    item.insert("description", shortcutName);
    item.insert("command", shortcutCommand);
    customs.append(item);
    metadata.insert("custom", customs);

    if (!applyShortcutMetadata(metadata,
                               translate("Custom shortcut added: %1.").arg(shortcutName),
                               error)) {
        return error;
    }
    return {};
}

void Backend::resetAllShortcuts() {
    QString error;
    QJsonObject metadata = readShortcutMetadata(error);
    if (!error.isEmpty()) {
        emit toast(error, true);
        return;
    }
    metadata.insert("overrides", QJsonArray());
    metadata.insert("custom", QJsonArray());
    if (!applyShortcutMetadata(metadata, translate("All shortcuts returned to Omarchy's defaults."),
                               error)) {
        emit toast(error, true);
    }
}

bool Backend::taskFor(const QString &id, const QVariant &value, Task &task) const {
    const auto inList = [](const QStringList &list, const QString &needle) {
        return list.contains(needle);
    };
    const auto clamp = [](int v) { return qBound(0, v, 100); };
    const auto make = [&](const QString &program, const QStringList &arguments,
                          const QString &success = QString()) {
        task.program = resolveExecutable(program);
        task.arguments = arguments;
        task.success = success;
        return true;
    };

    if (id == "theme") {
        const QString theme = value.toString();
        if (!inList(m_state.value("themes").toStringList(), theme))
            return false;
        return make("omarchy", {"theme", "set", theme},
                    translate("Theme set to %1.").arg(theme));
    }
    if (id == "background.next")
        return make("omarchy", {"theme", "bg", "next"}, translate("Background advanced."));
    if (id == "font") {
        const QString font = value.toString();
        if (!inList(m_state.value("fonts").toStringList(), font))
            return false;
        return make("omarchy", {"font", "set", font},
                    translate("Monospace font set to %1.").arg(font));
    }
    if (id == "bar.position") {
        const QString position = value.toString();
        if (!inList({"top", "bottom", "left", "right"}, position))
            return false;
        return make("omarchy", {"bar", "position", position}, translate("Bar moved."));
    }
    if (id == "bar.background") {
        const QString background = value.toString();
        if (!inList({"opaque", "glassy", "none"}, background))
            return false;
        return make("omarchy", {"bar", "background", background}, translate("Bar material changed."));
    }
    if (id == "bar.visible") {
        const bool visible = value.toBool();
        return make("omarchy", {"toggle", "bar", visible ? "off" : "on"},
                    visible ? translate("Top bar shown.") : translate("Top bar hidden."));
    }
    if (id == "text.size") {
        const int size = value.toInt();
        if (size < 9 || size > 20)
            return false;
        return make("omarchy", {"display", "text", "size", QString::number(size)},
                    translate("Text size set to %1 px.").arg(size));
    }
    if (id == "corners") {
        const QString corners = value.toString();
        if (!inList({"theme", "sharp", "rounded"}, corners))
            return false;
        return make("omarchy", {"hyprland", "corners", corners}, translate("Window corners changed."));
    }
    if (id == "dock.position") {
        const QString position = value.toString();
        if (!inList({"top", "bottom", "left", "right"}, position))
            return false;
        return make("omarchy", {"dock", "position", position}, translate("Dock moved."));
    }
    if (id == "dock.autohide") {
        const bool hide = value.toBool();
        return make("omarchy", {"dock", "autohide", hide ? "on" : "off"},
                    hide ? translate("Dock auto-hide on.") : translate("Dock auto-hide off."));
    }
    if (id == "display.brightness") {
        const int percent = clamp(value.toInt());
        return make("omarchy", {"brightness", "display", QString::number(percent) + "%"});
    }
    if (id == "display.internal") {
        const bool on = value.toBool();
        return make("omarchy", {"hyprland", "monitor", "internal", on ? "on" : "off"},
                    translate("Internal display updated."));
    }
    if (id == "display.mirror")
        return make("omarchy-hyprland-monitor-internal-mirror", {"toggle"},
                    translate("Display mirroring toggled."));
    if (id == "display.nightlight") {
        const bool on = value.toBool();
        return make("omarchy-shell", {"sri.nightlight", on ? "enable" : "disable"},
                    on ? translate("Night light on.") : translate("Night light off."));
    }
    if (id == "display.nightlight.temp") {
        const int temperature = qBound(1500, value.toInt(), 6500);
        return make("omarchy-shell",
                    {"sri.nightlight", "setTemperature", QString::number(temperature)},
                    translate("Night light warmth set to %1 K.").arg(temperature));
    }
    if (id == "input.layout.next")
        return make("hyprctl", {"switchxkblayout", "all", "next"},
                    translate("Keyboard layout switched."));
    if (id == "network.wifi") {
        const bool on = value.toBool();
        return make("nmcli", {"radio", "wifi", on ? "on" : "off"},
                    on ? translate("Wi-Fi on.") : translate("Wi-Fi off."));
    }
    if (id == "network.disconnect") {
        const QString device = m_state.value("wifiDevice").toString();
        if (device.isEmpty())
            return false;
        return make("nmcli", {"device", "disconnect", device}, translate("Disconnected."));
    }
    if (id == "network.dns") {
        const QString provider = value.toString();
        if (!inList({"DHCP", "Cloudflare", "Google", "Custom"}, provider))
            return false;
        if (provider == "Custom") {
            task = terminalTask("omarchy dns Custom",
                                translate("Opened a terminal for custom DNS."));
            return true;
        }
        task.program = resolveExecutable("omarchy");
        task.arguments = {"dns", provider};
        task.success = translate("DNS provider set to %1.").arg(provider);
        task.retryCommand = "omarchy dns " + provider;
        return true;
    }
    if (id == "network.bluetooth") {
        const bool on = value.toBool();
        return make("omarchy", {"bluetooth", "power", on ? "on" : "off"},
                    on ? translate("Bluetooth on.") : translate("Bluetooth off."));
    }
    if (id == "sound.volume") {
        const int percent = clamp(value.toInt());
        return make("wpctl", {"set-volume", "@DEFAULT_AUDIO_SINK@",
                              QString::number(percent) + "%"});
    }
    if (id == "sound.mute") {
        const bool muted = value.toBool();
        return make("wpctl", {"set-mute", "@DEFAULT_AUDIO_SINK@", muted ? "1" : "0"},
                    muted ? translate("Output muted.") : translate("Output unmuted."));
    }
    if (id == "sound.sink") {
        const QString name = value.toString();
        const auto nodes = m_state.value("sinkNodes").toMap();
        if (!nodes.contains(name))
            return false;
        const QString node = nodes.value(name).toString();
        if (node.isEmpty() || node == name)
            return make("pactl", {"set-default-sink", name}, translate("Output device changed."));
        return make("omarchy", {"audio", "output", "set", "default", node, name},
                    translate("Output device changed."));
    }
    if (id == "sound.mic") {
        const bool muted = value.toBool();
        return make("wpctl", {"set-mute", "@DEFAULT_AUDIO_SOURCE@", muted ? "1" : "0"},
                    muted ? translate("Microphone muted.") : translate("Microphone unmuted."));
    }
    if (id == "sound.source") {
        const QString name = value.toString();
        const auto nodes = m_state.value("sourceNodes").toMap();
        if (!nodes.contains(name))
            return false;
        const QString node = nodes.value(name).toString();
        if (node.isEmpty() || node == name)
            return make("pactl", {"set-default-source", name}, translate("Input device changed."));
        return make("omarchy", {"audio", "input", "set", "default", node, name},
                    translate("Input device changed."));
    }
    if (id == "power.profile") {
        const QString profile = value.toString();
        if (!inList(m_state.value("powerProfiles").toStringList(), profile))
            return false;
        return make("omarchy", {"powerprofiles", "set", "autodetect", profile},
                    translate("Power profile set to %1.").arg(profile));
    }
    if (id == "power.stayawake") {
        const bool awake = value.toBool();
        return make("omarchy", {"toggle", "idle", awake ? "stay-awake" : "allow-idle"},
                    awake ? translate("Stay awake enabled.") : translate("Idle behavior restored."));
    }
    if (id == "system.language") {
        const QString code = value.toString();
        bool known = false;
        for (const auto &entry : m_state.value("languages").toList())
            if (entry.toMap().value("value") == code)
                known = true;
        if (!known)
            return false;
        task.program = resolveExecutable("omarchy");
        task.arguments = {"language", code};
        task.success = translate("Language set to %1.").arg(code);
        task.retryCommand = "omarchy language " + code;
        return true;
    }
    if (id == "system.browser") {
        const QString browser = value.toString();
        if (!inList(m_state.value("browserOptions").toStringList(), browser))
            return false;
        return make("omarchy", {"default", "browser", browser},
                    translate("Default browser set to %1.").arg(browser));
    }
    if (id == "system.terminal") {
        const QString terminal = value.toString();
        if (!inList(m_state.value("terminalOptions").toStringList(), terminal))
            return false;
        return make("omarchy", {"default", "terminal", terminal},
                    translate("Default terminal set to %1.").arg(terminal));
    }
    if (id == "system.editor") {
        const QString editor = value.toString();
        if (!inList(m_state.value("editorOptions").toStringList(), editor))
            return false;
        return make("omarchy", {"default", "editor", editor},
                    translate("Default editor set to %1.").arg(editor));
    }
    if (id == "system.agent") {
        const QString agent = value.toString();
        if (!inList(m_state.value("agentOptions").toStringList(), agent))
            return false;
        return make("omarchy", {"default", "agent", agent},
                    translate("Default agent set to %1.").arg(agent));
    }
    if (id == "system.channel") {
        const QString channel = value.toString();
        if (!inList({"stable", "rc", "edge", "dev"}, channel))
            return false;
        task = terminalTask("omarchy channel set " + channel,
                            translate("Opened a terminal to switch channel."));
        return true;
    }
    return false;
}

bool Backend::actionFor(const QString &id, Task &task) const {
    const auto make = [&](const QString &program, const QStringList &arguments,
                          const QString &success = QString()) {
        task.program = resolveExecutable(program);
        task.arguments = arguments;
        task.success = success;
        return true;
    };

    if (id == "background.choose") {
        task = terminalTask(QString(), QString());
        task.program = resolveExecutable("omarchy-theme-bg-switcher");
        task.arguments = {};
        task.detached = true;
        task.refreshAfter = true;
        task.success = translate("Image picker opened.");
        return true;
    }
    if (id == "display.config") {
        task.program = resolveExecutable("omarchy-launch-config-editor");
        task.arguments = {QDir::homePath() + "/.config/hypr/monitors.lua"};
        task.detached = true;
        task.success = translate("Monitor layout opened.");
        return true;
    }
    if (id == "input.config") {
        task.program = resolveExecutable("omarchy-launch-config-editor");
        task.arguments = {QDir::homePath() + "/.config/hypr/input.lua"};
        task.detached = true;
        task.success = translate("Input settings opened.");
        return true;
    }
    if (id == "input.keybindings") {
        task.program = resolveExecutable("omarchy-launch-config-editor");
        task.arguments = {QDir::homePath() + "/.config/hypr/bindings.lua"};
        task.detached = true;
        task.success = translate("Keybindings opened.");
        return true;
    }
    if (id == "input.layout.setup") {
        task = terminalTask("omarchy-setup-keyboard",
                            translate("Opened the keyboard setup terminal."));
        return true;
    }
    if (id == "input.method.setup") {
        task = terminalTask("omarchy-setup-input",
                            translate("Opened the input method setup terminal."));
        return true;
    }
    if (id == "network.bluetooth.manage") {
        task = terminalTask("bluetoothctl", translate("Opened the Bluetooth console."));
        return true;
    }
    if (id == "power.screensaver")
        return make("omarchy-launch-screensaver", {"force"}, {});
    if (id == "power.suspend")
        return make("systemctl", {"suspend"}, {});
    if (id == "power.logout")
        return make("omarchy", {"system", "logout"}, {});
    if (id == "power.reboot")
        return make("omarchy", {"system", "reboot"}, {});
    if (id == "power.shutdown")
        return make("omarchy", {"system", "shutdown"}, {});
    if (id == "security.lock")
        return make("omarchy", {"system", "lock"}, {});
    if (id == "system.update.open") {
        task = terminalTask("omarchy update", translate("Opened the updater terminal."));
        return true;
    }
    return false;
}

void Backend::setValue(const QString &id, const QVariant &value) {
    if (id.startsWith("power.idle.")) {
        applyIdleSetting(id, value);
        return;
    }
    Task task;
    if (!taskFor(id, value, task)) {
        emit toast(translate("That control is not available right now."), true);
        return;
    }
    enqueue(task);
}

void Backend::activate(const QString &id) {
    if (id == "keyboard.open") {
        emit shortcutsRequested(false);
        return;
    }
    if (id == "keyboard.add") {
        emit shortcutsRequested(true);
        return;
    }
    if (id == "keyboard.reset") {
        resetAllShortcuts();
        return;
    }
    if (id == "about.copy") {
        copySystemInfo();
        return;
    }
    if (id == "about.help")
        return;
    if (id == "system.update.check") {
        checkForUpdates();
        refresh();
        return;
    }
    Task task;
    if (!actionFor(id, task)) {
        emit toast(translate("That action is not available right now."), true);
        return;
    }
    enqueue(task);
}

void Backend::enqueue(const Task &task) {
    m_tasks.append(task);
    if (m_busy)
        return;
    m_busy = true;
    m_pendingSuccess.clear();
    m_pendingError.clear();
    m_terminalRetries.clear();
    m_skipRefresh = false;
    emit busyChanged();
    runNext();
}

void Backend::runNext() {
    if (m_tasks.isEmpty()) {
        finishActions();
        return;
    }
    m_activeTask = m_tasks.takeFirst();
    if (m_activeTask.detached) {
        const QString command = m_activeTask.program;
        const bool started = QProcess::startDetached(m_activeTask.program, m_activeTask.arguments);
        if (!started)
            m_pendingError = translate("Could not launch %1.").arg(command);
        else if (!m_activeTask.success.isEmpty())
            m_pendingSuccess = m_activeTask.success;
        m_skipRefresh = m_skipRefresh || !m_activeTask.refreshAfter;
        QTimer::singleShot(0, this, &Backend::runNext);
        return;
    }
    m_processPending = true;
    m_actionTimedOut = false;
    m_actionProcess.start(m_activeTask.program, m_activeTask.arguments);
    m_actionTimeout.start();
}

void Backend::finishActionProcess() {
    if (!m_processPending)
        return;
    m_processPending = false;
    m_actionTimeout.stop();

    if (m_actionTimedOut) {
        m_pendingError = translate("The command timed out.");
    } else if (m_actionProcess.exitStatus() != QProcess::NormalExit
               || m_actionProcess.exitCode() != 0) {
        QString error = QString::fromUtf8(m_actionProcess.readAllStandardError()).trimmed();
        if (error.isEmpty())
            error = QString::fromUtf8(m_actionProcess.readAllStandardOutput()).trimmed();
        if (error.isEmpty())
            error = m_actionProcess.errorString();
        if (!m_activeTask.retryCommand.isEmpty())
            m_terminalRetries.append(m_activeTask.retryCommand);
        m_pendingError = translate("Command failed: %1").arg(error.left(240));
    } else if (!m_activeTask.success.isEmpty()) {
        m_pendingSuccess = m_activeTask.success;
    }
    m_actionProcess.close();
    QTimer::singleShot(0, this, &Backend::runNext);
}

void Backend::finishActions() {
    m_busy = false;
    emit busyChanged();

    for (const auto &command : m_terminalRetries)
        QProcess::startDetached(resolveExecutable("omarchy-launch-floating-terminal-with-presentation"),
                                {command});

    if (!m_pendingError.isEmpty()) {
        emit toast(m_pendingError, true);
    } else if (!m_terminalRetries.isEmpty()) {
        emit toast(translate("Authentication needed — continuing in a terminal."), false);
    } else if (!m_pendingSuccess.isEmpty()) {
        emit toast(m_pendingSuccess, false);
    }

    const bool skipRefresh = m_skipRefresh;
    m_pendingSuccess.clear();
    m_pendingError.clear();
    m_terminalRetries.clear();
    m_skipRefresh = false;
    m_tasks.clear();

    if (!skipRefresh)
        QTimer::singleShot(120, this, &Backend::refresh);
}

Backend::Task Backend::terminalTask(const QString &command, const QString &success) const {
    Task task;
    task.program = resolveExecutable("omarchy-launch-floating-terminal-with-presentation");
    task.arguments = {command};
    task.detached = true;
    task.success = success;
    return task;
}

void Backend::copySystemInfo() {
    QStringList report;
    report << "Nexus — Omarchy system report";
    report << "Computer: " + m_state.value("host").toString();
    report << "Processor: " + m_state.value("cpu").toString();
    report << "Graphics: " + m_state.value("gpu").toString();
    report << "Memory: " + m_state.value("memory").toString();
    report << "Storage: " + m_state.value("disk").toString();
    report << "Kernel: " + m_state.value("kernel").toString();
    report << "Omarchy: " + m_state.value("omarchyVersion").toString() + " ("
                  + m_state.value("channel").toString() + ")";
    report << "Theme: " + m_state.value("theme").toString();
    report << "Session: " + m_state.value("session").toString() + ", uptime "
                  + m_state.value("uptime").toString();
    report << "Language: " + m_state.value("language").toString();
    report << "Displays: " + m_state.value("monitors").toString().replace('\n', " | ");
    QGuiApplication::clipboard()->setText(report.join('\n'));
    emit toast(translate("System report copied to the clipboard."), false);
}

void Backend::applyIdleSetting(const QString &id, const QVariant &value) {
    const auto failure = [this](const QString &message) { emit toast(message, true); };

    if (id == "power.idle.lock" || id == "power.idle.screensaver") {
        const int seconds = value.toInt();
        if (seconds != 0 && (seconds < 60 || seconds > 86400)) {
            failure(translate("That idle timeout is not valid."));
            return;
        }

        QJsonObject shell;
        if (!readJsonObject(shellConfigPath(), shell)) {
            failure(translate("Could not read Omarchy's shell.json."));
            return;
        }
        QJsonObject idle = shell.value("idle").toObject();
        const QString key = id == "power.idle.lock" ? "lock" : "screensaver";
        idle.insert(key, seconds);
        shell.insert("idle", idle);

        QString error;
        const auto permissions = QFileInfo(shellConfigPath()).permissions();
        if (!writeJsonObject(shellConfigPath(), shell, permissions, error)) {
            failure(translate("Could not save the idle setting: %1").arg(error));
            return;
        }

        m_state.insert(id == "power.idle.lock" ? "idleLockSeconds" : "idleScreensaverSeconds",
                       seconds);
        rebuild();

        if (id == "power.idle.lock") {
            emit toast(seconds == 0 ? translate("Automatic screen off and lock disabled.")
                                   : translate("Screen off and lock after %1.")
                                         .arg(idleDuration(seconds)),
                       false);
        } else {
            emit toast(seconds == 0 ? translate("Automatic screensaver disabled.")
                                   : translate("Screensaver after %1.").arg(idleDuration(seconds)),
                       false);
        }
        return;
    }

    if (id == "power.idle.action") {
        const QString action = value.toString();
        const QStringList allowed{"nothing", "off", "suspend", "hibernate", "shutdown"};
        if (!allowed.contains(action)) {
            failure(translate("That idle action is not available."));
            return;
        }
        if (action == "hibernate" && !m_state.value("hibernateAvailable").toBool())
            return failure(translate("Hibernation is unavailable on this machine."));

        QJsonObject config;
        readJsonObject(idleConfigPath(), config);
        const int seconds = qMax(60, m_state.value("idleSeconds", 900).toInt());
        config.insert("action", action);
        config.insert("seconds", seconds);
        config.insert("enabled", action != "nothing");

        QString error;
        QDir().mkpath(QFileInfo(idleConfigPath()).absolutePath());
        if (!writeJsonObject(idleConfigPath(), config,
                             QFileDevice::ReadOwner | QFileDevice::WriteOwner, error)) {
            failure(translate("Could not save the idle action: %1").arg(error));
            return;
        }

        m_state.insert("idleAction", action);
        m_state.insert("idleEnabled", action != "nothing");
        m_state.insert("idleSeconds", seconds);
        rebuild();

        QString label = translate("Nothing");
        if (action == "off")
            label = translate("Turn display off");
        else if (action == "suspend")
            label = translate("Suspend");
        else if (action == "hibernate")
            label = translate("Hibernate");
        else if (action == "shutdown")
            label = translate("Shut down");

        emit toast(action == "nothing"
                       ? translate("Idle power action disabled.")
                       : translate("Idle power action: %1 after %2.").arg(label, idleDuration(seconds)),
                   false);
        return;
    }

    if (id == "power.idle.timeout") {
        const int seconds = value.toInt();
        if (seconds < 60 || seconds > 86400) {
            failure(translate("That idle delay is not valid."));
            return;
        }

        QJsonObject config;
        readJsonObject(idleConfigPath(), config);
        QString action = m_state.value("idleAction", "nothing").toString();
        if (action.isEmpty())
            action = "nothing";
        config.insert("action", action);
        config.insert("seconds", seconds);
        config.insert("enabled", action != "nothing");

        QString error;
        QDir().mkpath(QFileInfo(idleConfigPath()).absolutePath());
        if (!writeJsonObject(idleConfigPath(), config,
                             QFileDevice::ReadOwner | QFileDevice::WriteOwner, error)) {
            failure(translate("Could not save the idle delay: %1").arg(error));
            return;
        }

        m_state.insert("idleSeconds", seconds);
        rebuild();
        emit toast(translate("Idle power action delay set to %1.").arg(idleDuration(seconds)), false);
        return;
    }

    failure(translate("That idle setting is not available."));
}

void Backend::checkForUpdates() {
    if (m_updateRunning)
        return;
    m_updateRunning = true;
    m_updateTimedOut = false;
    m_updateProcess.close();
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LC_ALL", "C");
    m_updateProcess.setProcessEnvironment(environment);
    m_updateProcess.start(resolveExecutable("omarchy"), {"update", "available"});
    m_updateTimeout.start();
}

void Backend::finishUpdateCheck() {
    if (!m_updateRunning)
        return;
    m_updateRunning = false;
    m_updateTimeout.stop();
    const QString output = QString::fromUtf8(m_updateProcess.readAllStandardOutput()).trimmed();
    const int code = m_updateProcess.exitStatus() == QProcess::NormalExit
        ? m_updateProcess.exitCode()
        : -1;
    m_updateAvailable = updateVersion(output);
    m_updateUnknown = (m_updateTimedOut || code != 0) && m_updateAvailable.isEmpty();
    m_updateCheckedMs = QDateTime::currentMSecsSinceEpoch();
    m_updateProcess.close();
    m_state.insert("updateAvailable", m_updateAvailable);
    m_state.insert("updateUnknown", m_updateUnknown);
    rebuild();
}

void Backend::scanWifi() {
    if (m_scanningWifi)
        return;
    m_scanningWifi = true;
    m_wifiScanTimedOut = false;
    emit scanningWifiChanged();
    if (qEnvironmentVariableIsSet("NEXUS_DEMO")) {
        // Documentation images never show the machine's real networks.
        QTimer::singleShot(450, this, [this] {
            QVariantList networks;
            const auto add = [&networks](const QString &ssid, int signal,
                                         const QString &security, bool active) {
                QVariantMap network;
                network.insert("ssid", ssid);
                network.insert("signal", signal);
                network.insert("security", security);
                network.insert("active", active);
                networks.append(network);
            };
            add("AURORA-5G", 92, "WPA2", true);
            add("NEBULA-2.4", 74, "WPA2", false);
            add("ORBITAL GUEST", 61, QString(), false);
            add("SECTOR-7", 48, "WPA2", false);
            add("QUIET SIGNAL", 31, "WPA3", false);
            m_wifiNetworks = networks;
            m_scanningWifi = false;
            emit wifiNetworksChanged();
            emit scanningWifiChanged();
        });
        return;
    }
    m_wifiScanProcess.close();
    m_wifiScanProcess.start(resolveExecutable("nmcli"),
                            {"-t", "-f", "SSID,SIGNAL,SECURITY,IN-USE",
                             "device", "wifi", "list", "--rescan", "yes"});
    m_wifiScanTimeout.start();
}

void Backend::finishWifiScan() {
    if (!m_scanningWifi)
        return;
    m_wifiScanTimeout.stop();
    m_scanningWifi = false;

    const QString output = QString::fromUtf8(m_wifiScanProcess.readAllStandardOutput()).trimmed();
    const QString error = QString::fromUtf8(m_wifiScanProcess.readAllStandardError()).trimmed();

    struct Entry {
        QString ssid;
        int signal = 0;
        QString security;
        bool active = false;
    };
    QHash<QString, Entry> entries;
    for (const auto &line : linesOf(output)) {
        const auto fields = splitTerse(line);
        if (fields.size() < 4)
            continue;
        const QString ssid = fields.at(0);
        if (ssid.isEmpty() || ssid == "--")
            continue;
        const int signal = fields.at(1).toInt();
        Entry &entry = entries[ssid];
        entry.ssid = ssid;
        entry.signal = qMax(entry.signal, signal);
        entry.security = fields.at(2) == "--" ? QString() : fields.at(2);
        entry.active = entry.active || fields.at(3) == "*" || fields.at(3) == "yes";
    }

    QList<Entry> sorted = entries.values();
    std::sort(sorted.begin(), sorted.end(), [](const Entry &left, const Entry &right) {
        if (left.active != right.active)
            return left.active;
        if (left.signal != right.signal)
            return left.signal > right.signal;
        return left.ssid.localeAwareCompare(right.ssid) < 0;
    });

    QVariantList networks;
    for (const auto &entry : sorted) {
        QVariantMap network;
        network.insert("ssid", entry.ssid);
        network.insert("signal", entry.signal);
        network.insert("security", entry.security);
        network.insert("active", entry.active);
        networks.append(network);
    }
    m_wifiNetworks = networks;
    emit wifiNetworksChanged();
    emit scanningWifiChanged();

    if (m_wifiScanTimedOut)
        emit toast(translate("Wi-Fi scan timed out."), true);
    else if (!error.isEmpty() && networks.isEmpty())
        emit toast(translate("Could not scan networks: %1").arg(error.left(200)), true);
}

void Backend::connectWifi(const QString &ssid, const QString &password) {
    if (m_wifiBusy || ssid.trimmed().isEmpty())
        return;
    m_wifiBusy = true;
    m_wifiConnectTimedOut = false;
    m_wifiConnectingSsid = ssid;
    emit wifiBusyChanged();
    QStringList arguments{"device", "wifi", "connect", ssid};
    if (!password.isEmpty())
        arguments << "password" << password;
    m_wifiConnectProcess.close();
    m_wifiConnectProcess.start(resolveExecutable("nmcli"), arguments);
    m_wifiConnectTimeout.start();
}

void Backend::finishWifiConnect() {
    if (!m_wifiBusy)
        return;
    m_wifiConnectTimeout.stop();
    m_wifiBusy = false;
    const int code = m_wifiConnectProcess.exitStatus() == QProcess::NormalExit
        ? m_wifiConnectProcess.exitCode()
        : -1;
    QString error = QString::fromUtf8(m_wifiConnectProcess.readAllStandardError()).trimmed();
    if (error.isEmpty())
        error = QString::fromUtf8(m_wifiConnectProcess.readAllStandardOutput()).trimmed();

    if (m_wifiConnectTimedOut) {
        emit wifiConnectFinished(false, translate("The connection timed out."));
    } else if (code == 0) {
        emit wifiConnectFinished(true, {});
        emit toast(translate("Connected to %1.").arg(m_wifiConnectingSsid), false);
        refresh();
    } else {
        if (error.isEmpty())
            error = translate("NetworkManager rejected the connection.");
        emit wifiConnectFinished(false, error.left(300));
    }
    emit wifiBusyChanged();
}
