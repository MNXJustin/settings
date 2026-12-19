// SPDX-License-Identifier: GPL-3.0-or-later
// Gaming > Stretched resolution: the file raye-stretch reads
// (~/.config/raye/stretch.conf), what it refuses, and the launch option.
#include "stretch.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class TestStretch : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString confText() const
    {
        QFile f(m_dir.filePath(QStringLiteral("raye/stretch.conf")));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.path().toUtf8());
    }

    void init() { QFile::remove(m_dir.filePath(QStringLiteral("raye/stretch.conf"))); }

    void defaults()
    {
        StretchSettings s;
        QVERIFY(!s.enabled());
        QCOMPARE(s.width(), 1280);
        QCOMPARE(s.height(), 960);
        QCOMPARE(s.scaling(), QStringLiteral("stretch"));
        QCOMPARE(s.filter(), QStringLiteral("smooth"));
        QCOMPARE(s.launchOption(), QStringLiteral("raye-stretch %command%"));
        QVERIFY(confText().isEmpty());
    }

    void writesWhatRayeStretchReads()
    {
        StretchSettings s;
        QSignalSpy spy(&s, &StretchSettings::changed);
        s.setEnabled(true);
        QVERIFY(s.setSize(1440, 1080));
        s.setFilter(QStringLiteral("sharp"));
        s.setScaling(QStringLiteral("fit"));
        QVERIFY(spy.count() >= 4);
        QCOMPARE(confText(), QStringLiteral("enabled=true\nsize=1440x1080\nscaling=fit\nfilter=sharp\n"));

        StretchSettings again;
        QVERIFY(again.enabled());
        QCOMPARE(again.width(), 1440);
        QCOMPARE(again.height(), 1080);
        QCOMPARE(again.scaling(), QStringLiteral("fit"));
        QCOMPARE(again.filter(), QStringLiteral("sharp"));
    }

    void refusesWhatCannotBeUsed()
    {
        StretchSettings s;
        QVERIFY(!s.setSize(100, 100));
        QVERIFY(!s.setSize(20000, 1080));
        QCOMPARE(s.width(), 1280);
        s.setFilter(QStringLiteral("blur"));
        QCOMPARE(s.filter(), QStringLiteral("smooth"));
        s.setScaling(QStringLiteral("zoom"));
        QCOMPARE(s.scaling(), QStringLiteral("stretch"));
    }

    void readsAHandWrittenFile()
    {
        QDir().mkpath(m_dir.filePath(QStringLiteral("raye")));
        QFile f(m_dir.filePath(QStringLiteral("raye/stretch.conf")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("# mine\nsize=abc\nfilter=fsr\nenabled=true\n");
        f.close();
        StretchSettings s;
        QVERIFY(s.enabled());
        QCOMPARE(s.width(), 1280);
        QCOMPARE(s.filter(), QStringLiteral("fsr"));
    }
};

QTEST_MAIN(TestStretch)
#include "test_stretch.moc"
