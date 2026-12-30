#pragma once
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>

// Official desktop Codex CLI. There is no API client or credential file here.
class CodexModel final : public QObject
{
    Q_OBJECT
  public:
    explicit CodexModel(QObject *parent = nullptr);
    ~CodexModel() override;
    void translate(const QString &text);
    void cancel();
    bool busy() const { return current != nullptr; }
    static QString executable();
    static QByteArray prompt(const QString &text);
  signals:
    void completed(const QString &answer, const QString &error);
    void progress(const QString &text);
#ifdef XIANGYIN_TESTS
    void rawAnswer(const QString &text);
    void billing(int inputTokens, int outputTokens);
#endif
  private:
    void start(bool signingIn);
    void onExit(bool signingIn, int code, QProcess::ExitStatus exit);
    void finish(QString answer, QString error);
    void collect();
    QTimer limit;
    QProcess *current = nullptr;
    std::unique_ptr<QTemporaryDir> temp;
    QString input, program;
    QByteArray response, diagnostics;
};
