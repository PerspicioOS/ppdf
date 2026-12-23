// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/renderservice.h"

#include <QElapsedTimer>
#include <QPdfDocument>
#include <QSignalSpy>
#include <QTest>

class TstRender : public QObject
{
    Q_OBJECT

    static DocHandlePtr open(QPdfDocument &pdf)
    {
        pdf.load(QStringLiteral(PPDF_TEST_DATA "/sample.pdf"));
        auto h = std::make_shared<DocHandle>();
        h->doc = &pdf;
        h->id = DocHandle::nextId();
        h->pageCount = pdf.pageCount();
        return h;
    }

private slots:
    void renderInBackground()
    {
        RenderService svc;
        QPdfDocument pdf;
        DocHandlePtr h = open(pdf);
        RenderKey key{h->id, 0, 0, QSize(595, 842), false};
        QSignalSpy spy(&svc, &RenderService::rendered);
        svc.submit(this, {RenderService::Request{h, key, 0}});
        QVERIFY(spy.wait(5000));
        QVERIFY(svc.contains(key));
        const QImage img = svc.cached(key);
        QCOMPARE(img.size(), QSize(595, 842));
        QVERIFY(!img.hasAlphaChannel());                      // página opaca
        QCOMPARE(QColor(img.pixel(2, 2)), QColor(Qt::white));  // fundo branco
        // Tem texto (pixels escuros) no alto da página
        int dark = 0;
        for (int y = 40; y < 120; ++y)
            for (int x = 40; x < 300; ++x)
                dark += qGray(img.pixel(x, y)) < 100;
        QVERIFY(dark > 100);
        QCOMPARE(svc.anyCached(h->id, 0, 0).size(), img.size());
        svc.dropDocument(h->id);
        QVERIFY(!svc.contains(key));
    }

    void rotatedRenderSize()
    {
        QPdfDocument pdf;
        DocHandlePtr h = open(pdf);
        for (int rot = 0; rot < 4; ++rot) {
            const QSize size = rot % 2 ? QSize(842, 595) : QSize(595, 842);
            const QImage img = RenderService::renderNow(&pdf, RenderKey{h->id, 2, rot, size, false});
            QCOMPARE(img.size(), size);
            // O texto começa no alto à esquerda da página; girada 180°, embaixo à direita
            int topLeft = 0, bottomRight = 0;
            for (int y = 0; y < 150; ++y)
                for (int x = 0; x < 150; ++x) {
                    topLeft += qGray(img.pixel(x, y)) < 100;
                    bottomRight += qGray(img.pixel(img.width() - 1 - x, img.height() - 1 - y)) < 100;
                }
            if (rot == 0)
                QVERIFY(topLeft > bottomRight);
            if (rot == 2)
                QVERIFY(bottomRight > topLeft);
        }
    }

    void staleRequestsAreDropped()
    {
        RenderService svc;
        QPdfDocument pdf;
        DocHandlePtr h = open(pdf);
        QList<RenderService::Request> many;
        for (int p = 0; p < 12; ++p)
            many << RenderService::Request{h, RenderKey{h->id, p, 0, QSize(1190, 1684), false}, 0};
        svc.submit(this, many);
        // A vista mudou: agora só a página 11 interessa
        RenderKey last{h->id, 11, 0, QSize(300, 424), false};
        svc.submit(this, {RenderService::Request{h, last, 0}});
        QSignalSpy spy(&svc, &RenderService::rendered);
        QTRY_VERIFY_WITH_TIMEOUT(svc.contains(last), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(svc.pendingCount(), 0, 5000);
        // No máximo uma das antigas (a que já estava em andamento) foi renderizada
        QVERIFY2(spy.count() <= 2, qPrintable(QString::number(spy.count())));
    }

    void cacheBudget()
    {
        // 4 MB de orçamento: páginas de ~2,7 MB não se acumulam
        RenderService svc(4ll << 20, 1ll << 20);
        QPdfDocument pdf;
        DocHandlePtr h = open(pdf);
        for (int p = 0; p < 6; ++p) {
            RenderKey k{h->id, p, 0, QSize(700, 990), false};
            svc.submit(this, {RenderService::Request{h, k, 0}});
            QTRY_VERIFY_WITH_TIMEOUT(svc.contains(k), 5000);
        }
        QVERIFY(svc.pageCacheBytes() <= (4ll << 20));
    }

    void closedDocumentIsSafe()
    {
        RenderService svc;
        auto *pdf = new QPdfDocument;
        DocHandlePtr h = open(*pdf);
        QList<RenderService::Request> many;
        for (int p = 0; p < 12; ++p)
            many << RenderService::Request{h, RenderKey{h->id, p, 0, QSize(1600, 2260), false}, 0};
        svc.submit(this, many);
        QTest::qWait(5);
        {
            // Fechar a aba no meio do trabalho
            QMutexLocker lock(&h->mutex);
            h->alive = false;
            h->doc = nullptr;
        }
        delete pdf;
        QTRY_COMPARE_WITH_TIMEOUT(svc.pendingCount(), 0, 5000);
    }

    void timing()
    {
        QPdfDocument pdf;
        pdf.load(QStringLiteral(PPDF_TEST_DATA "/sample.pdf"));
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < 10; ++i)
            RenderService::renderNow(&pdf, RenderKey{1, i, 0, QSize(1100, 1556), false});
        qInfo("Página de texto a 1100x1556 px: %.1f ms em média", t.elapsed() / 10.0);
    }
};

QTEST_MAIN(TstRender)
#include "tst_render.moc"
