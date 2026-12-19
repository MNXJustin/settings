// SPDX-License-Identifier: GPL-3.0-or-later
#include "hyprlanddisplay.h"

#include <KScreen/Config>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/Screen>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <cmath>

using KScreen::ConfigPtr;
using KScreen::ModePtr;
using KScreen::Output;
using KScreen::OutputPtr;

namespace
{
constexpr int hyprctlTimeoutMs = 3000;
const QString blockStart = QStringLiteral("# --- Screens set in Raye Settings: this block is rewritten when you change them ---");
const QString blockEnd = QStringLiteral("# --- end of the screens block ---");

QString hyprctl()
{
    const QString custom = qEnvironmentVariable("RAYE_HYPRCTL");
    return custom.isEmpty() ? QStringLiteral("hyprctl") : custom;
}

// "1920x1080@60.00Hz" -> size and rate
bool parseMode(const QString &text, QSize &size, double &hz)
{
    static const QRegularExpression re(QStringLiteral("^(\\d+)x(\\d+)@([0-9.]+)(?:Hz)?$"));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch())
        return false;
    size = QSize(m.captured(1).toInt(), m.captured(2).toInt());
    hz = m.captured(3).toDouble();
    return !size.isEmpty();
}

ModePtr makeMode(const QString &id, const QSize &size, double hz)
{
    auto mode = KScreen::ModePtr::create();
    mode->setId(id);
    mode->setSize(size);
    mode->setRefreshRate(float(hz));
    return mode;
}

int rotationOfTransform(int transform)
{
    switch (transform % 4) {
    case 1:
        return Output::Left;
    case 2:
        return Output::Inverted;
    case 3:
        return Output::Right;
    default:
        return Output::None;
    }
}

int transformOfRotation(int rotation)
{
    switch (rotation) {
    case Output::Left:
        return 1;
    case Output::Inverted:
        return 2;
    case Output::Right:
        return 3;
    default:
        return 0;
    }
}

QString userConfPath()
{
    const QString base = qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + QStringLiteral("/.config"));
    return base + QStringLiteral("/raye-hyprland/user.conf");
}

bool run(const QStringList &arguments, QByteArray *out)
{
    QProcess process;
    process.start(hyprctl(), arguments);
    if (!process.waitForFinished(hyprctlTimeoutMs) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return false;
    if (out)
        *out = process.readAllStandardOutput();
    return true;
}
} // namespace

namespace HyprlandDisplay
{
ConfigPtr configFromMonitors(const QByteArray &json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isArray() || document.array().isEmpty())
        return {};

    KScreen::OutputList outputs;
    for (const QJsonValue &value : document.array()) {
        const QJsonObject m = value.toObject();
        const QString name = m.value(QLatin1String("name")).toString();
        if (name.isEmpty())
            continue;
        const int id = m.value(QLatin1String("id")).toInt(outputs.size());
        auto output = KScreen::OutputPtr::create();
        output->setId(id);
        output->setName(name);
        output->setType(name.startsWith(QLatin1String("eDP")) || name.startsWith(QLatin1String("LVDS")) || name.startsWith(QLatin1String("DSI"))
                            ? Output::Panel
                            : Output::Unknown);
        output->setConnected(true);
        output->setEnabled(!m.value(QLatin1String("disabled")).toBool());
        output->setPos(QPoint(m.value(QLatin1String("x")).toInt(), m.value(QLatin1String("y")).toInt()));
        output->setScale(m.value(QLatin1String("scale")).toDouble(1.0));
        output->setRotation(Output::Rotation(rotationOfTransform(m.value(QLatin1String("transform")).toInt())));
        output->setSizeMm(QSize(m.value(QLatin1String("physicalWidth")).toInt(), m.value(QLatin1String("physicalHeight")).toInt()));

        KScreen::ModeList modes;
        QString preferred;
        const QJsonArray available = m.value(QLatin1String("availableModes")).toArray();
        for (const QJsonValue &entry : available) {
            QSize size;
            double hz = 0;
            const QString text = entry.toString();
            if (!parseMode(text, size, hz))
                continue;
            modes.insert(text, makeMode(text, size, hz));
            if (preferred.isEmpty())
                preferred = text;
        }
        // the mode in use: the listed one closest to what Hyprland reports
        const QSize current(m.value(QLatin1String("width")).toInt(), m.value(QLatin1String("height")).toInt());
        const double currentHz = m.value(QLatin1String("refreshRate")).toDouble();
        QString currentId;
        // within half a hertz: a mode Raye made is not the listed 60 Hz one
        double distance = 0.5;
        for (const ModePtr &mode : std::as_const(modes)) {
            const double d = std::abs(double(mode->refreshRate()) - currentHz);
            if (mode->size() == current && d < distance) {
                distance = d;
                currentId = mode->id();
            }
        }
        if (currentId.isEmpty() && !current.isEmpty()) {
            currentId = QStringLiteral("custom-%1x%2@%3").arg(current.width()).arg(current.height()).arg(currentHz, 0, 'f', 2);
            modes.insert(currentId, makeMode(currentId, current, currentHz));
        }
        output->setModes(modes);
        output->setCurrentModeId(currentId);
        output->setPreferredModes(preferred.isEmpty() ? QStringList() : QStringList{preferred});
        outputs.insert(id, output);
    }
    if (outputs.isEmpty())
        return {};

