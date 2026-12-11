#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QTimer>

// Follows the active Omarchy theme: the accent and the named palette colors
// used by the HUD, plus Hyprland's effective window rounding. A theme switch
// replaces files and symlinks, so the watcher is re-armed after every change.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor brightForeground READ brightForeground NOTIFY changed)
    Q_PROPERTY(QColor softForeground READ softForeground NOTIFY changed)
    Q_PROPERTY(QColor faintForeground READ faintForeground NOTIFY changed)
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)
    Q_PROPERTY(QColor selection READ selection NOTIFY changed)
    Q_PROPERTY(QColor red READ red NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor yellow READ yellow NOTIFY changed)
    Q_PROPERTY(QColor magenta READ magenta NOTIFY changed)
    Q_PROPERTY(QString themeName READ themeName NOTIFY changed)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr,
                   const QString &hyprctl = {});
    ~Theme() override;

    QColor accent() const { return QColor(m_colors.value("accent")); }
    QString accentForeground() const;
    int radius() const { return m_radius; }
    QColor background() const { return QColor(m_colors.value("background")); }
    QColor surface() const { return QColor(m_colors.value("lighter_background")); }
    QColor foreground() const { return QColor(m_colors.value("foreground")); }
    QColor brightForeground() const { return QColor(m_colors.value("light_foreground")); }
    QColor softForeground() const {
        QColor color = brightForeground();
        color.setAlphaF(0.95);
        return color;
    }
    QColor faintForeground() const {
        QColor color = brightForeground();
        color.setAlphaF(0.82);
        return color;
    }
    QColor muted() const { return QColor(m_colors.value("dark_foreground")); }
    QColor selection() const { return QColor(m_colors.value("selection")); }
    QColor red() const { return QColor(m_colors.value("red")); }
    QColor green() const { return QColor(m_colors.value("green")); }
    QColor yellow() const { return QColor(m_colors.value("yellow")); }
    QColor magenta() const { return QColor(m_colors.value("magenta")); }
    QString themeName() const { return m_themeName; }

    static QString readAccent(const QString &path);
    static QHash<QString, QString> readColors(const QString &path);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    QHash<QString, QString> m_colors;
    QString m_themeName;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
