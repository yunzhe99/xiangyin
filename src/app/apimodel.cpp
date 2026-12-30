// SPDX-License-Identifier: GPL-3.0-or-later
#include "apimodel.h"
#include "dialect/prompt.h"

ApiModel::ApiModel(QObject *parent) : QObject(parent)
{
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, this,
            [this] { finish({}, "API 等待超时，未重试。已发请求可能计费"); });
}
ApiModel::~ApiModel()
{
    cancel();
}

QString ApiModel::validate(const ApiStore::Config &cfg)
{
    const QUrl url(cfg.endpoint, QUrl::StrictMode);
    if (!url.isValid() || url.scheme() != "https" || url.host().isEmpty() ||
        url.authority().contains('@') || url.hasQuery() || url.hasFragment() ||
        !url.path().endsWith("/chat/completions"))
        return "请填写完整的 HTTPS 接口地址，以 /chat/completions 结尾，不含账号或查询参数。";
    if (cfg.model.trimmed().isEmpty() || cfg.model.size() > 200 ||
        cfg.model.contains(QRegularExpression("[\\x00-\\x1f]")))
        return "请填写服务商提供的模型名称。";
    if (cfg.key.isEmpty() || cfg.key.contains(QRegularExpression("[^\\x21-\\x7e]")))
        return "请填写 API Key，去掉空格、换行和 Bearer 前缀。";
    return {};
}
void ApiModel::cancel()
{
    deadline.stop();
    if (auto r = reply) {
        reply = nullptr;
        r->disconnect(this);
        if (!r->isFinished())
            r->abort();
        r->deleteLater();
    }
}
void ApiModel::finish(const QString &answer, const QString &error)
{
    cancel();
    emit completed(answer, error);
}
void ApiModel::translate(const QString &text, const ApiStore::Config &cfg)
{
    cancel();
    const QString issue = validate(cfg);
    if (!issue.isEmpty())
        return finish({}, issue);
    // Never forward personal phrases or llama.cpp-only options to the provider.
    const auto messages = DialectPrompt::request(text, {}).value("messages").toArray();
    if (messages.isEmpty())
        return finish({}, "请检查原文长度及方言资料");
    const QJsonObject body{{"model", cfg.model}, {"messages", messages}, {"stream", false}};
    QNetworkRequest req{QUrl(cfg.endpoint, QUrl::StrictMode)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Authorization", "Bearer " + cfg.key.toUtf8());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    reply = network->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    deadline.start(120000);
    connect(reply, &QNetworkReply::readyRead, this, [this] {
        if (reply->bytesAvailable() > 1024 * 1024)
            finish({}, "API 返回过大，已停止接收");
    });
    connect(reply, &QNetworkReply::finished, this, [this, text] {
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code >= 300 && code < 400)
            return finish({}, "接口要求跳转，请核实最终地址后再设置");
        if (code == 401 || code == 403)
            return finish({}, "API 鉴权失败，请核对密钥和模型权限");
        if (code == 429)
            return finish({}, "服务限流或余额不足，请检查服务商账户");
        if (code == 400 || code == 404 || code == 422)
            return finish({}, "请求被拒绝，请核对接口地址和模型名称");
        if (reply->error() == QNetworkReply::SslHandshakeFailedError)
            return finish({}, "HTTPS 连接失败，请检查证书和接口地址");
        if (reply->error() != QNetworkReply::NoError || code != 200)
            return finish({}, code ? QString("API 请求失败（HTTP %1）").arg(code)
                                   : QString("无法连接 API，请检查网络或设置"));
        const auto choices = QJsonDocument::fromJson(reply->readAll()).object()["choices"].toArray();
        if (choices.isEmpty())
            return finish({}, "返回格式不符，请使用 Chat Completions 接口");
        const auto item = choices.first().toObject();
        const auto reason = item.value("finish_reason").toString();
        if (!reason.isEmpty() && reason != "stop")
            return finish({}, "模型未正常完成，请检查原文或模型设置");
        const auto content = item["message"].toObject()["content"].toString().trimmed();
        const auto answer = DialectPrompt::restoreNotation(text, content);
        const auto error = DialectPrompt::check(text, answer);
        if (!error.isEmpty())
            return finish({}, error);
        const auto trimmed = text.trimmed();
        const auto pos = text.indexOf(trimmed);
        finish(text.left(pos) + answer + text.mid(pos + trimmed.size()), {});
    });
    emit progress("正在通过你的 API 改写，修改原文可取消");
}
