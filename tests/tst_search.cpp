// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app/document.h"
#include "core/textservice.h"

#include <QElapsedTimer>
#include <QPainter>
#include <QPdfWriter>
#include <QTemporaryDir>
#include <QTest>

static const QString kData = QStringLiteral(PPDF_TEST_DATA);

class TstSearch : public QObject
{
    Q_OBJECT

    static void waitDone(SearchController *s)
    {
        QTRY_VERIFY_WITH_TIMEOUT(!s->busy(), 60000);
    }

private slots:
    void basic()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        SearchController *s = d.search();
        s->setQuery(QStringLiteral("agulha"), 0);
        QVERIFY(s->busy());
        waitDone(s);
        QCOMPARE(s->count(), 3);
        QCOMPARE(s->hits().at(0).page, 2);
        QCOMPARE(s->hits().at(1).page, 2);
        QCOMPARE(s->hits().at(2).page, 10);
        QCOMPARE(s->currentIndex(), 0);
        s->next(2);
        QCOMPARE(s->currentIndex(), 1);
        s->next(2);
        QCOMPARE(s->currentIndex(), 2);
        s->next(10);
        QCOMPARE(s->currentIndex(), 0);           // dá a volta
        s->previous(2);
        QCOMPARE(s->currentIndex(), 2);
        // Retângulo da ocorrência: dentro da página, perto do rodapé
        const QList<QRectF> rects = s->hitRects(0);
        QCOMPARE(rects.size(), 1);
        QVERIFY(rects.first().top() > 700 && rects.first().bottom() < 842);
        QCOMPARE(s->hitsOnPage(2), qMakePair(0, 1));
        QVERIFY(s->hitsOnPage(5).first > s->hitsOnPage(5).second);
    }

    void startsAtCurrentPageAndIgnoresCaseAndAccents()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        SearchController *s = d.search();
        s->setQuery(QStringLiteral("AGÚLHA"), 5);
        waitDone(s);
        QCOMPARE(s->count(), 3);
        // Começou pela página 6: a primeira encontrada (a atual) é a da página 11
        QCOMPARE(s->hits().at(s->currentIndex()).page, 10);
        s->setQuery(QStringLiteral("pálavra única"), 0);
        waitDone(s);
        QCOMPARE(s->count(), 12);
        s->setQuery(QStringLiteral("inexistente-xyz"), 0);
        waitDone(s);
        QCOMPARE(s->count(), 0);
        QCOMPARE(s->currentIndex(), -1);
        s->clear();
        QVERIFY(!s->busy());
        QCOMPARE(s->query(), QString());
    }

    void newSearchCancelsOld()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        SearchController *s = d.search();
        s->setQuery(QStringLiteral("lorem"), 0);
        s->setQuery(QStringLiteral("agulha"), 0);
        waitDone(s);
        QCOMPARE(s->count(), 3);
    }

    void largeDocument()
    {
        // Documento extenso gerado aqui: 1500 páginas, marcador só na última
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("extenso.pdf"));
        {
            QPdfWriter w(file);
            w.setPageSize(QPageSize(QPageSize::A4));
            w.setResolution(72);
            QPainter p(&w);
            QFont font(QStringLiteral("DejaVu Sans"));
            font.setPixelSize(11);
            p.setFont(font);
            for (int i = 0; i < 1500; ++i) {
                if (i > 0)
                    w.newPage();
                for (int line = 0; line < 40; ++line)
                    p.drawText(50, 60 + line * 16, QStringLiteral("Linha %1 da pagina %2 com texto comum para pesquisa").arg(line).arg(i + 1));
                if (i == 1499)
                    p.drawText(50, 760, QStringLiteral("marcadorfinal"));
            }
        }
        Document d(file);
        QElapsedTimer t;
        t.start();
        d.load();
        const qint64 openMs = t.elapsed();
        QCOMPARE(d.state(), QStringLiteral("ready"));
        QCOMPARE(d.pageCount(), 1500);
        SearchController *s = d.search();
        t.restart();
        s->setQuery(QStringLiteral("marcadorfinal"), 0);
        waitDone(s);
        const qint64 first = t.elapsed();
        QCOMPARE(s->count(), 1);
        QCOMPARE(s->hits().first().page, 1499);
        // Segunda pesquisa usa o texto já extraído
        t.restart();
        s->setQuery(QStringLiteral("pagina 750 com"), 0);
        waitDone(s);
        const qint64 second = t.elapsed();
        QCOMPARE(s->count(), 40);
        qInfo("Abrir 1500 páginas: %lld ms; pesquisa no documento todo: %lld ms (1ª), %lld ms (2ª, com cache)",
              openMs, first, second);
    }
};

QTEST_MAIN(TstSearch)
#include "tst_search.moc"
