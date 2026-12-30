#pragma once
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QTimer>
#include <QPointer>
#include <QMap>

// One short-lived, authenticated, loopback-only server per desktop instance.
class LocalModel final : public QObject
{
    Q_OBJECT
  public:
    explicit LocalModel(QObject *parent = nullptr);
    ~LocalModel() override;
    bool busy() const { return !input.isEmpty(); }
    void translate(const QString &text, const QMap<QString, QString> &personal);
    void cancel();
    void stop();
  signals:
#ifdef XIANGYIN_TESTS
    void rawAnswer(const QString &text);
#endif
    void progress(const QString &label);
    void completed(const QString &answer, const QString &error);

  private:
    void launch();
    void readyCheck();
    void send();
    void finish(QString result, QString error);
    QNetworkRequest request(const QString &endpoint) const;
    QNetworkAccessManager net;
    QProcess server;
    QPointer<QNetworkReply> reply;
    QTimer poll, limit, idle;
    QByteArray token, payload;
    QString input, base;
    bool ready = false;
    void *job = nullptr;
};
