// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app/application.h"
#include "app/document.h"

#include <QApplication>
#include <QPdfDocument>
#include <QPrinter>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

static const QString kData = QStringLiteral(PPDF_TEST_DATA);

// A impressão é testada imprimindo num arquivo PDF (o mesmo caminho do código que vai para a
// impressora; o diálogo do sistema e o CUPS ficam de fora).
class TstPrint : public QObject
{
    Q_OBJECT

private slots:
    void printToFile()
    {
        QTemporaryDir dir;
        const QString out = dir.filePath(QStringLiteral("impresso.pdf"));
        PpdfApp app;
        Document doc(kData + QStringLiteral("/sample.pdf"));
        doc.load();
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(out);
        printer.setPageSize(QPageSize(QPageSize::A4));
        QSignalSpy finished(&app, &PpdfApp::printFinished);
        QVERIFY(app.startPrint(&doc, &printer, {0, 2, 7}));
        QVERIFY(app.printing());
        QVERIFY(finished.wait(30000));
        QCOMPARE(finished.at(0).at(0).toBool(), true);
        QVERIFY(!app.printing());

        QPdfDocument result;
        QCOMPARE(result.load(out), QPdfDocument::Error::None);
        QCOMPARE(result.pageCount(), 3);
        // Folha em pé; a página deitada (8) foi girada para caber melhor
        const QSizeF sheet = result.pagePointSize(2);
        QVERIFY(sheet.height() > sheet.width());
        // Tem conteúdo de verdade (pixels escuros) na primeira folha
        const QImage img = result.render(0, QSize(595, 842));
        int dark = 0;
        for (int y = 0; y < img.height(); y += 2)
            for (int x = 0; x < img.width(); x += 2)
                dark += qAlpha(img.pixel(x, y)) > 0 && qGray(img.pixel(x, y)) < 100;
        QVERIFY(dark > 50);
    }

    void cancel()
    {
        QTemporaryDir dir;
        PpdfApp app;
        Document doc(kData + QStringLiteral("/sample.pdf"));
        doc.load();
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(dir.filePath(QStringLiteral("cancelado.pdf")));
        QSignalSpy finished(&app, &PpdfApp::printFinished);
        QList<int> all;
        for (int i = 0; i < 12; ++i)
            all << i;
        QVERIFY(app.startPrint(&doc, &printer, all));
        QVERIFY(!app.startPrint(&doc, &printer, all));      // uma impressão de cada vez
        app.cancelPrint();
        QVERIFY(finished.wait(30000));
        QCOMPARE(finished.at(0).at(0).toBool(), false);
        QVERIFY(!app.printing());
    }
};

QTEST_MAIN(TstPrint)
#include "tst_print.moc"
