// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/textgeometry.h"
#include "core/textsearch.h"

#include <QTest>

class TstText : public QObject
{
    Q_OBJECT

private slots:
    void foldKeepsLength()
    {
        const QString s = QStringLiteral("Página Ação ÇÃO Ünico “aspas” – travessão naïve");
        const QString f = TextSearch::fold(s);
        QCOMPARE(f.size(), s.size());
        QCOMPARE(f, QStringLiteral("pagina acao cao unico \"aspas\" - travessao naive"));
    }
    void findAll()
    {
        const QString text = TextSearch::fold(QStringLiteral("A Página 1 e a PAGINA 2; paginação"));
        const QVector<int> hits = TextSearch::findAll(text, TextSearch::fold(QStringLiteral("página")));
        QCOMPARE(hits, QVector<int>({2, 15, 25}));
        QVERIFY(TextSearch::findAll(text, QString()).isEmpty());
        // Sem sobreposição
        QCOMPARE(TextSearch::findAll(QStringLiteral("aaaa"), QStringLiteral("aa")), QVector<int>({0, 2}));
    }
    void snap()
    {
        const QList<QRectF> lines{QRectF(60, 50, 200, 12), QRectF(60, 70, 300, 12), QRectF(60, 90, 100, 12)};
        // Na margem esquerda, na altura da segunda linha: início da segunda linha
        QPointF p = TextGeometry::snap(lines, QPointF(5, 75));
        QCOMPARE(p.y(), 76.0);
        QVERIFY(p.x() > 60 && p.x() < 61);
        // Muito abaixo do texto: fim da última linha (x limitado)
        p = TextGeometry::snap(lines, QPointF(500, 700));
        QCOMPARE(p.y(), 96.0);
        QVERIFY(p.x() < 160 && p.x() > 159);
        // Dentro de uma linha: o próprio ponto (y no meio da linha)
        p = TextGeometry::snap(lines, QPointF(100, 52));
        QCOMPARE(p, QPointF(100, 56));
        QCOMPARE(TextGeometry::snap({}, QPointF(3, 4)), QPointF(3, 4));
        // Linhas verticais (página girada): centro na largura, posição ao longo da linha
        const QList<QRectF> vertical{QRectF(700, 60, 12, 400), QRectF(680, 60, 12, 300)};
        p = TextGeometry::snap(vertical, QPointF(650, 120));
        QCOMPARE(p, QPointF(686, 120));
        p = TextGeometry::snap(vertical, QPointF(705, 900));
        QCOMPARE(p.x(), 706.0);
        QVERIFY(p.y() < 460 && p.y() > 459);
    }
};

QTEST_GUILESS_MAIN(TstText)
#include "tst_text.moc"
