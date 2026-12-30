// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "apistore.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>

class ApiModel final : public QObject
{
    Q_OBJECT
  public:
    explicit ApiModel(QObject *parent = nullptr);
    ~ApiModel() override;
    static QString validate(const ApiStore::Config &cfg);
    void translate(const QString &text, const ApiStore::Config &cfg);
    bool busy() const { return reply != nullptr; }
    void cancel();
#ifdef XIANGYIN_TESTS
    void setTestNetwork(QNetworkAccessManager *manager) { network = manager; }
#endif
  signals:
    void completed(const QString &answer, const QString &error);
    void progress(const QString &text);

  private:
    void finish(const QString &answer, const QString &error);
    QNetworkAccessManager ownNetwork;
    QNetworkAccessManager *network = &ownNetwork;
    QNetworkReply *reply = nullptr;
    QTimer deadline;
};
