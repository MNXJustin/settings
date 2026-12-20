// SPDX-License-Identifier: GPL-3.0-or-later
// System › Display on Hyprland: the screens read from hyprctl's JSON, the
// rule written back for each, and the block kept in user.conf.
#include "display.h"
#include "hyprlanddisplay.h"

#include <KScreen/Config>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using KScreen::Output;

namespace
{
const char *twoMonitors = R"([
 {"id":0,"name":"eDP-1","description":"BOE 0x0BCA","make":"BOE","model":"0x0BCA","width":1920,"height":1080,
  "physicalWidth":344,"physicalHeight":194,"refreshRate":60.00200,"x":0,"y":0,"scale":1.25,"transform":0,"disabled":false,
  "availableModes":["1920x1080@60.00Hz","1920x1080@48.00Hz","1280x720@60.00Hz"]},
 {"id":1,"name":"HDMI-A-1","description":"Dell U2723QE","make":"Dell","model":"U2723QE","width":2560,"height":1440,
  "physicalWidth":597,"physicalHeight":336,"refreshRate":143.99899,"x":1536,"y":0,"scale":1.0,"transform":1,"disabled":false,
  "availableModes":["2560x1440@144.00Hz","2560x1440@60.00Hz","1920x1080@60.00Hz"]}
])";
}

