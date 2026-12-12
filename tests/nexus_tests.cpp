#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>

#include "settings.h"
#include "shortcuts.h"
#include "theme.h"
#include "translator.h"

namespace {
void writeFile(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(contents);
    file.close();
}

QVariantMap findItem(const QVariantList &sections, const QString &id)
{
    for (const auto &section : sections) {
        for (const auto &group : section.toMap().value("groups").toList()) {
            for (const auto &entry : group.toMap().value("items").toList()) {
                const auto item = entry.toMap();
                if (item.value("id").toString() == id)
                    return item;
            }
        }
    }
    return {};
}

QVariantMap baseState()
{
    QVariantMap state;
    state.insert("themes", QStringList{"Neon Hud", "Nord", "Tokyo Night"});
    state.insert("theme", "Neon Hud");
    state.insert("fonts", QStringList{"JetBrainsMono Nerd Font", "Adwaita Mono"});
    state.insert("font", "JetBrainsMono Nerd Font");
    state.insert("background", "Neon Grid");
    state.insert("barPosition", "top");
    state.insert("barBackground", "glassy");
    state.insert("barHidden", false);
    state.insert("textSize", 12);
    state.insert("corners", "theme");
    state.insert("dockPosition", "bottom");
    state.insert("dockAutohide", false);
    state.insert("nightlightAvailable", true);
    state.insert("nightlightEnabled", true);
    state.insert("nightlightTemp", 2450);
    state.insert("brightness", 68);
    state.insert("internalDisplayOn", true);
    state.insert("mirrorOn", false);
    state.insert("monitors", "eDP-1 · 1920×1080 · 60 Hz · 1.5×");
    state.insert("keyboardLayout", "us");
    state.insert("inputMethod", "None · us");
    state.insert("wifiEnabled", true);
    state.insert("networkName", "AURORA-5G");
    state.insert("networkType", "802-11-wireless");
    state.insert("networkSignal", 92);
    state.insert("wifiDevice", "wlp2s0");
    state.insert("dns", "DHCP");
    state.insert("bluetoothOn", true);
    state.insert("bluetoothDevices", QStringList{"Nexus Keys"});
    state.insert("volume", 42);
    state.insert("muted", false);
    state.insert("micMuted", false);
    state.insert("sink", "alsa_output.test");
    state.insert("source", "alsa_input.test");
    QVariantMap sink;
    sink.insert("value", "alsa_output.test");
    sink.insert("label", "Built-in Audio");
    state.insert("sinks", QVariantList{sink});
    QVariantMap source;
    source.insert("value", "alsa_input.test");
    source.insert("label", "Built-in Microphone");
    state.insert("sources", QVariantList{source});
    state.insert("sinkNodes", QVariantMap{{"alsa_output.test", "58"}});
    state.insert("sourceNodes", QVariantMap{{"alsa_input.test", "59"}});
    state.insert("powerProfile", "balanced");
    state.insert("powerProfiles", QStringList{"power-saver", "balanced", "performance"});
    state.insert("batteryPresent", true);
    state.insert("batteryPercent", 42);
    state.insert("batteryState", "Charging");
    state.insert("batteryRate", "34.4W");
    state.insert("stayAwake", false);
    state.insert("idleScreensaverSeconds", 0);
    state.insert("idleLockSeconds", 0);
    state.insert("idleAction", "nothing");
    state.insert("idleSeconds", 900);
    state.insert("hibernateAvailable", false);
    state.insert("updateAvailable", "9.9.9");
    state.insert("updateUnknown", false);
    state.insert("omarchyVersion", "4.5.0-3");
    state.insert("channel", "stable");
    state.insert("defaultBrowser", "brave-origin");
    state.insert("defaultTerminal", "foot");
    state.insert("defaultEditor", "nvim");
    state.insert("defaultAgent", "dsh");
    state.insert("browserOptions", QStringList{"chromium", "brave-origin", "firefox"});
    state.insert("terminalOptions", QStringList{"foot", "kitty"});
    state.insert("editorOptions", QStringList{"nvim", "code"});
    state.insert("agentOptions", QStringList{"dsh", "claude"});
    QVariantMap language;
    language.insert("value", "en");
    language.insert("label", "English");
    state.insert("languages", QVariantList{language});
    state.insert("language", "en");
    state.insert("timezone", "Asia/Kolkata");
    state.insert("fingerprints", QStringList{"right-index-finger"});
    state.insert("sudoFingerprint", true);
    state.insert("lockFingerprint", true);
    state.insert("firewall", "active");
    state.insert("encryption", "LUKS encrypted");
    state.insert("host", "Nexus Reference");
    state.insert("cpu", "Nexus Core");
    state.insert("gpu", "Nexus Graphics");
    state.insert("memory", "32.0 GiB · 11.4 GiB used");
    state.insert("disk", "284 GiB / 1.0 TiB");
    state.insert("kernel", "6.16.0-nexus");
    state.insert("session", "Hyprland (Wayland)");
    state.insert("uptime", "3h 12m");
    return state;
}
} // namespace

