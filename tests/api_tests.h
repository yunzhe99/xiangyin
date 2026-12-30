// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/apimodel.h"
#include "dialect/prompt.h"
#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <cstring>

namespace ApiTests
{
// Deliver only when the test asks, after the model has connected its slots.
class Reply final : public QNetworkReply
{
    QByteArray body;

  public:
    Reply(QObject *parent, QNetworkAccessManager::Operation op, const QNetworkRequest &request)
        : QNetworkReply(parent)
    {
        setRequest(request);
        setUrl(request.url());
        setOperation(op);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    void abort() override
    {
        if (isFinished())
            return;
        setError(OperationCanceledError, "cancelled");
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override { return body.size() + QIODevice::bytesAvailable(); }
    qint64 readData(char *data, qint64 limit) override
    {
        if (body.isEmpty())
            return isFinished() ? -1 : 0;
        const qint64 count = qMin<qint64>(limit, body.size());
        std::memcpy(data, body.constData(), size_t(count));
        body.remove(0, count);
        return count;
    }
    void deliver(int status, const QByteArray &bytes)
    {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        if (status == 307)
            setAttribute(QNetworkRequest::RedirectionTargetAttribute, QUrl("https://other.invalid/"));
        if (status >= 400)
            setError(status == 401 ? AuthenticationRequiredError : UnknownContentError, "PRIVATE_ERROR");
        body = bytes;
        setFinished(true);
        emit readyRead();
        if (error() != NoError)
            emit errorOccurred(error());
        emit finished();
    }
};

class Network final : public QNetworkAccessManager
{
  public:
    int calls = 0;
    QByteArray payload;
    QPointer<Reply> last;

    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req, QIODevice *upload) override
    {
        // No call to the base implementation, including for unexpected URLs or operations.
        ++calls;
        payload = upload ? upload->readAll() : QByteArray();
        last = new Reply(this, op, req);
        return last.data();
    }
};
} // namespace ApiTests

inline QStringList testApi()
{
    QStringList errors;
    const ApiStore::Config cfg{"https://example.invalid/v1/chat/completions", "demo-model",
                               "test-only-key"};
    if (!ApiModel::validate(cfg).isEmpty())
        errors << "API 拒绝了有效的配置";
    for (const auto &url :
         {"http://example.invalid/v1/chat/completions",
          "https://user@example.invalid/v1/chat/completions",
          "https://example.invalid/v1/chat/completions?token=x",
          "https://example.invalid/v1/chat/completions#fragment", "https://example.invalid/v1"}) {
        if (ApiModel::validate({url, cfg.model, cfg.key}).isEmpty())
            errors << "API 地址校验失败";
    }
    if (ApiModel::validate({cfg.endpoint, cfg.model, "one two"}).isEmpty() ||
        ApiModel::validate({cfg.endpoint, cfg.model, "one\ntwo"}).isEmpty() ||
        ApiModel::validate({cfg.endpoint, cfg.model, {}}).isEmpty() ||
        ApiModel::validate({cfg.endpoint, {}, cfg.key}).isEmpty())
        errors << "API 密钥或模型名校验失败";

    const QString input = "你吃过饭了吗？";
    const QByteArray success =
        R"({"choices":[{"finish_reason":"stop","message":{"role":"assistant","content":"你个曾吃饭啊？"}}]})";
    int completions = 0;
    QString answer, error;
    ApiTests::Network net;
    ApiModel model;
    model.setTestNetwork(&net);
    QObject::connect(&model, &ApiModel::completed, &model, [&](const QString &out, const QString &err) {
        ++completions;
        answer = out;
        error = err;
    });
    model.translate(input, cfg);
    if (!model.busy() || !net.last || net.calls != 1)
        return errors << "API 未通过测试网络发出唯一请求";
    const auto req = net.last->request();
    if (net.last->operation() != QNetworkAccessManager::PostOperation ||
        req.url() != QUrl(cfg.endpoint) ||
        !req.rawHeader("Content-Type").toLower().startsWith("application/json"))
        errors << "API POST 地址或格式错误";
    if (req.attribute(QNetworkRequest::RedirectPolicyAttribute, int(net.redirectPolicy())).toInt() !=
        QNetworkRequest::ManualRedirectPolicy)
        errors << "API 必须禁止自动跟随重定向";
    if (req.rawHeader("Authorization") != "Bearer " + cfg.key.toUtf8() ||
        net.payload.contains(cfg.key.toUtf8()) ||
        req.attribute(QNetworkRequest::CookieLoadControlAttribute).toInt() != QNetworkRequest::Manual ||
        req.attribute(QNetworkRequest::AuthenticationReuseAttribute).toInt() != QNetworkRequest::Manual)
        errors << "API 请求密钥未正确隔离";
    for (const auto &name : req.rawHeaderList())
        if (name.toLower() != "authorization" && req.rawHeader(name).contains(cfg.key.toUtf8()))
            errors << "API 密钥出现在其他请求头";

    const auto body = QJsonDocument::fromJson(net.payload).object();
    const auto messages = DialectPrompt::request(input, {}).value("messages").toArray();
    const QJsonObject expected{{"model", cfg.model}, {"messages", messages}, {"stream", false}};
    if (messages.isEmpty() || body != expected)
        errors << "API 模型、公开资料或请求参数不符";
    net.last->deliver(200, success);
    QCoreApplication::processEvents();
    if (completions != 1 || model.busy() || answer != "你个曾吃饭啊？" || !error.isEmpty())
        errors << "API 成功响应解析失败";

    for (int status : {307, 401, 429, 200}) {
        const int before = completions, calls = net.calls;
        model.translate(input, cfg);
        if (!net.last || net.calls != calls + 1)
            return errors << "API 请求次数异常";
        // A 307 with a plausible translation must still be rejected. A 200 without choices must fail.
        net.last->deliver(status, status == 307 ? success : R"({"error":{"message":"PRIVATE_BODY"}})");
        QCoreApplication::processEvents();
        if (model.busy() || net.calls != calls + 1 || completions != before + 1 || !answer.isEmpty() ||
            error.isEmpty() || error.contains("PRIVATE_") || error.contains(cfg.key))
            errors << QString("API 错误响应处理失败，状态码 %1").arg(status);
    }
    const int before = completions, calls = net.calls;
    model.translate(input, cfg);
    auto pending = net.last;
    if (!pending || net.calls != calls + 1 || !model.busy())
        return errors << "API 取消测试未能启动";
    model.cancel();
    QCoreApplication::processEvents();
    if (model.busy() || before != completions ||
        (pending && pending->error() != QNetworkReply::OperationCanceledError))
        errors << "API 取消后仍有请求或回调";
    model.translate(input, {cfg.endpoint, cfg.model, "bad key"});
    if (model.busy() || net.calls != calls + 1 || completions != before + 1 || error.isEmpty())
        errors << "API 无效配置未在发送前终止";
    return errors;
}