class TestHyprlandDisplay : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsMonitors()
    {
        const KScreen::ConfigPtr config = HyprlandDisplay::configFromMonitors(twoMonitors);
        QVERIFY(config);
        QVERIFY(config->isValid());
        QCOMPARE(config->outputs().size(), 2);
        const KScreen::OutputPtr panel = config->output(0);
        QVERIFY(panel);
        QCOMPARE(panel->name(), QStringLiteral("eDP-1"));
        QCOMPARE(panel->type(), Output::Panel);
        QVERIFY(panel->isConnected() && panel->isEnabled());
        QCOMPARE(panel->currentMode()->size(), QSize(1920, 1080));
        QCOMPARE(panel->modes().size(), 3);
        QCOMPARE(panel->scale(), 1.25);
        QCOMPARE(panel->pos(), QPoint(0, 0));
        const KScreen::OutputPtr hdmi = config->output(1);
        QCOMPARE(hdmi->pos(), QPoint(1536, 0));
        QCOMPARE(DisplayLogic::degreesOf(hdmi->rotation()), 90);
        QCOMPARE(hdmi->currentMode()->size(), QSize(2560, 1440));
        QCOMPARE(config->primaryOutput(), panel);
    }

    void pageUsesIt()
    {
        DisplayConfig display(HyprlandDisplay::configFromMonitors(twoMonitors), [](const KScreen::ConfigPtr &) { return true; });
        QVERIFY(display.ready());
        QCOMPARE(display.outputs().size(), 2);
        QCOMPARE(display.scale(), 125);
        QVERIFY(display.resolutions().size() >= 2);
        QVERIFY(display.refreshRates().size() >= 2);
    }

    void refusesGarbage()
    {
        QVERIFY(!HyprlandDisplay::configFromMonitors("not json"));
        QVERIFY(!HyprlandDisplay::configFromMonitors("{}"));
        QVERIFY(!HyprlandDisplay::configFromMonitors("[]"));
    }

    void rules()
    {
        const KScreen::ConfigPtr config = HyprlandDisplay::configFromMonitors(twoMonitors);
        QCOMPARE(HyprlandDisplay::monitorRule(config->output(0)), QStringLiteral("eDP-1,1920x1080@60.00,0x0,1.25"));
        QCOMPARE(HyprlandDisplay::monitorRule(config->output(1)), QStringLiteral("HDMI-A-1,2560x1440@144.00,1536x0,1,transform,1"));
        config->output(1)->setEnabled(false);
        QCOMPARE(HyprlandDisplay::monitorRule(config->output(1)), QStringLiteral("HDMI-A-1,disable"));
    }

    void modelines()
    {
        // VESA CVT reduced blanking v2: 1920 x 1080 at 60 Hz is 133.32 MHz, 2000 x 1111
        QCOMPARE(HyprlandDisplay::modeline(QSize(1920, 1080), 60.0), QStringLiteral("133.320 1920 1928 1960 2000 1080 1097 1105 1111 +hsync -vsync"));
        QCOMPARE(HyprlandDisplay::modeline(QSize(1920, 1080), 520.0), QStringLiteral("1476.800 1920 1928 1960 2000 1080 1406 1414 1420 +hsync -vsync"));
        QVERIFY(HyprlandDisplay::modeline(QSize(1280, 960), 240.0).startsWith(QStringLiteral("3")));
        QVERIFY(HyprlandDisplay::modeline(QSize(0, 1080), 60.0).isEmpty());
        QVERIFY(HyprlandDisplay::modeline(QSize(1920, 1080), 0.0).isEmpty());
    }

    void customModeRule()
    {
        const KScreen::ConfigPtr config = HyprlandDisplay::configFromMonitors(twoMonitors);
        DisplayConfig display(config, [](const KScreen::ConfigPtr &) { return true; });
        display.setSelected(1);
        // 360 Hz is not in the screen's list: Hyprland gets the timings
        QVERIFY(display.addCustomMode(1920, 1080, 360.0));
        const QString rule = HyprlandDisplay::monitorRule(config->output(1));
        QVERIFY2(rule.startsWith(QStringLiteral("HDMI-A-1,modeline ") + HyprlandDisplay::modeline(QSize(1920, 1080), 360.0) + QLatin1Char(',')), qPrintable(rule));
        QVERIFY(rule.endsWith(QStringLiteral(",1,transform,1")));
        // a listed mode still goes by its name
        display.keepChanges();
        QVERIFY(display.addCustomMode(1920, 1080, 60.0));
        QVERIFY(HyprlandDisplay::monitorRule(config->output(1)).startsWith(QStringLiteral("HDMI-A-1,1920x1080@60.00,")));
        QCOMPARE(HyprlandDisplay::monitorRule(config->output(0)), QStringLiteral("eDP-1,1920x1080@60.00,0x0,1.25"));
    }

    void unlistedCurrentModeStaysCustom()
    {
        // Hyprland runs a mode Raye made: it is not in availableModes
        QByteArray json(twoMonitors);
        json.replace("\"refreshRate\":143.99899", "\"refreshRate\":360.0");
        json.replace("\"width\":2560,\"height\":1440", "\"width\":1920,\"height\":1080");
        const KScreen::ConfigPtr config = HyprlandDisplay::configFromMonitors(json);
        QVERIFY(HyprlandDisplay::monitorRule(config->output(1)).startsWith(QStringLiteral("HDMI-A-1,modeline ")));
    }

    void appliesAndSaves()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile script(dir.filePath(QStringLiteral("hyprctl")));
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write(QStringLiteral("#!/bin/sh\necho \"$@\" >> %1/calls\necho ok\n").arg(dir.path()).toUtf8());
        script.close();
        script.setPermissions(script.permissions() | QFileDevice::ExeUser);
        qputenv("RAYE_HYPRCTL", script.fileName().toUtf8());
        qputenv("XDG_CONFIG_HOME", dir.filePath(QStringLiteral("cfg")).toUtf8());

        const KScreen::ConfigPtr config = HyprlandDisplay::configFromMonitors(twoMonitors);
        config->output(0)->setScale(1.5);
        QVERIFY(HyprlandDisplay::apply(config));

        QFile calls(dir.filePath(QStringLiteral("calls")));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(calls.readAll());
        QVERIFY(text.contains(QStringLiteral("keyword monitor eDP-1,1920x1080@60.00,0x0,1.5")));
        QVERIFY(text.contains(QStringLiteral("keyword monitor HDMI-A-1,2560x1440@144.00,1536x0,1,transform,1")));
        QFile saved(dir.filePath(QStringLiteral("cfg/raye-hyprland/user.conf")));
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(saved.readAll()).contains(QStringLiteral("monitor = eDP-1,1920x1080@60.00,0x0,1.5")));
    }

    void blockKeepsOwnLines()
    {
        const QStringList rules{QStringLiteral("eDP-1,1920x1080@60.00,0x0,1")};
        const QString first = HyprlandDisplay::mergeScreenBlock(QStringLiteral("bind = SUPER, T, exec, foot\n"), rules);
        QVERIFY(first.startsWith(QStringLiteral("bind = SUPER, T, exec, foot\n")));
        QVERIFY(first.contains(QStringLiteral("monitor = eDP-1,1920x1080@60.00,0x0,1\n")));
        const QString second = HyprlandDisplay::mergeScreenBlock(first, {QStringLiteral("eDP-1,1280x720@60.00,0x0,1")});
        QCOMPARE(second.count(QStringLiteral("monitor = ")), 1);
        QVERIFY(second.contains(QStringLiteral("1280x720")));
        QVERIFY(!second.contains(QStringLiteral("1920x1080")));
        QVERIFY(second.contains(QStringLiteral("bind = SUPER, T, exec, foot\n")));
    }
};

QTEST_MAIN(TestHyprlandDisplay)
#include "test_hyprlanddisplay.moc"
