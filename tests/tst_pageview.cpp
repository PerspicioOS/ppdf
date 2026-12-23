// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app/document.h"
#include "ui/pageview.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>

static const QString kData = QStringLiteral(PPDF_TEST_DATA);

class TstPageView : public QObject
{
    Q_OBJECT

    struct Fixture
    {
        QQuickWindow window;
        Document doc{kData + QStringLiteral("/sample.pdf")};
        PageView *view = nullptr;
        Fixture()
        {
            window.resize(800, 600);
            window.show();
            doc.load();
            view = new PageView(window.contentItem());
            view->setDocument(&doc);
            view->setViewport(QRectF(0, 0, 800, 600));
            view->setSize(QSizeF(view->contentWidth(), view->contentHeight()));
        }
    };

private slots:
    void fitWidthAndLayout()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        // Ajustar à largura: a página ocupa a largura menos as margens
        QCOMPARE(f.doc.zoomMode(), QStringLiteral("width"));
        QVERIFY(qAbs(f.view->pageRect(0).width() - (800 - 32)) < 0.01);
        QVERIFY(f.view->contentHeight() > 12 * 1000);
        QTRY_VERIFY(f.view->visiblePageCount() >= 1);
        // Mudar o tamanho recalcula o zoom
        QSignalSpy layout(f.view, &PageView::layoutChanged);
        f.view->setViewport(QRectF(0, 0, 500, 600));
        QVERIFY(layout.count() > 0);
        QVERIFY(qAbs(f.view->pageRect(0).width() - (500 - 32)) < 0.01);
        // Ajustar à página: a página inteira cabe na altura
        f.doc.setZoomMode(QStringLiteral("page"));
        QVERIFY(f.view->pageRect(0).height() <= 600 - 32 + 0.01);
    }

    void currentPageFollowsScroll()
    {
        Fixture f;
        const qreal y = f.view->pageTop(7);
        f.view->setViewport(QRectF(0, y, 800, 600));
        QCOMPARE(f.doc.currentPage(), 7);
        f.view->setViewport(QRectF(0, f.view->contentHeight() - 600, 800, 600));
        QCOMPARE(f.doc.currentPage(), 11);          // fim do documento: a última
    }

    void anchorsSurviveZoomAndRotation()
    {
        Fixture f;
        const QPointF p = f.view->locationPosition(4, QPointF(100, 300));
        const QVariantMap a = f.view->anchorAt(p);
        QCOMPARE(a.value(QStringLiteral("page")).toInt(), 4);
        QVERIFY(QLineF(f.view->anchorPosition(a), p).length() < 0.01);
        f.doc.setZoom(2.0);
        const QPointF p2 = f.view->anchorPosition(a);
        QCOMPARE(f.view->anchorAt(p2).value(QStringLiteral("page")).toInt(), 4);
        QVERIFY(qAbs(f.view->anchorAt(p2).value(QStringLiteral("y")).toReal() - 300) < 0.01);
        f.doc.setRotation(1);
        const QRectF r = f.view->pageRect(0);
        QVERIFY(r.width() > r.height());
        QVERIFY(qAbs(f.view->anchorAt(f.view->anchorPosition(a)).value(QStringLiteral("x")).toReal() - 100) < 0.01);
    }

    void restoreInitialPage()
    {
        Fixture f;
        f.doc.setInitialPage(5);
        QCOMPARE(f.view->restoredPosition().y(), f.view->pageTop(5));
        // Estado salvo ao trocar de aba
        f.view->setViewport(QRectF(0, f.view->pageTop(9) + 40, 800, 600));
        f.view->saveViewState();
        QVERIFY(qAbs(f.view->restoredPosition().y() - (f.view->pageTop(9) + 40)) < 0.5);
    }

    void selectAllAndCopy()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        QSignalSpy copied(f.view, &PageView::copied);
        f.view->selectAll();
        QVERIFY(f.view->hasSelection());
        f.view->copySelection();
        QVERIFY(copied.wait(10000));
        const QString text = QGuiApplication::clipboard()->text();
        QVERIFY(text.contains(QStringLiteral("Capitulo 1")));
        QVERIFY(text.contains(QStringLiteral("Capitulo 12")));
        QVERIFY(text.contains(QStringLiteral("agulha")));
        QVERIFY(!text.contains(QLatin1Char('\r')));
        f.view->clearSelection();
        QVERIFY(!f.view->hasSelection());
    }

    void dragSelectsText()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        // Arrasta da margem esquerda, acima do título, até o fim da segunda linha da página 1
        const QPointF a = f.view->locationPosition(0, QPointF(20, 40));
        const QPointF b = f.view->locationPosition(0, QPointF(400, 90));
        QTest::mousePress(&f.window, Qt::LeftButton, {}, a.toPoint());
        QTest::mouseMove(&f.window, ((a + b) / 2).toPoint());
        QTest::mouseMove(&f.window, b.toPoint());
        QTest::mouseRelease(&f.window, Qt::LeftButton, {}, b.toPoint());
        QVERIFY(f.view->hasSelection());
        QSignalSpy copied(f.view, &PageView::copied);
        f.view->copySelection();
        QVERIFY(copied.wait(5000));
        const QString text = QGuiApplication::clipboard()->text();
        QVERIFY2(text.startsWith(QStringLiteral("Capitulo 1")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("perspicio01")), qPrintable(text));
        QVERIFY2(!text.contains(QStringLiteral("link interno")), qPrintable(text));
    }

    void linkClick()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        QSignalSpy nav(f.view, &PageView::navigateRequested);
        QSignalSpy ext(f.view, &PageView::externalLinkRequested);
        // "Ir para a pagina 5" (link interno) e "Site externo" (link externo) na página 1
        QTest::mouseClick(&f.window, Qt::LeftButton, {}, f.view->locationPosition(0, QPointF(100, 126)).toPoint());
        QCOMPARE(nav.count(), 1);
        QCOMPARE(nav.at(0).at(0).toInt(), 4);
        QTest::mouseClick(&f.window, Qt::LeftButton, {}, f.view->locationPosition(0, QPointF(100, 146)).toPoint());
        QCOMPARE(ext.count(), 1);
        QCOMPARE(ext.at(0).at(0).toString(), QStringLiteral("https://example.org"));
    }
};

QTEST_MAIN(TstPageView)
#include "tst_pageview.moc"