    auto config = KScreen::ConfigPtr::create();
    auto screen = KScreen::ScreenPtr::create();
    screen->setMaxSize(QSize(16384, 16384));
    config->setScreen(screen);
    config->setValid(true);
    config->setOutputs(outputs);
    // Hyprland has no main screen: the first one counts as it
    config->setOutputPriority(outputs.first(), 1);
    return config;
}

QString monitorRule(const OutputPtr &output)
{
    if (!output->isEnabled())
        return output->name() + QStringLiteral(",disable");
    const ModePtr mode = output->currentMode();
    QString size = QStringLiteral("preferred");
    if (mode) {
        const QString timings = mode->id().startsWith(QLatin1String("custom-")) ? modeline(mode->size(), double(mode->refreshRate())) : QString();
        size = !timings.isEmpty() ? QStringLiteral("modeline ") + timings
                                  : QStringLiteral("%1x%2@%3").arg(mode->size().width()).arg(mode->size().height()).arg(double(mode->refreshRate()), 0, 'f', 2);
    }
    QString rule = QStringLiteral("%1,%2,%3x%4,%5")
                       .arg(output->name(), size)
                       .arg(output->pos().x())
                       .arg(output->pos().y())
                       .arg(output->scale(), 0, 'g', 6);
    if (const int transform = transformOfRotation(output->rotation()))
        rule += QStringLiteral(",transform,%1").arg(transform);
    return rule;
}

QString modeline(const QSize &size, double hz)
{
    if (size.width() < 1 || size.height() < 1 || !(hz > 0.0) || hz > 1000.0)
        return {};
    // CVT 1.2, reduced blanking version 2: fixed 80 pixel horizontal blank
    // (8 front porch, 32 sync), 460 us of vertical blank at least, 8 sync
    // lines after a 1 line front porch, 6 back porch lines, 1 kHz clock steps
    constexpr double minVBlankUs = 460.0;
    constexpr int hBlank = 80, hFront = 8, hSync = 32;
    constexpr int vFrontMin = 1, vSync = 8, vBack = 6;
    const int h = size.width(), v = size.height();
    const double hPeriodUs = (1e6 / hz - minVBlankUs) / v;
    if (!(hPeriodUs > 0.0))
        return {};
    const int vBlank = std::max(int(std::floor(minVBlankUs / hPeriodUs)) + 1, vFrontMin + vSync + vBack);
    const int vTotal = v + vBlank;
    const int hTotal = h + hBlank;
    const double clockMHz = std::floor(hz * vTotal * hTotal / 1e3 + 1e-6) / 1e3;
    const int vSyncStart = v + vBlank - vSync - vBack;
    return QStringLiteral("%1 %2 %3 %4 %5 %6 %7 %8 %9 +hsync -vsync")
        .arg(clockMHz, 0, 'f', 3)
        .arg(h)
        .arg(h + hFront)
        .arg(h + hFront + hSync)
        .arg(hTotal)
        .arg(v)
        .arg(vSyncStart)
        .arg(vSyncStart + vSync)
        .arg(vTotal);
}

QString mergeScreenBlock(const QString &existing, const QStringList &rules)
{
    QString text = existing;
    const int start = text.indexOf(blockStart);
    if (start >= 0) {
        const int end = text.indexOf(blockEnd, start);
        const int stop = end >= 0 ? text.indexOf(QLatin1Char('\n'), end) : -1;
        text.remove(start, (stop >= 0 ? stop + 1 : text.size()) - start);
    }
    if (!text.isEmpty() && !text.endsWith(QLatin1Char('\n')))
        text += QLatin1Char('\n');
    text += blockStart + QLatin1Char('\n');
    for (const QString &rule : rules)
        text += QStringLiteral("monitor = ") + rule + QLatin1Char('\n');
    text += blockEnd + QLatin1Char('\n');
    return text;
}

ConfigPtr read()
{
    QByteArray out;
    if (!run({QStringLiteral("-j"), QStringLiteral("monitors"), QStringLiteral("all")}, &out))
        return {};
    return configFromMonitors(out);
}

bool apply(const ConfigPtr &config)
{
    if (!config)
        return false;
    QStringList rules;
    const auto outputs = config->outputs();
    for (const OutputPtr &output : outputs) {
        if (!output->isConnected())
            continue;
        const QString rule = monitorRule(output);
        QByteArray reply;
        if (!run({QStringLiteral("keyword"), QStringLiteral("monitor"), rule}, &reply) || !reply.trimmed().startsWith("ok"))
            return false;
        rules.append(rule);
    }

    const QString path = userConfPath();
    QFile file(path);
    QString existing;
    if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        existing = QString::fromUtf8(file.readAll());
    file.close();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    out.write(mergeScreenBlock(existing, rules).toUtf8());
    return out.commit();
}
} // namespace HyprlandDisplay
