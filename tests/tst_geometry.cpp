// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/documentlayout.h"
#include "core/pagegeometry.h"

#include <QElapsedTimer>
#include <QTest>

class TstGeometry : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip_data()
    {
        QTest::addColumn<int>("rotation");
        for (int r = 0; r < 4; ++r)
            QTest::newRow(qPrintable(QString::number(r * 90))) << r;
    }
    void roundTrip()
    {
        QFETCH(int, rotation);
        const QSizeF page(595, 842);
        const qreal scale = 1.7;
        for (const QPointF p : {QPointF(0, 0), QPointF(100, 200), QPointF(595, 842), QPointF(10.5, 800.25)}) {
            const QPointF v = PageGeometry::pageToView(p, page, rotation, scale);
            const QPointF back = PageGeometry::viewToPage(v, page, rotation, scale);
            QVERIFY2(QLineF(p, back).length() < 1e-9, qPrintable(QStringLiteral("%1,%2").arg(back.x()).arg(back.y())));
            // O ponto fica dentro da página girada
            const QSizeF shown = PageGeometry::rotatedSize(page, rotation) * scale;
            QVERIFY(v.x() >= -1e-9 && v.x() <= shown.width() + 1e-9);
            QVERIFY(v.y() >= -1e-9 && v.y() <= shown.height() + 1e-9);
        }
    }
    void rotationCorners()
    {
        // 90° no sentido horário: o canto superior esquerdo da página vai para o superior direito
        const QSizeF page(100, 200);
        QCOMPARE(PageGeometry::pageToView(QPointF(0, 0), page, 1, 1), QPointF(200, 0));
        QCOMPARE(PageGeometry::pageToView(QPointF(0, 0), page, 2, 1), QPointF(100, 200));
        QCOMPARE(PageGeometry::pageToView(QPointF(0, 0), page, 3, 1), QPointF(0, 100));
        QCOMPARE(PageGeometry::normalizedRotation(-1), 3);
        QCOMPARE(PageGeometry::normalizedRotation(5), 1);
    }

    void layoutBasics()
    {
        DocumentLayout l;
        l.setPageSizes({QSizeF(595, 842), QSizeF(842, 595), QSizeF(595, 842)});
        l.setParameters(1.0, 0, 1000, 12, 16);
        QCOMPARE(l.count(), 3);
        QCOMPARE(l.pageRect(0).top(), 16.0);
        QCOMPARE(l.pageRect(1).top(), 16.0 + 842 + 12);
        QCOMPARE(l.contentHeight(), 16.0 + 842 + 12 + 595 + 12 + 842 + 16);
        // Páginas que cabem: centralizadas na largura da tela
        QCOMPARE(l.pageRect(0).center().x(), 500.0);
        // Tela estreita: a página larga encosta na margem e a área de rolagem cresce
        l.setParameters(1.0, 0, 700, 12, 16);
        QCOMPARE(l.pageRect(1).left(), 16.0);
        QCOMPARE(l.contentWidth(), 842.0 + 32);
        QCOMPARE(l.pageRect(0).center().x(), 350.0);
        // Rotação troca largura e altura
        l.setParameters(1.0, 1, 1000, 12, 16);
        QCOMPARE(l.pageRect(0).size(), QSizeF(842, 595));
    }

    void pageLookup()
    {
        DocumentLayout l;
        l.setPageSizes(QVector<QSizeF>(5000, QSizeF(600, 800)));
        l.setParameters(1.0, 0, 800, 10, 20);
        QCOMPARE(l.pageAtY(0), 0);
        QCOMPARE(l.pageAtY(20 + 800 + 4), 0);       // metade de cima do espaço: ainda a anterior
        QCOMPARE(l.pageAtY(20 + 800 + 6), 1);
        QCOMPARE(l.pageAtY(l.pageRect(3456).center().y()), 3456);
        QCOMPARE(l.pageAtY(1e12), 4999);
        const auto r = l.pagesInRange(l.pageRect(100).top() + 10, l.pageRect(101).top() + 10);
        QCOMPARE(r.first, 100);
        QCOMPARE(r.second, 101);
        const auto gap = l.pagesInRange(l.pageRect(10).bottom() + 1, l.pageRect(10).bottom() + 2);
        QVERIFY(gap.first <= gap.second);
        // Consulta rápida mesmo com milhares de páginas
        QElapsedTimer t;
        t.start();
        int sum = 0;
        for (int i = 0; i < 100000; ++i)
            sum += l.pageAtY(i * 37.0);
        QVERIFY(sum > 0);
        QVERIFY2(t.elapsed() < 500, qPrintable(QString::number(t.elapsed())));
    }

    void fitZoom()
    {
        DocumentLayout l;
        // Um documento A4 com uma página enorme no meio: o ajuste segue o tamanho típico
        QVector<QSizeF> sizes(20, QSizeF(595, 842));
        sizes[7] = QSizeF(3000, 3000);
        l.setPageSizes(sizes);
        QCOMPARE(l.typicalPageSize(), QSizeF(595, 842));
        const qreal zw = l.fitWidthZoom(1000, 0, 16);
        QVERIFY(qAbs(zw * 595 * PageGeometry::kPointsToPixels - (1000 - 32)) < 1e-6);
        const qreal zp = l.fitPageZoom(1000, 600, 0, 16);
        QVERIFY(qAbs(zp * 842 * PageGeometry::kPointsToPixels - (600 - 32)) < 1e-6);
        // Girado: a largura típica vira 842
        QVERIFY(l.fitWidthZoom(1000, 1, 16) < zw);
    }
};

QTEST_GUILESS_MAIN(TstGeometry)
#include "tst_geometry.moc"
