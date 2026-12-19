// SPDX-License-Identifier: GPL-3.0-or-later
// Gaming > Stretched resolution: the choices raye-stretch reads
// (~/.config/raye/stretch.conf). A game started with the Steam launch
// option "raye-stretch %command%" runs inside gamescope at this
// resolution, scaled to the screen smooth, as sharp pixels or with FSR,
// the mouse pointer scaled with it.
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class StretchSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // gamescope is on this PC
    Q_PROPERTY(bool installed READ installed CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(int width READ width NOTIFY changed)
    Q_PROPERTY(int height READ height NOTIFY changed)
    // "stretch" fills the screen, "fit" keeps the shape with black bars
    Q_PROPERTY(QString scaling READ scaling WRITE setScaling NOTIFY changed)
    // "smooth", "sharp" (pixels) or "fsr"
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY changed)
    Q_PROPERTY(QString launchOption READ launchOption CONSTANT)

public:
    explicit StretchSettings(QObject *parent = nullptr);

    bool installed() const;
    bool enabled() const { return m_enabled; }
    int width() const { return m_width; }
    int height() const { return m_height; }
    QString scaling() const { return m_scaling; }
    QString filter() const { return m_filter; }
    QString launchOption() const { return QStringLiteral("raye-stretch %command%"); }

    void setEnabled(bool on);
    void setScaling(const QString &scaling);
    void setFilter(const QString &filter);
    // false, and nothing changes, outside 320 x 200 .. 16384 x 16384
    Q_INVOKABLE bool setSize(int width, int height);
    Q_INVOKABLE void copyLaunchOption() const;

Q_SIGNALS:
    void changed();

private:
    static QString path();
    void load();
    void save();

    bool m_enabled = false;
    int m_width = 1280;
    int m_height = 960;
    QString m_scaling = QStringLiteral("stretch");
    QString m_filter = QStringLiteral("smooth");
};