class NexusTests : public QObject {
    Q_OBJECT

private slots:
    void parsesTextSize()
    {
        QCOMPARE(Settings::parseTextSizePx("text size: 16 (default) px"), QString("16"));
        QCOMPARE(Settings::parseTextSizePx("text size: 12 px"), QString("12"));
        QCOMPARE(Settings::parseTextSizePx("nothing here"), QString());
    }

    void parsesPercent()
    {
        QCOMPARE(Settings::parsePercent("intel_backlight,backlight,20400,17%,120000"), 17);
        QCOMPARE(Settings::parsePercent("100%"), 100);
        QCOMPARE(Settings::parsePercent("unknown"), -1);
    }

    void shortcutsNormalizeChords()
    {
        QCOMPARE(Shortcuts::canonicalChord("SUPER + code:10"), QString("SUPER+1"));
        QCOMPARE(Shortcuts::displayChord("SUPER + code:10"), QString("SUPER + 1"));
        QCOMPARE(Shortcuts::canonicalChord("SUPER + shift + K"), QString("SUPER+SHIFT+K"));
        QCOMPARE(Shortcuts::canonicalChord("SUPER + ,"), QString("SUPER+COMMA"));
        QCOMPARE(Shortcuts::displayChord("SUPER + grave"), QString("SUPER + GRAVE"));
        QCOMPARE(Shortcuts::displayChord("XF86AudioRaiseVolume"), QString("XF86AudioRaiseVolume"));
        QCOMPARE(Shortcuts::luaQuote("a\"b\n"), QString("\"a\\\"b\\n\""));
    }

    void shortcutsCategorize()
    {
        QCOMPARE(Shortcuts::categoryFor("Switch to workspace 2", false), QString("Workspaces"));
        QCOMPARE(Shortcuts::categoryFor("Volume up", false), QString("Media & input"));
        QCOMPARE(Shortcuts::categoryFor("Keybindings", false), QString("Apps & menus"));
        QCOMPARE(Shortcuts::categoryFor("Full screen", false), QString("Windows"));
        QCOMPARE(Shortcuts::categoryFor("Lock system", false), QString("System"));
        QCOMPARE(Shortcuts::categoryFor("My thing", false), QString("Other"));
        QCOMPARE(Shortcuts::categoryFor("My thing", true), QString("Custom"));
    }

