#pragma once

#include "app/codexmodel.h"
#include "app/localmodel.h"
#include "dialect/engine.h"
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <type_traits>

// Test target only. Each invocation selects exactly one backend and one slice
// of this fixed corpus. Never read user selections, settings or personal phrases.
inline int comparisonChecks(Engine &engine, bool cloud, const QString &outfile, int first, int count)
{
    const QStringList inputs = {"你明天几点下班？我想去你家坐坐，顺便把书还给你。",
                                "我刚才在菜场碰巧遇见你妈妈了，她说你经常一边做饭一边听歌。",
                                "我电脑没电了，你能不能帮我找一下充电器？",
                                "今天晚上别等我吃饭了，我得加班到8点半。",
                                "你吃过饭了吗？",
                                "这件衣服真耐穿，买了3年还跟新的一样。",
                                "妈，我还在公司，九点前回家，你别等我。",
                                "这件衣服我蛮喜欢，就是嫌贵了点。",
                                "再顺路帮我买两斤糖，别买成两袋。",
                                "你刚才买了什么？明天还打算买什么？"};
    if (first < 0 || first >= inputs.size() || count <= 0 || count > inputs.size() - first)
        return 2;
    QFile file(outfile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return 4;

    const auto run = [&](auto &model) -> int {
        using Model = std::remove_reference_t<decltype(model)>;
        constexpr bool isCodex = std::is_same_v<Model, CodexModel>;
        for (int index = first; index < first + count; ++index) {
            const auto &s = inputs.at(index);
            const QString baseline = engine.convert(s).text;
            QString answer, error;
            QJsonValue raw(QJsonValue::Null), inputTokens(QJsonValue::Null),
                outputTokens(QJsonValue::Null);
            bool done = false;
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, [&] {
                if (done)
                    return;
                error = "未在时限内收到生成结果";
                done = true;
                loop.quit();
            });
            QObject::connect(&model, &Model::rawAnswer, &loop, [&](const QString &text) { raw = text; });
            if constexpr (isCodex) {
                QObject::connect(&model, &Model::billing, &loop, [&](int in, int out) {
                    if (in >= 0)
                        inputTokens = in;
                    if (out >= 0)
                        outputTokens = out;
                });
            }
            QObject::connect(&model, &Model::completed, &loop,
                             [&](const QString &result, const QString &failure) {
                                 if (done)
                                     return;
                                 answer = result;
                                 error = failure;
                                 done = true;
                                 loop.quit();
                             });

            QElapsedTimer timer;
            timer.start();
            watchdog.start(180000);
            if constexpr (isCodex)
                model.translate(s);
            else
                model.translate(s, {});
            // Invalid requests may emit completed synchronously.
            if (!done)
                loop.exec();
            const auto elapsed = timer.elapsed();
            watchdog.stop();
            if (!done)
                error = "等待生成时事件循环提前结束";
            if (error.isEmpty() && answer.trimmed().isEmpty())
                error = "未收到有效译文";

            const QJsonObject row{{"index", index},
                                  {"backend", isCodex ? "codex" : "local"},
                                  {"source", s},
                                  {"rule", baseline},
                                  {"raw", raw},
                                  {"output", answer},
                                  {"elapsed_ms", elapsed},
                                  {"input_tokens", inputTokens},
                                  {"output_tokens", outputTokens},
                                  {"ok", error.isEmpty()},
                                  {"error", error}};
            const auto line = QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
            if (file.write(line) != line.size() || !file.flush())
                return 4;
            if (!error.isEmpty())
                return 1;
        }
        return 0;
    };

    if (cloud) {
        CodexModel model;
        return run(model);
    }
    LocalModel model;
    const int status = run(model);
    model.stop();
    return status;
}
