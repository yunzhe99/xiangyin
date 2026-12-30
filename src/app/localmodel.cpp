// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/localmodel.h"
#include "dialect/prompt.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QNetworkProxy>
#include <QTcpServer>
#include <QUuid>
#include <windows.h>

LocalModel::LocalModel(QObject *parent) : QObject(parent)
{
    net.setProxy(QNetworkProxy::NoProxy);
    net.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    server.setStandardOutputFile(QProcess::nullDevice());
    server.setStandardErrorFile(QProcess::nullDevice());
    server.setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
    poll.setInterval(180);
    limit.setSingleShot(true);
    idle.setSingleShot(true);
    connect(&poll, &QTimer::timeout, this, &LocalModel::readyCheck);
    connect(&idle, &QTimer::timeout, this, &LocalModel::stop);
    connect(&limit, &QTimer::timeout, this, [this] {
        const bool running = ready;
        stop();
        emit completed({}, running ? "生成超时，请缩短句子后重试" : "模型启动超时，请重试");
    });
    connect(&server, &QProcess::started, this, [this] {
        // Ensure the helper cannot outlive an abnormal desktop exit.
        job = CreateJobObjectW(nullptr, nullptr);
        if (job) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
            HANDLE proc =
                OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(server.processId()));
            if (proc) {
                AssignProcessToJobObject(job, proc);
                CloseHandle(proc);
            }
        }
        if (busy())
            poll.start();
    });
    auto exited = [this] {
        ready = false;
        poll.stop();
        if (job) {
            CloseHandle(job);
            job = nullptr;
        }
        if (busy())
            finish({}, "千问未能运行，请检查模型文件和显存");
    };
    connect(&server, &QProcess::finished, this, exited);
    connect(&server, &QProcess::errorOccurred, this, [exited](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            exited();
    });
}
LocalModel::~LocalModel()
{
    stop();
}
void LocalModel::cancel()
{
    input.clear();
    payload.clear();
    limit.stop();
    poll.stop();
    if (reply) {
        auto r = reply.data();
        reply.clear();
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    if (server.state() != QProcess::NotRunning)
        idle.start(5 * 60 * 1000);
}
void LocalModel::stop()
{
    cancel();
    idle.stop();
    ready = false;
    if (server.state() != QProcess::NotRunning) {
        server.kill();
        server.waitForFinished(2000);
    }
    if (job) {
        CloseHandle(job);
        job = nullptr;
    }
    token.clear();
    base.clear();
}
void LocalModel::finish(QString result, QString error)
{
    cancel();
    emit completed(result, error);
}
void LocalModel::translate(const QString &text, const QMap<QString, QString> &personal)
{
    cancel();
    idle.stop();
    input = text;
    if (input.trimmed().isEmpty() || input.size() > 1200)
        return finish({}, "请输入不超过 1200 字的原文");
    auto body = DialectPrompt::request(input, personal);
    if (body.isEmpty())
        return finish({}, "本地资料未加载");
    payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    if (ready && server.state() == QProcess::Running) {
        send();
        return;
    }
    emit progress("正在加载本机千问，首次稍慢…");
    limit.start(60000);
    if (server.state() == QProcess::Running)
        poll.start();
    else if (server.state() == QProcess::NotRunning)
        launch();
}
void LocalModel::launch()
{
    QDir dir(QCoreApplication::applicationDirPath() + "/runtime");
    const auto exe = dir.absoluteFilePath("llama-server.exe");
    const QString model = "Qwen3-4B-Instruct-2507-Q4_K_M.gguf";
    if (!QFileInfo::exists(exe) || QFileInfo(dir.absoluteFilePath(model)).size() != 2497281120LL)
        return finish({}, "本机千问需另行下载，见使用说明。也可用自己的 API");
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0))
        return finish({}, "无法分配本机端口");
    const auto port = QString::number(probe.serverPort());
    probe.close();
    base = "http://127.0.0.1:" + port;
    token = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    server.setWorkingDirectory(dir.absolutePath());
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto &k : env.keys())
        if (k.startsWith("LLAMA_") || k.contains("API_KEY") || k.startsWith("HF_") ||
            k.endsWith("_PROXY") || k.startsWith("GGML_"))
            env.remove(k);
    server.setProcessEnvironment(env);
    server.start(exe, {"--model",
                       model,
                       "--alias",
                       "qwen-taizhou",
                       "--offline",
                       "--host",
                       "127.0.0.1",
                       "--port",
                       port,
                       "--api-key",
                       QString::fromLatin1(token),
                       "--no-webui",
                       "--no-slots",
                       "--no-warmup",
                       "--log-disable",
                       "--parallel",
                       "1",
                       "--ctx-size",
                       "12288",
                       "--threads",
                       "6",
                       "--cache-ram",
                       "0",
                       "--no-context-shift",
                       "-ngl",
                       "auto"});
}
QNetworkRequest LocalModel::request(const QString &endpoint) const
{
    QNetworkRequest req{QUrl(base + endpoint)};
    req.setRawHeader("Authorization", "Bearer " + token);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    return req;
}
void LocalModel::readyCheck()
{
    if (reply || !busy() || server.state() != QProcess::Running)
        return;
    auto r = net.get(request("/v1/models"));
    reply = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        const auto body = QJsonDocument::fromJson(r->readAll()).object();
        const auto list = body.value("data").toArray();
        const bool ok = r->error() == QNetworkReply::NoError && !list.isEmpty() &&
                        list.first().toObject().value("id").toString() == "qwen-taizhou";
        r->deleteLater();
        reply.clear();
        if (ok && busy() && server.state() == QProcess::Running) {
            ready = true;
            poll.stop();
            send();
        }
    });
}
void LocalModel::send()
{
    emit progress("千问正在参考泰州话资料…");
    limit.start(90000);
    auto r = net.post(request("/v1/chat/completions"), payload);
    reply = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        const auto body = QJsonDocument::fromJson(r->readAll()).object();
        const auto choices = body.value("choices").toArray();
        const bool ok = r->error() == QNetworkReply::NoError && !choices.isEmpty();
        reply.clear();
        r->deleteLater();
        if (!ok)
            return finish({}, "千问生成失败，可缩短句子后重试");
        const auto item = choices.first().toObject();
        if (item.value("finish_reason").toString() != "stop")
            return finish({}, "生成未完成，请分段转换");
        auto answer = item.value("message").toObject().value("content").toString().trimmed();
#ifdef XIANGYIN_TESTS
        emit rawAnswer(answer);
#endif
        answer = DialectPrompt::restoreNotation(input, answer);
        // A model copying an unpunctuated example sometimes drops the final question mark.
        const auto trim = input.trimmed();
        static const QRegularExpression tail(QStringLiteral("[。！？!?]+$"));
        const auto mark = tail.match(trim);
        if (mark.hasMatch() && !answer.isEmpty() && !tail.match(answer).hasMatch() &&
            answer.back().isLetterOrNumber())
            answer += mark.captured();
        auto why = DialectPrompt::check(input, answer);
        if (!why.isEmpty())
            return finish({}, why);
        const int start = input.indexOf(trim);
        answer = input.left(start) + answer + input.mid(start + trim.size());
        finish(answer, {});
    });
}
