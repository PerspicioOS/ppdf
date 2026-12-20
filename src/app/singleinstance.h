// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS (origem: Textus)
#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;
class QLocalSocket;

// Uma janela do PPDF por usuário: "ppdf arquivo.pdf" com o PPDF já aberto manda o arquivo
// para a janela existente (nova aba). A conversa é por um soquete local em $XDG_RUNTIME_DIR
// (só o próprio usuário tem acesso). Só caminhos de arquivo passam por ele; nada é executado.
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);
    ~SingleInstance() override;

    static QString socketPath();
    // page: página pedida na linha de comando (-1 = nenhuma)
    static bool sendToRunning(const QStringList &files, int page);
    bool listen();

signals:
    void filesRequested(const QStringList &files, int page);

private:
    void onConnection();
    QLocalServer *m_server = nullptr;
};
