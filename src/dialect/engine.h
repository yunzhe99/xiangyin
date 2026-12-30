#pragma once

#include <QHash>
#include <QMap>
#include <QString>
#include <QStringList>

struct Conversion {
    QString text;
    QString source;
    int hits = 0;
};

class Engine
{
  public:
    bool load(const QString &fileName);
    int size() const { return int(m_phrases.size()); }
    Conversion convert(const QString &input) const;
    void setPersonal(const QMap<QString, QString> &items);

  private:
    QHash<QString, Conversion> m_phrases;
    QMap<QString, QString> m_personal;
    QHash<QChar, QStringList> m_byFirst;
};
