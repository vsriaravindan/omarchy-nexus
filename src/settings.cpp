#include "settings.h"

#include <QCoreApplication>
#include <QList>
#include <QFile>
#include <QRegularExpression>

namespace {

QString t(const char *text) {
    return QCoreApplication::translate("Settings", text);
}

QVariantMap makeItem(const QString &id, const QString &label, const QString &description,
                     const QString &type, const QVariant &value) {
    QVariantMap item;
    item.insert("id", id);
    item.insert("label", label);
    item.insert("description", description);
    item.insert("type", type);
    item.insert("value", value);
    item.insert("display", QString());
    item.insert("options", QVariantList());
    item.insert("actionLabel", QString());
    item.insert("note", QString());
    item.insert("status", QString());
    item.insert("danger", false);
    item.insert("confirm", false);
    item.insert("min", 0);
    item.insert("max", 100);
    item.insert("step", 1);
    item.insert("unit", QString());
    return item;
}

QVariantMap option(const QVariant &value, const QString &label) {
    QVariantMap entry;
    entry.insert("value", value);
    entry.insert("label", label);
    return entry;
}

QString labelFor(const QVariantList &options, const QVariant &value) {
    for (const auto &entry : options) {
        const auto map = entry.toMap();
        if (map.value("value") == value)
            return map.value("label").toString();
    }
    return value.toString();
}

QVariantMap choiceItem(const QString &id, const QString &label, const QString &description,
                       const QVariant &value, const QVariantList &options,
                       const QString &note = {}) {
    QVariantMap item = makeItem(id, label, description, "choice", value);
    item.insert("options", options);
    item.insert("display", labelFor(options, value));
    if (!note.isEmpty())
        item.insert("note", note);
    return item;
}

QVariantMap toggleItem(const QString &id, const QString &label, const QString &description,
                       bool value) {
    QVariantMap item = makeItem(id, label, description, "toggle", value);
    item.insert("display", value ? t("On") : t("Off"));
    return item;
}

QVariantMap actionItem(const QString &id, const QString &label, const QString &description,
                       const QString &actionLabel, bool confirm = false, bool danger = false,
                       const QString &note = {}, const QString &display = {}) {
    QVariantMap item = makeItem(id, label, description, "action", QVariant());
    item.insert("actionLabel", actionLabel);
    item.insert("confirm", confirm);
    item.insert("danger", danger);
    item.insert("display", display);
    if (!note.isEmpty())
        item.insert("note", note);
    return item;
}

QVariantMap infoItem(const QString &id, const QString &label, const QString &description,
                     const QString &display, const QString &status = {}) {
    QVariantMap item = makeItem(id, label, description, "info", QString());
    item.insert("display", display);
    item.insert("status", status);
    return item;
}

QVariantMap sliderItem(const QString &id, const QString &label, const QString &description,
                       int value, int minimum, int maximum, int step, const QString &unit) {
    QVariantMap item = makeItem(id, label, description, "slider", value);
    item.insert("display", QString::number(value) + (unit.isEmpty() ? QString() : " " + unit));
    item.insert("min", minimum);
    item.insert("max", maximum);
    item.insert("step", step);
    item.insert("unit", unit);
    return item;
}

QVariantMap groupItem(const QString &title, const QVariantList &items) {
    QVariantMap group;
    group.insert("title", title);
    group.insert("items", items);
    return group;
}

QVariantMap sectionItem(const QString &id, const QString &title, const QString &subtitle,
                        const QString &icon, const QVariantList &groups) {
    QVariantMap section;
    section.insert("id", id);
    section.insert("title", title);
    section.insert("subtitle", subtitle);
    section.insert("icon", icon);
    int count = 0;
    for (const auto &group : groups)
        count += group.toMap().value("items").toList().size();
    section.insert("count", count);
    section.insert("groups", groups);
    return section;
}

QString prettify(const QString &value) {
    QString text = value;
    text.replace('-', ' ');
    text.replace('_', ' ');
    if (!text.isEmpty())
        text[0] = text.at(0).toUpper();
    return text;
}

QVariantList staticOptions(const QStringList &values) {
    QVariantList list;
    for (const auto &value : values)
        list.append(option(value, prettify(value)));
    return list;
}

QString stateString(const QVariantMap &state, const char *key, const QString &fallback = {}) {
    return state.value(key, fallback).toString();
}

bool stateBool(const QVariantMap &state, const char *key, bool fallback = false) {
    return state.value(key, fallback).toBool();
}

int stateInt(const QVariantMap &state, const char *key, int fallback = 0) {
    return state.value(key, fallback).toInt();
}

} // namespace

