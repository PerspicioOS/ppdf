// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>

#include "document.h"

class QPrinter;

// Serviços do aplicativo para o QML: caminhos, links externos (com regras de segurança),
// área de transferência, impressão e a janela principal.
class PpdfApp : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool printing READ printing NOTIFY printingChanged)
    Q_PROPERTY(int printDone READ printDone NOTIFY printProgress)
    Q_PROPERTY(int printTotal READ printTotal NOTIFY printProgress)

public:
    explicit PpdfApp(QObject *parent = nullptr);
    ~PpdfApp() override;
    static PpdfApp *instance();
    static PpdfApp *create(QQmlEngine *, QJSEngine *);

    QString version() const;

    Q_INVOKABLE QString urlToPath(const QUrl &url) const;
    Q_INVOKABLE QUrl pathToUrl(const QString &path) const;
    Q_INVOKABLE QUrl folderUrl(const QString &filePath) const;
    Q_INVOKABLE QUrl documentsUrl() const;
    Q_INVOKABLE QString displayPath(const QString &path) const;
    Q_INVOKABLE bool fileExists(const QString &path) const;
    Q_INVOKABLE void openFolder(const QString &filePath) const;

    // Links do documento: só http, https e mailto são abertos (sempre depois de confirmar
    // na interface). Outros esquemas (file:, javascript:, programas) são recusados.
    Q_INVOKABLE bool isAllowedLink(const QString &url) const;
    Q_INVOKABLE bool openExternalLink(const QString &url) const;
    Q_INVOKABLE void copyText(const QString &text) const;

    // Impressão: abre o diálogo do sistema e imprime em etapas (a janela continua respondendo)
    Q_INVOKABLE bool print(Document *doc);
    Q_INVOKABLE void cancelPrint();
    bool printing() const { return m_printer != nullptr; }
    int printDone() const { return m_printDone; }
    int printTotal() const { return int(m_printPages.size()); }
    // Usado pelos testes: imprime sem diálogo numa impressora já configurada (ex.: arquivo PDF)
    bool startPrint(Document *doc, QPrinter *printer, const QList<int> &pages);

    void setMainWindow(QQuickWindow *w) { m_window = w; }
    void raiseMainWindow();

signals:
    void printingChanged();
    void printProgress();
    void printFinished(bool ok, const QString &message);
    void notify(const QString &message);

private:
    void printNextPage();
    void finishPrint(bool ok, const QString &message);

    QPointer<QQuickWindow> m_window;
    QPointer<Document> m_printDoc;
    QPrinter *m_printer = nullptr;
    bool m_ownsPrinter = false;
    class QPainter *m_painter = nullptr;
    QList<int> m_printPages;
    int m_printDone = 0;
    bool m_printCanceled = false;
};
