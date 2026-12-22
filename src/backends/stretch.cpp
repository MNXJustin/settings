// SPDX-License-Identifier: GPL-3.0-or-later
#include "stretch.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>
#include <QStandardPaths>

namespace
{
bool usable(int width, int height)
{
    return width >= 320 && height >= 200 && width <= 16384 && height <= 16384;
}
}

StretchSettings::StretchSettings(QObject *parent)
    : QObject(parent)
{
    load();
}

QString StretchSettings::path()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/raye/stretch.conf");
}

bool StretchSettings::installed() const
{
    return !QStandardPaths::findExecutable(QStringLiteral("gamescope")).isEmpty();
}

void StretchSettings::load()
{
    QFile file(path());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        const QString key = line.left(eq), value = line.mid(eq + 1);
        if (key == QLatin1String("enabled")) {
            m_enabled = value == QLatin1String("true");
        } else if (key == QLatin1String("size")) {
            const QStringList wh = value.split(QLatin1Char('x'));
            bool okW = false, okH = false;
            const int w = wh.size() == 2 ? wh[0].toInt(&okW) : 0, h = wh.size() == 2 ? wh[1].toInt(&okH) : 0;
            if (okW && okH && usable(w, h)) {
                m_width = w;
                m_height = h;
            }
        } else if (key == QLatin1String("scaling") && (value == QLatin1String("stretch") || value == QLatin1String("fit"))) {
            m_scaling = value;
        } else if (key == QLatin1String("filter")
                   && (value == QLatin1String("smooth") || value == QLatin1String("sharp") || value == QLatin1String("fsr"))) {
            m_filter = value;
        }
    }
}

void StretchSettings::save()
{
    const QString file = path();
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning("raye-settings: cannot write %s", qPrintable(file));
        return;
    }
    out.write(QStringLiteral("enabled=%1\nsize=%2x%3\nscaling=%4\nfilter=%5\n")
                  .arg(m_enabled ? QStringLiteral("true") : QStringLiteral("false"))
                  .arg(m_width)
                  .arg(m_height)
                  .arg(m_scaling, m_filter)
                  .toUtf8());
    if (!out.commit())
        qWarning("raye-settings: cannot save %s", qPrintable(file));
}

void StretchSettings::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    save();
    Q_EMIT changed();
}

void StretchSettings::setScaling(const QString &scaling)
{
    if (scaling == m_scaling || (scaling != QLatin1String("stretch") && scaling != QLatin1String("fit")))
        return;
    m_scaling = scaling;
    save();
    Q_EMIT changed();
}

void StretchSettings::setFilter(const QString &filter)
{
    if (filter == m_filter || (filter != QLatin1String("smooth") && filter != QLatin1String("sharp") && filter != QLatin1String("fsr")))
        return;
    m_filter = filter;
    save();
    Q_EMIT changed();
}

bool StretchSettings::setSize(int width, int height)
{
    if (!usable(width, height))
        return false;
    if (width != m_width || height != m_height) {
        m_width = width;
        m_height = height;
        save();
        Q_EMIT changed();
    }
    return true;
}

void StretchSettings::copyLaunchOption() const
{
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(launchOption());
}