QString Settings::parseTextSizePx(const QString &output) {
    static const QRegularExpression expression(R"(text size:\s*(\d+))");
    const auto match = expression.match(output);
    return match.hasMatch() ? match.captured(1) : QString();
}

int Settings::parsePercent(const QString &output) {
    static const QRegularExpression expression(R"((\d+)\s*%)");
    const auto match = expression.match(output);
    return match.hasMatch() ? match.captured(1).toInt() : -1;
}

QString Settings::formatUptime(double seconds) {
    if (seconds < 0)
        return {};
    const qint64 total = static_cast<qint64>(seconds);
    const qint64 days = total / 86400;
    const qint64 hours = (total % 86400) / 3600;
    const qint64 minutes = (total % 3600) / 60;
    if (days > 0)
        return QString("%1d %2h").arg(days).arg(hours);
    if (hours > 0)
        return QString("%1h %2m").arg(hours).arg(minutes);
    return QString("%1m").arg(minutes);
}

QString Settings::humanBytes(qint64 bytes) {
    static const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    return QString::number(value, 'f', unit == 0 ? 0 : 1) + " " + units[unit];
}

QStringList Settings::splitLines(const QString &text) {
    QStringList lines;
    for (const auto &line : text.split('\n')) {
        const auto trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            lines.append(trimmed);
    }
    return lines;
}

