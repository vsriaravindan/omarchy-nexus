#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

// Pure helpers for the keyboard editor: chord normalization, display, the
// managed block in bindings.lua, and the recipes for Omarchy actions that are
// Lua functions rather than commands.
namespace Shortcuts {

QString canonicalKey(const QString &key);
QString displayKey(const QString &key);
QString canonicalChord(const QString &keys);
QString displayChord(const QString &keys);
QString categoryFor(const QString &description, bool custom);
int categoryRank(const QString &category);
QString luaQuote(const QString &value);
QString baseId(const QString &keys, const QString &description);
QString borrowFileFor(const QString &description);
QString optionsToLua(const QJsonObject &options);
QString managedBlock(const QJsonObject &metadata);
QString stripManagedBlock(const QString &content, bool *found, QString &error);
QString withManagedBlock(const QString &content, const QString &block, QString &error);

} // namespace Shortcuts
