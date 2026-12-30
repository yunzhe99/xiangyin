// SPDX-License-Identifier: GPL-3.0-or-later
#include "phrasetable.h"
#include <QFile>
#include <QSet>
#include <QTextStream>

QList<Phrase> readPhrases(const QString &fileName)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    if (stream.readLine() != "mandarin\tdialect\tsource")
        return {};
    QSet<QString> seen;
    QList<Phrase> rows;
    while (!stream.atEnd()) {
        const auto line = stream.readLine();
        if (line.isEmpty())
            continue;
        const auto fields = line.split(u'\t');
        if (fields.size() != 3 || seen.contains(fields[0]))
            return {};
        for (const auto &field : fields) {
            if (field.trimmed().isEmpty() || field != field.trimmed() ||
                field.contains(QChar::ReplacementCharacter))
                return {};
        }
        seen.insert(fields[0]);
        rows.append(Phrase{fields[0], fields[1], fields[2]});
    }
    if (file.error() != QFileDevice::NoError || stream.status() != QTextStream::Ok)
        return {};
    return rows;
}
