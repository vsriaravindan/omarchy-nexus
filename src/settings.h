#pragma once

#include <QVariantList>
#include <QVariantMap>

// Nexus' control surface. `build` is pure: it turns a snapshot of the machine
// (gathered by Backend) into the sections and rows the QML renders, so the
// catalog can be tested without touching the desktop.
namespace Settings {

QVariantList build(const QVariantMap &state);

QString parseTextSizePx(const QString &output);
int parsePercent(const QString &output);
QString formatUptime(double seconds);
QString humanBytes(qint64 bytes);
QStringList splitLines(const QString &text);

} // namespace Settings
