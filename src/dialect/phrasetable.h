// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QList>
#include <QString>

struct Phrase {
    QString mandarin;
    QString dialect;
    QString source;
};

// The rule engine, prompt and dictionary view use the same validated records.
// An invalid or duplicate entry rejects the whole file, never a partial update.
QList<Phrase> readPhrases(const QString &fileName);
