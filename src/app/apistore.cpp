// SPDX-License-Identifier: GPL-3.0-or-later
#include "apistore.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <windows.h>
#include <wincred.h>

namespace ApiStore
{
namespace
{
wchar_t target[] = L"Xiangyin/ChatCompletions/v1";
// Modern Windows CREDENTIALW limit. Older MinGW headers still specify 512.
constexpr DWORD maxBlobBytes = 5 * 512;

bool fail(QString &error, DWORD code)
{
    if (code == ERROR_NO_SUCH_LOGON_SESSION)
        error = QStringLiteral("当前 Windows 登录会话无法使用凭据管理器，请重新登录后再试。");
    else if (code == ERROR_ACCESS_DENIED)
        error = QStringLiteral("Windows 拒绝访问凭据管理器，请检查当前用户的权限。");
    else
        error = QStringLiteral("无法访问 Windows 凭据管理器，请稍后重试（错误码 %1）。").arg(code);
    return false;
}
} // namespace

bool load(Config &out, QString &error)
{
    out = {};
    error.clear();
    PCREDENTIALW record = nullptr;
    if (!CredReadW(target, CRED_TYPE_GENERIC, 0, &record)) {
        const DWORD code = GetLastError();
        return code == ERROR_NOT_FOUND || fail(error, code);
    }

    QJsonObject data;
    const DWORD size = record->CredentialBlobSize;
    if (record->CredentialBlob && size && size <= maxBlobBytes) {
        const auto *raw = reinterpret_cast<const char *>(record->CredentialBlob);
        data = QJsonDocument::fromJson(QByteArray::fromRawData(raw, size)).object();
        SecureZeroMemory(record->CredentialBlob, size);
    }
    CredFree(record);
    if (!data.value("endpoint").isString() || !data.value("model").isString() ||
        !data.value("key").isString()) {
        error = QStringLiteral("已保存的 API 设置格式不正确，请重新填写并保存。");
        return false;
    }
    out = {data.value("endpoint").toString(), data.value("model").toString(),
           data.value("key").toString()};
    return true;
}

bool save(const Config &cfg, QString &error)
{
    error.clear();
    const QJsonObject data{{"endpoint", cfg.endpoint}, {"model", cfg.model}, {"key", cfg.key}};
    QByteArray blob = QJsonDocument(data).toJson(QJsonDocument::Compact);
    if (blob.size() > maxBlobBytes) {
        SecureZeroMemory(blob.data(), blob.size());
        error = QStringLiteral("API 设置超过 Windows 凭据长度上限，请缩短地址、模型名或密钥。");
        return false;
    }

    CREDENTIALW record{};
    record.Type = CRED_TYPE_GENERIC;
    record.TargetName = target;
    record.Persist = CRED_PERSIST_LOCAL_MACHINE;
    record.CredentialBlobSize = static_cast<DWORD>(blob.size());
    record.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    const bool saved = CredWriteW(&record, 0);
    const DWORD code = saved ? ERROR_SUCCESS : GetLastError();
    SecureZeroMemory(blob.data(), blob.size());
    return saved || fail(error, code);
}

bool clear(QString &error)
{
    error.clear();
    if (CredDeleteW(target, CRED_TYPE_GENERIC, 0))
        return true;
    const DWORD code = GetLastError();
    return code == ERROR_NOT_FOUND || fail(error, code);
}
} // namespace ApiStore