    void shortcutsManagedBlock()
    {
        QJsonObject options;
        options.insert("locked", true);
        options.insert("repeating", true);
        QJsonObject overrideItem;
        overrideItem.insert("sourceKeys", "SUPER + K");
        overrideItem.insert("keys", "SUPER + F1");
        overrideItem.insert("description", "Keybindings");
        overrideItem.insert("kind", "exec");
        overrideItem.insert("action", "omarchy-menu-keybindings");
        overrideItem.insert("options", options);
        QJsonObject metadata;
        metadata.insert("overrides", QJsonArray{overrideItem});
        metadata.insert("custom", QJsonArray{});

        const QString block = Shortcuts::managedBlock(metadata);
        QVERIFY(block.contains("-- >>> nexus-managed-shortcuts >>>"));
        QVERIFY(block.contains("hl.unbind(\"SUPER + K\")"));
        QVERIFY(block.contains("o.bind(\"SUPER + F1\", \"Keybindings\", \"omarchy-menu-keybindings\", { locked = true, repeating = true })"));

        const QString original = "o.bind(\"SUPER + X\", \"Existing\", \"cmd\")\n";
        QString error;
        const QString merged = Shortcuts::withManagedBlock(original, block, error);
        QVERIFY(error.isEmpty());
        QVERIFY(merged.contains("SUPER + X"));
        bool found = false;
        const QString stripped = Shortcuts::stripManagedBlock(merged, &found, error);
        QVERIFY(error.isEmpty());
        QVERIFY(found);
        QCOMPARE(stripped.trimmed(), original.trimmed());
    }

    void shortcutsBorrowBlock()
    {
        QJsonObject overrideItem;
        overrideItem.insert("sourceKeys", "SUPER + C");
        overrideItem.insert("keys", "SUPER + F2");
        overrideItem.insert("description", "Universal copy");
        overrideItem.insert("kind", "borrow");
        overrideItem.insert("action", "Universal copy");
        overrideItem.insert("borrowFile", Shortcuts::borrowFileFor("Universal copy"));
        QJsonObject metadata;
        metadata.insert("overrides", QJsonArray{overrideItem});
        metadata.insert("custom", QJsonArray{});
        const QString block = Shortcuts::managedBlock(metadata);
        QVERIFY(block.contains("local function nexus_borrow"));
        QVERIFY(block.contains("default/hypr/bindings/clipboard.lua"));
        QVERIFY(block.contains("nexus_borrowed_1"));
        QVERIFY(block.contains("o.bind(\"SUPER + F2\", \"Universal copy\""));
    }

    void formatsUptime()
    {
        QCOMPARE(Settings::formatUptime(0), QString("0m"));
        QCOMPARE(Settings::formatUptime(3660), QString("1h 1m"));
        QCOMPARE(Settings::formatUptime(90061), QString("1d 1h"));
    }

    void formatsBytes()
    {
        QCOMPARE(Settings::humanBytes(0), QString("0 B"));
        QCOMPARE(Settings::humanBytes(1024), QString("1.0 KiB"));
        QCOMPARE(Settings::humanBytes(1536), QString("1.5 KiB"));
        QCOMPARE(Settings::humanBytes(1073741824), QString("1.0 GiB"));
    }

    void splitsLines()
    {
        QCOMPARE(Settings::splitLines("a\n\n  b  \r\nc"), QStringList({"a", "b", "c"}));
        QCOMPARE(Settings::splitLines(""), QStringList());
    }

    void buildsEverySector()
    {
        const auto sections = Settings::build(baseState());
        QCOMPARE(sections.size(), 10);

        const auto item = findItem(sections, "theme");
        QCOMPARE(item.value("type").toString(), QString("choice"));
        QCOMPARE(item.value("value").toString(), QString("Neon Hud"));
        QCOMPARE(item.value("options").toList().size(), 3);

        for (const auto &id : {"bar.position", "display.brightness", "input.layout",
                               "network.wifi", "sound.volume", "power.profile",
                               "system.language", "security.lock", "about.host"}) {
            QVERIFY2(!findItem(sections, id).isEmpty(), id);
        }

        QCOMPARE(findItem(sections, "display.brightness").value("type").toString(),
                 QString("slider"));
        QCOMPARE(findItem(sections, "power.suspend").value("confirm").toBool(), true);
        QCOMPARE(findItem(sections, "power.reboot").value("danger").toBool(), true);

        QCOMPARE(findItem(sections, "keyboard.open").value("type").toString(), QString("action"));
        QCOMPARE(findItem(sections, "keyboard.add").value("type").toString(), QString("action"));
        QCOMPARE(findItem(sections, "keyboard.reset").value("type").toString(), QString("action"));
        QCOMPARE(findItem(sections, "keyboard.reset").value("confirm").toBool(), true);
        QCOMPARE(findItem(sections, "keyboard.reset").value("danger").toBool(), true);

        const auto idleLock = findItem(sections, "power.idle.lock");
        QCOMPARE(idleLock.value("type").toString(), QString("choice"));
        QCOMPARE(idleLock.value("value").toInt(), 0);
        QCOMPARE(findItem(sections, "power.idle.action").value("value").toString(),
                 QString("nothing"));
        QCOMPARE(findItem(sections, "power.idle.timeout").value("value").toInt(), 900);
        QVERIFY(!findItem(sections, "power.hibernate").isEmpty());
    }

