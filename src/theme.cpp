// Follows Omarchy's active theme. The watcher follows Omacut (MIT, David
// Heinemeier Hansson); the palette lookup extends it to every HUD color.
#include "theme.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

namespace {
const QHash<QString, QString> kDefaults{
    {"accent", "#FFD60A"},
    {"background", "#05070f"},
    {"darker_background", "#03040a"},
    {"lighter_background", "#0b1224"},
    {"foreground", "#d6e9ff"},
    {"light_foreground", "#eaf6ff"},
    {"dark_foreground", "#5b7396"},
    {"selection", "#12233a"},
    {"red", "#ff3b5c"},
    {"green", "#2cf2a0"},
    {"yellow", "#ffd166"},
    {"magenta", "#ff2bd6"},
};
}

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current"
                                      : directory) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Corners follow Hyprland's effective rounding, which themes and personal
    // overrides can both set, so ask hyprctl rather than reading its config.
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable("hyprctl")
                  : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus status) {
                m_roundingTimeout.stop();
                const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput())
                                       .object()
                                       .value("int");
                if (code != 0 || status != QProcess::NormalExit || !value.isDouble()
                    || value.toInt(-1) < 0)
                    return;
                if (value.toInt() != m_radius) {
                    m_radius = value.toInt();
                    emit changed();
                }
            });
    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();
    reload();
}

Theme::~Theme() {
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

QHash<QString, QString> Theme::readColors(const QString &path) {
    QHash<QString, QString> colors;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return colors;
    const QString text = QString::fromUtf8(file.readAll());
    static const QRegularExpression expression(
        R"re(^\s*([a-z_]+)\s*=\s*["'](#[0-9a-fA-F]{6,8})["'])re",
        QRegularExpression::MultilineOption);
    auto it = expression.globalMatch(text);
    while (it.hasNext()) {
        const auto match = it.next();
        colors.insert(match.captured(1), match.captured(2).toLower());
    }
    return colors;
}

QString Theme::readAccent(const QString &path) {
    return readColors(path).value("accent", kDefaults.value("accent"));
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QString Theme::accentForeground() const {
    const QColor c(accent());
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    const double luminance = .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
    return luminance > .179 ? "black" : "white";
}

void Theme::reload() {
    refreshRounding();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // A theme switch replaces symlinks and files, so watch the parents too and
    // re-arm after every change. Watching the nearest existing ancestor means
    // installing Omarchy later works without restarting the app.
    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml",
                           m_directory + "/theme.name"};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    QHash<QString, QString> colors = kDefaults;
    const QHash<QString, QString> theme = readColors(m_directory + "/theme/colors.toml");
    for (auto it = theme.cbegin(); it != theme.cend(); ++it)
        colors.insert(it.key(), it.value());

    QString name;
    QFile nameFile(m_directory + "/theme.name");
    if (nameFile.open(QIODevice::ReadOnly))
        name = QString::fromUtf8(nameFile.readAll()).trimmed();
    if (name.isEmpty()) {
        const QString canonical = QFileInfo(m_directory + "/theme").canonicalFilePath();
        if (!canonical.isEmpty())
            name = QFileInfo(canonical).fileName();
    }
    if (name.isEmpty())
        name = "Omarchy";

    if (colors != m_colors || name != m_themeName) {
        m_colors = colors;
        m_themeName = name;
        emit changed();
    }
}
