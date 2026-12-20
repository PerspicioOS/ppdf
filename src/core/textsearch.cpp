// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "textsearch.h"

namespace TextSearch {

static QChar foldChar(QChar c)
{
    if (c.unicode() < 0x80)
        return c.toLower();
    // Remove acentos: primeira parte da decomposição canônica (á -> a, ç -> c)
    if (c.decompositionTag() == QChar::Canonical) {
        const QString d = c.decomposition();
        if (!d.isEmpty())
            c = d.at(0);
    }
    c = c.toLower();
    switch (c.unicode()) {
    case 0x00A0: return QLatin1Char(' ');         // espaço não separável
    case 0x2019: case 0x2018: return QLatin1Char('\'');
    case 0x201C: case 0x201D: return QLatin1Char('"');
    case 0x2010: case 0x2011: case 0x2013: case 0x2212: return QLatin1Char('-');
    default: return c;
    }
}

QString fold(const QString &text)
{
    QString out(text.size(), Qt::Uninitialized);
    const QChar *src = text.constData();
    QChar *dst = out.data();
    for (qsizetype i = 0; i < text.size(); ++i)
        dst[i] = foldChar(src[i]);
    return out;
}

QVector<int> findAll(const QString &text, const QString &query)
{
    QVector<int> hits;
    if (query.isEmpty())
        return hits;
    qsizetype from = 0;
    for (;;) {
        const qsizetype i = text.indexOf(query, from);
        if (i < 0)
            break;
        hits << int(i);
        from = i + query.size();
    }
    return hits;
}

}   // namespace TextSearch
