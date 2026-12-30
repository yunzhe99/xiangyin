#pragma once
#include "dialect/engine.h"
#include "app/localmodel.h"
#include "app/codexmodel.h"
#include "app/apimodel.h"
#include <QWidget>
#include <QTemporaryDir>
#include <QMap>
#include <functional>
#include <memory>

class QPlainTextEdit;
class QLabel;
class QPushButton;

class Panel : public QWidget
{
  public:
    explicit Panel(Engine &engine, const QString &personalFile);
    void hotkeyStatus(const QString &key, const QString &modelKey = "Alt + Q");
    void translate();
    void showExample();
#ifdef XIANGYIN_TESTS
    CodexModel &testCloud() { return codex; }
#endif
    void previewSelection(const QString &text);
    void unloadModel();
    void showMain();
    void firstRun();
    void apiSettings(bool welcome = false);
    void setInput(const QString &text);
    void openBook(bool personalOnly = false);
    void changePair(QString key, QString value);
    void message(const QString &text);
    std::function<void()> minimize;
    QPlainTextEdit *editor() const { return m_input; }
    QString result() const;

  private:
    void refresh();
    void clearModelResult();
    void translateCloud();
    void openBlindTest();
    std::unique_ptr<QTemporaryDir> blindDirectory;
    void translateApi();
    bool busy() const { return model.busy() || codex.busy() || api.busy(); }
    void readPersonal();
    bool updatePersonal(const QString &key, const QString &value);
    Engine &m_engine;
    QString file;
    const QString settingsPath;
    QMap<QString, QString> personal;
    QPlainTextEdit *m_input, *m_output;
    QLabel *source, *counter, *hint, *hotkey, *modelKeyLabel, *modelStatus;
    QPushButton *copy, *edit, *book, *ask, *compare;
    LocalModel model;
    CodexModel codex;
    ApiModel api;
    QPushButton *configureApi, *askApi;
    QString apiModelName, apiHost, apiResultName;
    QPushButton *askCloud, *switchModel;
    QString cloudAnswer;
    bool showCloud = false, sampleCloud = false, sampleLocal = false;
    QString answer, errorText, status;
    bool showModel = false;
};
