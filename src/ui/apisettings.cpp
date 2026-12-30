// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel.h"
#include <QtWidgets>

namespace
{
QString hostOf(const QString &endpoint)
{
    return QUrl(endpoint).authority(QUrl::FullyEncoded);
}
QLabel *note(const QString &text, const QString &style = "muted")
{
    auto label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setObjectName(style);
    label->setWordWrap(true);
    return label;
}
QPushButton *action(const QString &text, const QString &style = "chip")
{
    auto button = new QPushButton(text);
    button->setObjectName(style);
    button->setAutoDefault(false);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}
} // namespace

void Panel::firstRun()
{
    ApiStore::Config saved;
    QString error;
    if (ApiStore::load(saved, error) && !saved.key.isEmpty() && ApiModel::validate(saved).isEmpty()) {
        apiModelName = saved.model;
        apiHost = hostOf(saved.endpoint);
        refresh();
        return;
    }
    // Only a flag in the portable directory. Keys never go into an INI file.
    QSettings flags(settingsPath, QSettings::IniFormat);
    if (!flags.value("welcome/seen", false).toBool()) {
        apiSettings(true);
        flags.setValue("welcome/seen", true);
    }
}

void Panel::apiSettings(bool welcome)
{
    if (busy())
        return;
    ApiStore::Config saved;
    QString problem;
    const bool readable = ApiStore::load(saved, problem);
    QDialog dialog(this);
    dialog.setWindowTitle("乡音 · API 设置");
    dialog.setMinimumWidth(495);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(25, 21, 25, 21);
    layout->setSpacing(9);
    layout->addWidget(note(welcome ? "欢迎用乡音写泰州话" : "设置自己的大模型", "title"));
    layout->addWidget(note("直接打字就能用离线词表。想让大模型改写整句，可以在这里填自己的 "
                           "API，稍后也能从「API 设置」回来。"));
    auto presets = new QHBoxLayout;
    presets->addWidget(note("快速填写"));
    auto endpoint = new QLineEdit(saved.endpoint);
    endpoint->setAccessibleName("接口地址");
    endpoint->setPlaceholderText("https://…/v1/chat/completions");
    auto modelName = new QLineEdit(saved.model);
    modelName->setAccessibleName("模型名称");
    modelName->setPlaceholderText("服务商提供的模型 ID");
    auto key = new QLineEdit;
    key->setAccessibleName("API Key");
    key->setEchoMode(QLineEdit::Password);
    key->setInputMethodHints(Qt::ImhSensitiveData | Qt::ImhNoPredictiveText | Qt::ImhHiddenText);
    key->setPlaceholderText(saved.key.isEmpty() ? "只填密钥，不要加 Bearer" : "已保存，留空沿用原密钥");
    const auto preset = [&](const QString &provider, const QString &url, const QString &modelId) {
        auto choice = action(provider);
        presets->addWidget(choice);
        connect(choice, &QPushButton::clicked, &dialog, [=] {
            endpoint->setText(url);
            modelName->setText(modelId);
            if (modelId.isEmpty())
                modelName->setFocus();
            else
                key->setFocus();
        });
    };
    preset("DeepSeek", "https://api.deepseek.com/chat/completions", "deepseek-flash");
    preset("千问 · 北京", "https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions",
           "qwen-plus");
    preset("OpenAI", "https://api.openai.com/v1/chat/completions", {});
    presets->addStretch();
    layout->addLayout(presets);
    layout->addWidget(note("接口地址 · 兼容 OpenAI Chat Completions", "place"));
    layout->addWidget(endpoint);
    layout->addWidget(note("模型名称", "place"));
    layout->addWidget(modelName);
    layout->addWidget(note("API Key", "place"));
    layout->addWidget(key);
    layout->addWidget(note("密钥保存在本机 Windows 凭据管理器。保存时不联网。点击「我的 "
                           "API」才会向所填平台发送原文和公开资料，可能产生费用。请核对域名。"));
    auto warning = note(problem, "mark");
    warning->setVisible(!problem.isEmpty());
    layout->addWidget(warning);
    auto buttons = new QHBoxLayout;
    auto remove = action("清除配置", "danger");
    remove->setVisible(!saved.key.isEmpty() || !readable);
    auto skip = action(welcome ? "先用离线词表" : "取消");
    auto save = action("保存设置", "solid");
    buttons->addWidget(remove);
    buttons->addStretch();
    buttons->addWidget(skip);
    buttons->addWidget(save);
    layout->addSpacing(6);
    layout->addLayout(buttons);
    connect(endpoint, &QLineEdit::textChanged, &dialog, [=, &saved] {
        key->clear();
        key->setPlaceholderText(!saved.key.isEmpty() && endpoint->text().trimmed() == saved.endpoint
                                    ? "已保存，留空沿用原密钥"
                                    : "请填写这个接口的密钥");
    });
    connect(skip, &QPushButton::clicked, &dialog, &QDialog::reject);
    const auto report = [warning](const QString &message) {
        warning->setText(message);
        warning->show();
    };
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (QMessageBox::question(&dialog, "清除配置", "确定从 Windows 凭据管理器删除乡音的接口和密钥？",
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!ApiStore::clear(problem))
            return report(problem);
        apiHost.clear();
        apiModelName.clear();
        dialog.accept();
    });
    connect(save, &QPushButton::clicked, &dialog, [&] {
        auto url = endpoint->text().trimmed();
        if (url.endsWith('/'))
            url.chop(1);
        ApiStore::Config cfg{url, modelName->text().trimmed(), key->text().trimmed()};
        if (cfg.key.isEmpty() && url == saved.endpoint)
            cfg.key = saved.key;
        const auto problem = ApiModel::validate(cfg);
        if (!problem.isEmpty())
            return report(problem);
        QString failure;
        if (!ApiStore::save(cfg, failure))
            return report(failure);
        apiHost = hostOf(cfg.endpoint);
        apiModelName = cfg.model;
        dialog.accept();
    });
    dialog.resize(532, dialog.sizeHint().height());
    if (dialog.exec() == QDialog::Accepted) {
        clearModelResult();
        refresh();
        message(apiHost.isEmpty() ? "API 配置已清除" : "设置已保存，点「我的 API」试一句");
    }
    m_input->setFocus();
}

void Panel::translateApi()
{
    if (api.busy()) {
        api.cancel();
        status.clear();
        refresh();
        return message("已停止等待，已发送的请求可能计费");
    }
    if (busy())
        return;
    if (apiHost.isEmpty())
        return apiSettings();
    ApiStore::Config cfg;
    QString error;
    if (!ApiStore::load(cfg, error))
        return message(error);
    if (!ApiModel::validate(cfg).isEmpty() || hostOf(cfg.endpoint) != apiHost ||
        cfg.model != apiModelName)
        return apiSettings();
    errorText.clear();
    api.translate(m_input->toPlainText(), cfg);
}
