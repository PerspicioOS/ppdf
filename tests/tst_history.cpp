// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/history.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TstHistory : public QObject
{
    Q_OBJECT

private slots:
    void recentAndLastPage()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("sub/history.json"));
        {
            History h(file);
            QCOMPARE(h.lastPage(QStringLiteral("/a.pdf")), -1);
            h.touch(QStringLiteral("/a.pdf"));
            h.touch(QStringLiteral("/b.pdf"));
            h.setPage(QStringLiteral("/a.pdf"), 41);
            QCOMPARE(h.recent(10).size(), 2);
            QCOMPARE(h.recent(10).first().path, QStringLiteral("/b.pdf"));
            h.touch(QStringLiteral("/a.pdf"));            // reaberto: volta ao topo, mantém a página
            QCOMPARE(h.recent(10).first().path, QStringLiteral("/a.pdf"));
            QCOMPARE(h.lastPage(QStringLiteral("/a.pdf")), 41);
        }   // grava ao sair
        QVERIFY(QFile::exists(file));
        QCOMPARE(QFile(file).permissions() & (QFileDevice::ReadOther | QFileDevice::ReadGroup), QFileDevice::Permissions());
        History h2(file);
        QCOMPARE(h2.lastPage(QStringLiteral("/a.pdf")), 41);
        QCOMPARE(h2.recent(1).first().path, QStringLiteral("/a.pdf"));
        h2.remove(QStringLiteral("/a.pdf"));
        QCOMPARE(h2.recent(10).size(), 1);
        h2.clear();
        QCOMPARE(h2.recent(10).size(), 0);
        History h3(file);
        QCOMPARE(h3.recent(10).size(), 0);
    }
    void limitAndGarbage()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("history.json"));
        {
            History h(file);
            for (int i = 0; i < History::kMaxEntries + 50; ++i)
                h.touch(QStringLiteral("/doc%1.pdf").arg(i));
            QCOMPARE(h.recent(1000).size(), History::kMaxEntries);
        }
        // Arquivo corrompido não derruba nada
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ isto não é json");
        f.close();
        History h(file);
        QCOMPARE(h.recent(10).size(), 0);
    }
};

QTEST_GUILESS_MAIN(TstHistory)
#include "tst_history.moc"