QVariantList Settings::build(const QVariantMap &state) {
    const QStringList themes = state.value("themes").toStringList();
    const QStringList fonts = state.value("fonts").toStringList();

    QVariantList themeOptions;
    for (const auto &theme : themes)
        themeOptions.append(option(theme, theme));
    if (themeOptions.isEmpty())
        themeOptions.append(option(stateString(state, "theme"), stateString(state, "theme")));

    QVariantList fontOptions;
    for (const auto &font : fonts)
        fontOptions.append(option(font, font));
    if (fontOptions.isEmpty())
        fontOptions.append(option(stateString(state, "font"), stateString(state, "font")));

    // ------------------------------------------------------------ appearance

    QVariantList barPositionOptions{
        option("top", t("Top")), option("bottom", t("Bottom")),
        option("left", t("Left")), option("right", t("Right"))};
    QVariantList barBackgroundOptions{
        option("opaque", t("Opaque")), option("glassy", t("Glassy")),
        option("none", t("Clear"))};
    QVariantList cornersOptions{
        option("theme", t("Follow theme")), option("sharp", t("Sharp")),
        option("rounded", t("Rounded"))};
    QVariantList dockPositionOptions{
        option("top", t("Top")), option("bottom", t("Bottom")),
        option("left", t("Left")), option("right", t("Right"))};

    const int textSize = stateInt(state, "textSize", 12);
    const int volume = stateInt(state, "volume", 0);
    const int brightness = stateInt(state, "brightness", 50);
    const int nightlightTemp = stateInt(state, "nightlightTemp", 4000);
    const bool nightlightAvailable = stateBool(state, "nightlightAvailable", false);

    const auto appearance = sectionItem(
        "appearance", t("Appearance"),
        t("Theme, wallpaper, bar, and the shape of the desktop"),
        QStringLiteral("\uf53f"),
        QVariantList{
            groupItem(t("Theme & Wallpaper"),
                      QVariantList{
                          choiceItem("theme", t("Theme"), t("Palette for the shell, apps and terminals."),
                                     stateString(state, "theme"), themeOptions),
                          actionItem("background.next", t("Wallpaper"),
                                     t("Apply the next background in this theme."),
                                     t("Next"), false, false, {}, stateString(state, "background")),
                          actionItem("background.choose", t("Wallpaper library"),
                                     t("Pick any background from this theme."), t("Choose")),
                      }),
            groupItem(t("Bar & Dock"),
                      QVariantList{
                          choiceItem("bar.position", t("Bar position"),
                                     t("Which screen edge holds the Omarchy bar."),
                                     stateString(state, "barPosition", "top"), barPositionOptions),
                          choiceItem("bar.background", t("Bar material"),
                                     t("Opaque, glassy, or clear."),
                                     stateString(state, "barBackground", "glassy"),
                                     barBackgroundOptions),
                          toggleItem("bar.visible", t("Show top bar"),
                                     t("Hide the bar without stopping the shell."),
                                     !stateBool(state, "barHidden")),
                          choiceItem("dock.position", t("Dock position"),
                                     t("Where the app dock sits on floating workspaces."),
                                     stateString(state, "dockPosition", "bottom"),
                                     dockPositionOptions),
                          toggleItem("dock.autohide", t("Dock auto-hide"),
                                     t("Retract the dock until the pointer touches it."),
                                     stateBool(state, "dockAutohide")),
                      }),
            groupItem(t("Type & Shape"),
                      QVariantList{
                          choiceItem("font", t("Monospace font"),
                                     t("Used by terminals and the shell."),
                                     stateString(state, "font"), fontOptions),
                          sliderItem("text.size", t("Text size"),
                                     t("Scales the shell, GTK apps and terminals together."),
                                     textSize, 9, 20, 1, t("px")),
                          choiceItem("corners", t("Window corners"),
                                     t("Follow the theme, or force sharp or rounded windows."),
                                     stateString(state, "corners", "theme"), cornersOptions),
                      }),
        });

    // --------------------------------------------------------------- display

    const QString monitorSummary = stateString(state, "monitors", t("No monitor reported"));
    const QVariantList nightlightItems{
        toggleItem("display.nightlight", t("Night light"),
                   t("Warm the display for late sessions."),
                   stateBool(state, "nightlightEnabled", false)),
        sliderItem("display.nightlight.temp", t("Night light warmth"),
                   t("Lower values are warmer and dimmer."), nightlightTemp, 1500, 6500, 50,
                   t("K")),
    };

    QVariantList displayGroups{
        groupItem(t("Brightness & Output"),
                  QVariantList{
                      sliderItem("display.brightness", t("Brightness"),
                                 t("Backlight level for the focused display."), brightness, 0, 100, 1,
                                 "%"),
                      toggleItem("display.internal", t("Internal display"),
                                 t("Panel of this laptop."),
                                 stateBool(state, "internalDisplayOn", true)),
                      toggleItem("display.mirror", t("Mirror internal display"),
                                 t("Show the laptop panel on the external output."),
                                 stateBool(state, "mirrorOn", false)),
                  }),
        groupItem(t("Monitors"),
                  QVariantList{
                      infoItem("display.monitors", t("Active outputs"),
                               t("Connected displays, mode, refresh rate and scale."),
                               monitorSummary),
                      actionItem("display.config", t("Monitor layout"),
                                 t("Edit monitors.lua to place and scale displays."),
                                 t("Open")),
                  }),
    };
    if (nightlightAvailable)
        displayGroups.insert(1, groupItem(t("Night Light"), nightlightItems));
    else
        displayGroups.insert(1, groupItem(t("Night Light"), QVariantList{
            infoItem("display.nightlight", t("Night light"),
                     t("The sri.nightlight shell plugin is not installed."),
                     t("Unavailable"), "warn")}));

    const auto display = sectionItem(
        "display", t("Display"), t("Brightness, outputs, mirroring and night light"),
        QStringLiteral("\uf108"), displayGroups);

    // ----------------------------------------------------------------- input

    const auto input = sectionItem(
        "input", t("Input"), t("Keyboard layouts, input methods and devices"),
        QStringLiteral("\uf11c"),
        QVariantList{
            groupItem(t("Keyboard"),
                      QVariantList{
                          infoItem("input.layout", t("Current layout"),
                                   t("Active layout reported by Hyprland."),
                                   stateString(state, "keyboardLayout", t("Unknown"))),
                          actionItem("input.layout.next", t("Next layout"),
                                     t("Cycle through the configured keyboard layouts."),
                                     t("Switch")),
                          actionItem("input.layout.setup", t("Keyboard layouts"),
                                     t("Choose layouts and options in a terminal."),
                                     t("Change…")),
                      }),
            groupItem(t("Input Methods & Dictation"),
                      QVariantList{
                          infoItem("input.method", t("Input method"),
                                   t("Fcitx or IME state, with the active keyboard layout."),
                                   stateString(state, "inputMethod", t("None"))),
                          actionItem("input.method.setup", t("Configure input methods"),
                                     t("Add an IME or change its key bindings."),
                                     t("Configure…")),
                      }),
            groupItem(t("Advanced"),
                      QVariantList{
                          actionItem("input.config", t("Input devices"),
                                     t("Touchpad, mouse and keyboard options live here."),
                                     t("Edit")),
                          actionItem("input.keybindings", t("Omarchy keybindings"),
                                     t("Open Omarchy's read-only keybinding list."),
                                     t("Open")),
                      }),
        });

    // -------------------------------------------------------------- keyboard

    const auto keyboard = sectionItem(
        "keyboard", t("Keyboard"), t("Every Omarchy shortcut, rebindable and resettable"),
        QStringLiteral("\uf11c"),
        QVariantList{
            groupItem(t("Shortcut Editor"),
                      QVariantList{
                          actionItem("keyboard.open", t("Keyboard shortcuts"),
                                     t("Browse every binding Omarchy loads, including yours."),
                                     t("Open")),
                          actionItem("keyboard.add", t("Add custom shortcut"),
                                     t("Bind your own command to a key combination."),
                                     t("Add")),
                          actionItem("keyboard.reset", t("Return to defaults"),
                                     t("Remove Nexus overrides and custom shortcuts; Omarchy defaults return."),
                                     t("Reset"), true, true),
                          infoItem("keyboard.file", t("Managed block"),
                                   t("Nexus writes a marked block in bindings.lua and leaves the rest untouched."),
                                   QStringLiteral("bindings.lua"), "ok"),
                      }),
        });

    // --------------------------------------------------------------- network

    const QString networkName = stateString(state, "networkName");
    const QString networkType = stateString(state, "networkType");
    QString networkDisplay = t("Not connected");
    if (!networkName.isEmpty()) {
        networkDisplay = networkName;
        if (networkType.contains("wireless"))
            networkDisplay += " · " + QString::number(stateInt(state, "networkSignal")) + "%";
    }
    const bool wifiEnabled = stateBool(state, "wifiEnabled", true);
    const bool connected = !networkName.isEmpty();

    QVariantList wirelessItems{
        toggleItem("network.wifi", t("Wi-Fi"), t("Wireless radio and connection."), wifiEnabled),
        infoItem("network.status", t("Connection"),
                 t("Active network on this machine."), networkDisplay,
                 connected ? "ok" : ""),
    };
    if (wifiEnabled) {
        wirelessItems.append(actionItem("network.scan", t("Available networks"),
                                        t("Scan, choose a network, and join it."), t("Scan…")));
        if (connected)
            wirelessItems.append(actionItem("network.disconnect", t("Disconnect"),
                                            t("Leave the current wireless network."),
                                            t("Disconnect")));
    }

    QVariantList dnsOptions{
        option("DHCP", t("Automatic (DHCP)")), option("Cloudflare", "Cloudflare"),
        option("Google", "Google"), option("Custom", t("Custom"))};

    const QStringList devices = state.value("bluetoothDevices").toStringList();

    const auto network = sectionItem(
        "network", t("Network"), t("Wi-Fi, DNS and Bluetooth"),
        QStringLiteral("\uf1eb"),
        QVariantList{
            groupItem(t("Wireless"), wirelessItems),
            groupItem(t("Resolver"),
                      QVariantList{
                          choiceItem("network.dns", t("DNS provider"),
                                     t("Name resolution for every connection."),
                                     stateString(state, "dns", "DHCP"), dnsOptions,
                                     t("Changing DNS may ask for authentication.")),
                      }),
            groupItem(t("Bluetooth"),
                      QVariantList{
                          toggleItem("network.bluetooth", t("Bluetooth"),
                                     t("Adapter power and discoverability."),
                                     stateBool(state, "bluetoothOn", false)),
                          infoItem("network.bluetooth.devices", t("Connected devices"),
                                   t("Bluetooth devices with an active link."),
                                   devices.isEmpty() ? t("None connected")
                                                     : devices.join(", ")),
                          actionItem("network.bluetooth.manage", t("Bluetooth devices"),
                                     t("Pair, trust and connect devices."), t("Manage…")),
                      }),
        });

    // ----------------------------------------------------------------- sound

    const QVariantList sinks = state.value("sinks").toList();
    const QVariantList sources = state.value("sources").toList();
    QVariantList sinkOptions = sinks;
    QVariantList sourceOptions = sources;
    if (sinkOptions.isEmpty())
        sinkOptions.append(option(stateString(state, "sink"), t("Default output")));
    if (sourceOptions.isEmpty())
        sourceOptions.append(option(stateString(state, "source"), t("Default input")));

    const auto sound = sectionItem(
        "sound", t("Sound"), t("Output, input and speaker shaping"),
        QStringLiteral("\uf028"),
        QVariantList{
            groupItem(t("Output"),
                      QVariantList{
                          sliderItem("sound.volume", t("Volume"),
                                     t("Level of the default output."), volume, 0, 100, 1, "%"),
                          toggleItem("sound.mute", t("Mute output"),
                                     t("Silence the default output."),
                                     stateBool(state, "muted", false)),
                          choiceItem("sound.sink", t("Output device"),
                                     t("Where audio plays."), stateString(state, "sink"),
                                     sinkOptions),
                      }),
            groupItem(t("Input"),
                      QVariantList{
                          toggleItem("sound.mic", t("Mute microphone"),
                                     t("Silence the default input."),
                                     stateBool(state, "micMuted", false)),
                          choiceItem("sound.source", t("Input device"),
                                     t("Where the microphone signal comes from."),
                                     stateString(state, "source"), sourceOptions),
                      }),
        });

    // ----------------------------------------------------------------- power

    const QVariantList profileOptions = staticOptions(
        state.value("powerProfiles").toStringList().isEmpty()
            ? QStringList{"power-saver", "balanced", "performance"}
            : state.value("powerProfiles").toStringList());

    QString batteryDisplay = t("No battery");
    QString batteryStatus;
    if (stateBool(state, "batteryPresent", false)) {
        batteryDisplay = QString::number(stateInt(state, "batteryPercent")) + "%";
        const QString batteryState = stateString(state, "batteryState");
        if (!batteryState.isEmpty())
            batteryDisplay += " · " + batteryState;
        const QString rate = stateString(state, "batteryRate");
        if (!rate.isEmpty())
            batteryDisplay += " · " + rate;
        if (stateInt(state, "batteryPercent") <= 15)
            batteryStatus = "warn";
    }

    const bool hibernateAvailable = stateBool(state, "hibernateAvailable", false);
    const int idleScreensaver = qMax(0, stateInt(state, "idleScreensaverSeconds", 150));
    const int idleLock = qMax(0, stateInt(state, "idleLockSeconds", 300));
    const QString idleAction = stateString(state, "idleAction", "nothing");
    const int idleSeconds = qMax(60, stateInt(state, "idleSeconds", 900));

    const auto secondsLabel = [](int seconds) {
        if (seconds <= 0)
            return t("Never");
        const int precision = seconds % 60 == 0 ? 0 : 1;
        return QString::number(seconds / 60.0, 'f', precision) + " " + t("min");
    };
    const auto secondsOptions = [&](QList<int> values, int current) {
        QVariantList list;
        for (int seconds : values)
            list.append(option(seconds, secondsLabel(seconds)));
        bool found = false;
        for (const auto &entry : list)
            if (entry.toMap().value("value").toInt() == current)
                found = true;
        if (!found)
            list.append(option(current, secondsLabel(current)));
        return list;
    };

    QVariantList idleActionOptions{
        option("nothing", t("Nothing")),
        option("off", t("Turn display off")),
        option("suspend", t("Suspend")),
    };
    if (hibernateAvailable)
        idleActionOptions.append(option("hibernate", t("Hibernate")));
    idleActionOptions.append(option("shutdown", t("Shut down")));
    bool idleActionKnown = false;
    for (const auto &entry : idleActionOptions)
        if (entry.toMap().value("value").toString() == idleAction)
            idleActionKnown = true;
    if (!idleActionKnown)
        idleActionOptions.append(option(idleAction, idleAction));

    QString idleActionNote;
    if (idleAction == "shutdown")
        idleActionNote = t("Shut down closes every app automatically.");
    else if (idleAction == "suspend" || idleAction == "hibernate")
        idleActionNote = t("Runs automatically while the machine is idle.");
    else if (idleAction == "off")
        idleActionNote = t("Turns the display off without locking the session.");

    QVariantList idleItems{
        choiceItem("power.idle.screensaver", t("Screensaver after"),
                   t("Start the Omarchy screensaver after this much idle time."),
                   idleScreensaver,
                   secondsOptions({0, 60, 120, 150, 300, 600, 900, 1800}, idleScreensaver)),
        choiceItem("power.idle.lock", t("Screen off & lock after"),
                   t("Lock the session and turn the display off after this much idle time."),
                   idleLock, secondsOptions({0, 60, 150, 300, 600, 900, 1800, 3600}, idleLock)),
        choiceItem("power.idle.action", t("Power action after idle"),
                   t("Run this through the Nexus shell service when the machine stays idle."),
                   idleAction, idleActionOptions, idleActionNote),
        choiceItem("power.idle.timeout", t("Power action delay"),
                   t("How long the machine must stay idle before the power action."),
                   idleSeconds, secondsOptions({60, 120, 300, 600, 900, 1800, 3600}, idleSeconds)),
    };
    if (!hibernateAvailable)
        idleItems.append(infoItem("power.hibernate", t("Hibernate"),
                                  t("Hibernation needs a swap device this machine does not have."),
                                  t("Unavailable"), "warn"));

    const auto power = sectionItem(
        "power", t("Power"), t("Profiles, battery, idle behavior and session actions"),
        QStringLiteral("\uf0e7"),
        QVariantList{
            groupItem(t("Power"),
                      QVariantList{
                          choiceItem("power.profile", t("Power profile"),
                                     t("Balance performance and battery for this power source."),
                                     stateString(state, "powerProfile", "balanced"),
                                     profileOptions),
                          infoItem("power.battery", t("Battery"), t("Charge and draw of this laptop."),
                                   batteryDisplay, batteryStatus),
                          toggleItem("power.stayawake", t("Stay awake"),
                                     t("Keep the system and display from idling."),
                                     stateBool(state, "stayAwake", false)),
                          actionItem("power.screensaver", t("Screensaver"),
                                     t("Start the Omarchy screensaver now."), t("Start")),
                          actionItem("power.suspend", t("Suspend"),
                                     t("Sleep the machine; the session stays in memory."),
                                     t("Suspend"), true),
                      }),
            groupItem(t("Idle"), idleItems),
            groupItem(t("Session"),
                      QVariantList{
                          actionItem("power.logout", t("Log out"),
                                     t("Close every app and end the Hyprland session."),
                                     t("Log out"), true, true),
                          actionItem("power.reboot", t("Reboot"),
                                     t("Restart this machine."), t("Reboot"), true, true),
                          actionItem("power.shutdown", t("Shut down"),
                                     t("Power this machine off."), t("Shut down"), true, true),
                      }),
        });

    // ---------------------------------------------------------------- system

    const QString updateAvailable = stateString(state, "updateAvailable");
    QString updateDisplay = t("Up to date");
    QString updateStatus = "ok";
    if (!updateAvailable.isEmpty()) {
        updateDisplay = t("%1 available").replace("%1", updateAvailable);
        updateStatus = "warn";
    } else if (stateBool(state, "updateUnknown")) {
        updateDisplay = t("Check failed");
        updateStatus = "warn";
    }
    const QString installedVersion = stateString(state, "omarchyVersion", t("Unknown"));

    const QStringList browsers = state.value("browserOptions").toStringList().isEmpty()
        ? QStringList{"chromium", "brave-origin", "firefox", "zen"}
        : state.value("browserOptions").toStringList();
    const QStringList terminals = state.value("terminalOptions").toStringList().isEmpty()
        ? QStringList{"alacritty", "foot", "ghostty", "kitty"}
        : state.value("terminalOptions").toStringList();
    const QStringList editors = state.value("editorOptions").toStringList().isEmpty()
        ? QStringList{"code", "zed", "helix", "vim", "nvim"}
        : state.value("editorOptions").toStringList();
    const QStringList agents = state.value("agentOptions").toStringList();

    const QHash<QString, QString> browserLabels{
        {"chromium", "Chromium"}, {"chrome", "Google Chrome"}, {"brave", "Brave"},
        {"brave-origin", "Brave Origin"}, {"edge", "Microsoft Edge"},
        {"firefox", "Firefox"}, {"zen", "Zen"}};
    const QHash<QString, QString> editorLabels{
        {"code", "VS Code"}, {"cursor", "Cursor"}, {"zed", "Zed"},
        {"sublime_text", "Sublime Text"}, {"helix", "Helix"}, {"vim", "Vim"},
        {"emacs", "Emacs"}, {"nvim", "Neovim"}};
    QVariantList browserOptions;
    for (const auto &browser : browsers)
        browserOptions.append(option(browser, browserLabels.value(browser, prettify(browser))));
    QVariantList terminalOptions = staticOptions(terminals);
    QVariantList editorOptions;
    for (const auto &editor : editors)
        editorOptions.append(option(editor, editorLabels.value(editor, prettify(editor))));
    QVariantList agentOptions;
    for (const auto &agent : agents) {
        QString label = agent;
        if (agent == "dsh")
            label = "DeepSeek Harness";
        else if (agent == "opencode")
            label = "OpenCode";
        else if (agent == "claude")
            label = "Claude";
        else if (agent == "codex")
            label = "Codex";
        else if (agent == "agy")
            label = "Antigravity";
        else if (agent == "cursor-agent")
            label = "Cursor CLI";
        else if (agent == "commandcode")
            label = "Command Code";
        else if (agent == "kiro-cli")
            label = "Kiro CLI";
        else
            label = prettify(agent);
        agentOptions.append(option(agent, label));
    }

    QVariantList languageOptions = state.value("languages").toList();
    if (languageOptions.isEmpty())
        languageOptions.append(option(stateString(state, "language", "en"), "English"));

    QVariantList channelOptions{
        option("stable", "Stable"), option("rc", "Release candidate"),
        option("edge", "Edge"), option("dev", "Dev")};
    QVariantMap channelItem = choiceItem(
        "system.channel", t("Package channel"),
        t("Stable is recommended; dev links a source checkout."),
        stateString(state, "channel", "stable"), channelOptions,
        t("Switching channel opens a terminal for sudo."));
    channelItem.insert("confirm", true);

    const auto system = sectionItem(
        "system", t("System"), t("Updates, defaults and language"),
        QStringLiteral("\uf085"),
        QVariantList{
            groupItem(t("Updates"),
                      QVariantList{
                          infoItem("system.updates", t("Omarchy update"),
                                   t("Installed %1.").replace("%1", installedVersion),
                                   updateDisplay, updateStatus),
                          actionItem("system.update.open", t("Open updater"),
                                     t("Update every package in a terminal."), t("Run")),
                          actionItem("system.update.check", t("Check again"),
                                     t("Re-read the update state and every other control."),
                                     t("Refresh")),
                          channelItem,
                      }),
            groupItem(t("Defaults"),
                      QVariantList{
                          choiceItem("system.browser", t("Browser"),
                                     t("Default for links and web apps."),
                                     stateString(state, "defaultBrowser"), browserOptions),
                          choiceItem("system.terminal", t("Terminal"),
                                     t("Default for Omarchy commands."),
                                     stateString(state, "defaultTerminal"), terminalOptions),
                          choiceItem("system.editor", t("Editor"),
                                     t("Default for configuration files."),
                                     stateString(state, "defaultEditor"), editorOptions),
                          choiceItem("system.agent", t("Coding agent"),
                                     t("Agent launched by Omarchy shortcuts."),
                                     stateString(state, "defaultAgent"), agentOptions),
                      }),
            groupItem(t("Locale"),
                      QVariantList{
                          choiceItem("system.language", t("Language"),
                                     t("Omarchy, its apps, and this window."),
                                     stateString(state, "language", "en"), languageOptions),
                          infoItem("system.timezone", t("Time zone"),
                                   t("Managed by systemd; change it in a terminal."),
                                   stateString(state, "timezone", t("Unknown"))),
                      }),
        });

    // -------------------------------------------------------------- security

    const QStringList fingerprints = state.value("fingerprints").toStringList();
    const QString firewall = stateString(state, "firewall", "inactive");
    const QString encryption = stateString(state, "encryption");

    const auto security = sectionItem(
        "security", t("Security"), t("Session lock, authentication and protection"),
        QStringLiteral("\uf023"),
        QVariantList{
            groupItem(t("Authentication"),
                      QVariantList{
                          actionItem("security.lock", t("Lock now"),
                                     t("Lock the session and turn the display off."),
                                     t("Lock")),
                          infoItem("security.fingerprint", t("Fingerprints"),
                                   t("Enrolled for this account."),
                                   fingerprints.isEmpty() ? t("None enrolled")
                                                          : fingerprints.join(", "),
                                   fingerprints.isEmpty() ? "warn" : "ok"),
                          infoItem("security.sudo", t("Privilege prompt"),
                                   t("How sudo and polkit authenticate."),
                                   stateBool(state, "sudoFingerprint")
                                       ? t("Fingerprint + password")
                                       : t("Password only")),
                          infoItem("security.lockscreen", t("Lock screen"),
                                   t("Authentication at the Omarchy lock screen."),
                                   stateBool(state, "lockFingerprint")
                                       ? t("Fingerprint + password")
                                       : t("Password only")),
                      }),
            groupItem(t("Protection"),
                      QVariantList{
                          infoItem("security.firewall", t("Firewall"),
                                   t("ufw service state."),
                                   firewall == "active" ? t("Active")
                                   : firewall == "inactive" ? t("Inactive")
                                                            : t("Not installed"),
                                   firewall == "inactive" ? "warn" : ""),
                          infoItem("security.encryption", t("Disk encryption"),
                                   t("Root filesystem."),
                                   encryption.isEmpty() ? t("Not encrypted") : encryption),
                      }),
        });

    // ----------------------------------------------------------------- about

    const auto about = sectionItem(
        "about", t("About"), t("This machine, this session, and Nexus"),
        QStringLiteral("\uf05a"),
        QVariantList{
            groupItem(t("Machine"),
                      QVariantList{
                          infoItem("about.host", t("Computer"), t("Model reported by firmware."),
                                   stateString(state, "host", t("Unknown"))),
                          infoItem("about.cpu", t("Processor"), t("CPU in this machine."),
                                   stateString(state, "cpu", t("Unknown"))),
                          infoItem("about.gpu", t("Graphics"), t("Active GPU."),
                                   stateString(state, "gpu", t("Unknown"))),
                          infoItem("about.memory", t("Memory"), t("Installed and used."),
                                   stateString(state, "memory", t("Unknown"))),
                          infoItem("about.disk", t("Storage"), t("Root filesystem usage."),
                                   stateString(state, "disk", t("Unknown"))),
                          infoItem("about.kernel", t("Kernel"), t("Running Linux kernel."),
                                   stateString(state, "kernel")),
                      }),
            groupItem(t("Session"),
                      QVariantList{
                          infoItem("about.omarchy", t("Omarchy"), t("Package version and channel."),
                                   stateString(state, "omarchyVersion") + " · "
                                       + stateString(state, "channel")),
                          infoItem("about.session", t("Session"), t("Compositor and uptime."),
                                   stateString(state, "session") + " · "
                                       + stateString(state, "uptime")),
                          infoItem("about.theme", t("Theme"), t("Active Omarchy theme."),
                                   stateString(state, "theme")),
                          infoItem("about.language", t("Language"), t("Current Omarchy language."),
                                   stateString(state, "language")),
                      }),
            groupItem(t("Nexus"),
                      QVariantList{
                          actionItem("about.copy", t("Copy system report"),
                                     t("Put the full machine report on the clipboard."),
                                     t("Copy")),
                          actionItem("about.help", t("Keyboard shortcuts"),
                                     t("Every control works from the keyboard."),
                                     t("Show")),
                      }),
        });

    return QVariantList{appearance, display, input, keyboard, network, sound, power,
                        system, security, about};
}