    void reflectsMachineState()
    {
        const auto sections = Settings::build(baseState());

        const auto battery = findItem(sections, "power.battery");
        QVERIFY(battery.value("display").toString().contains("42%"));
        QVERIFY(battery.value("display").toString().contains("Charging"));

        const auto update = findItem(sections, "system.updates");
        QVERIFY(update.value("display").toString().contains("9.9.9"));
        QCOMPARE(update.value("status").toString(), QString("warn"));

        const auto network = findItem(sections, "network.status");
        QVERIFY(network.value("display").toString().contains("AURORA-5G"));

        const auto fingerprint = findItem(sections, "security.fingerprint");
        QVERIFY(fingerprint.value("display").toString().contains("right-index-finger"));

        const auto browser = findItem(sections, "system.browser");
        QCOMPARE(browser.value("display").toString(), QString("Brave Origin"));

        const auto textSize = findItem(sections, "text.size");
        QCOMPARE(textSize.value("value").toInt(), 12);

        auto idleState = baseState();
        idleState.insert("idleScreensaverSeconds", 150);
        idleState.insert("idleLockSeconds", 300);
        idleState.insert("idleAction", "suspend");
        idleState.insert("idleSeconds", 900);
        idleState.insert("hibernateAvailable", true);
        const auto idleSections = Settings::build(idleState);
        QCOMPARE(findItem(idleSections, "power.idle.lock").value("value").toInt(), 300);
        QCOMPARE(findItem(idleSections, "power.idle.action").value("value").toString(),
                 QString("suspend"));
        QCOMPARE(findItem(idleSections, "power.idle.timeout").value("value").toInt(), 900);
        QVERIFY(findItem(idleSections, "power.hibernate").isEmpty());

        bool hibernateOffered = false;
        for (const auto &option : findItem(idleSections, "power.idle.action")
                                      .value("options").toList())
            if (option.toMap().value("value").toString() == "hibernate")
                hibernateOffered = true;
        QVERIFY(hibernateOffered);
    }

    void missingOptionalStateStillBuilds()
    {
        const auto sections = Settings::build({});
        QCOMPARE(sections.size(), 10);
        QCOMPARE(findItem(sections, "power.battery").value("display").toString(),
                 QString("No battery"));
        QCOMPARE(findItem(sections, "display.nightlight").value("type").toString(),
                 QString("info"));
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
        QCOMPARE(theme.brightForeground(), QColor("#eaf6ff"));
        QVERIFY(theme.softForeground().alphaF() > 0.85);
        QVERIFY(theme.faintForeground().alphaF() > 0.7);
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsPalette()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        writeFile(dir.path() + "/theme/colors.toml",
                  "accent = \"#112233\"\n"
                  "background = \"#05070f\"\n"
                  "dark_foreground = \"#445566\"\n"
                  "lighter_background = \"#0b1224\"\n"
                  "magenta = \"#ff2bd6\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.muted(), QColor("#445566"));
        QCOMPARE(theme.magenta(), QColor("#ff2bd6"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        writeFile(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner
                                                   | QFile::ExeOwner));
        writeFile(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        writeFile(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsLanguage()
    {
        QTemporaryDir dir;
        writeFile(dir.path() + "/language", "pt-BR\n");
        writeFile(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        writeFile(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        writeFile(dir.path() + "/language", "ru\n");
        writeFile(dir.path() + "/en.json",
                  R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        writeFile(dir.path() + "/ru.json",
                  R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    NexusTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "nexus_tests.moc"
