#pragma once

#include "dialect/engine.h"
#include "dialect/prompt.h"
#include "dialect/phrasetable.h"

#include <QFile>
#include <QSet>
#include <QTemporaryFile>
#include <QTextStream>

// Uses only embedded data and disposable fixtures. Runs in release builds,
// where Q_ASSERT would otherwise compile away.
inline QStringList testEngine()
{
    Engine engine;
    QStringList errors;
    const QString path = QStringLiteral(":/dialect/phrases.tsv");
    QFile resource(path);
    if (!resource.open(QIODevice::ReadOnly | QIODevice::Text))
        return {QStringLiteral("无法读取内嵌词表 ") + path};
    if (!engine.load(path))
        return {QStringLiteral("Engine::load 无法载入 ") + path};

    const auto check = [&](const QString &input, const QString &expected, const QString &source,
                           int hits = 1) {
        const Conversion actual = engine.convert(input);
        if (actual.text != expected || actual.source != source || actual.hits != hits) {
            errors << QStringLiteral("输入「%1」 预期「%2」[%3, %4] 实得「%5」[%6, %7]")
                          .arg(input, expected, source, QString::number(hits), actual.text,
                               actual.source, QString::number(actual.hits));
        }
    };

    // Independently parse the embedded table, validating both the raw input
    // and exactly the same phrase surrounded by punctuation and whitespace.
    QTextStream stream(&resource);
    stream.setEncoding(QStringConverter::Utf8);
    if (stream.readLine() != QStringLiteral("mandarin\tdialect\tsource"))
        errors << QStringLiteral("词表表头不符");
    QSet<QString> keys;
    int line = 1;
    while (!stream.atEnd()) {
        ++line;
        const QString row = stream.readLine();
        if (row.isEmpty())
            continue;
        const auto fields = row.split(u'\t');
        if (fields.size() != 3 || fields[0].isEmpty() || fields[1].isEmpty() || fields[2].isEmpty()) {
            errors << QStringLiteral("词表第 %1 行格式错误").arg(line);
            continue;
        }
        if (keys.contains(fields[0]))
            errors << QStringLiteral("词表第 %1 行重复 ").arg(line) + fields[0];
        keys.insert(fields[0]);
        check(fields[0], fields[1], fields[2]);
        check(fields[0] + "。", fields[1] + "。", fields[2]);
        check(" \t“" + fields[0] + "？！”\r\n", " \t“" + fields[1] + "？！”\r\n", fields[2]);
    }
    if (keys.isEmpty() || engine.size() != keys.size())
        errors << QStringLiteral("词表有 %1 个词头，引擎载入 %2 条").arg(keys.size()).arg(engine.size());
    if (engine.load(":/dialect/not-a-real-table.tsv") || engine.size() != keys.size())
        errors << QStringLiteral("加载不存在的词表时应保留原词表");
    const QByteArray header = "mandarin\tdialect\tsource\n";
    for (const auto &invalid : {header + "a\tb\ts\na\tc\ts\n", header + "a\tb\n", header + "a\tb\t \n",
                                header + "a\tb\ts\textra\n"}) {
        QTemporaryFile fixture;
        if (!fixture.open() || fixture.write(invalid) != invalid.size()) {
            errors << "无法创建词表测试文件";
            continue;
        }
        fixture.close();
        if (engine.load(fixture.fileName()) || engine.size() != keys.size())
            errors << "格式有误或词头重复时应拒绝整表并保留原词表";
    }
    const auto messages = DialectPrompt::request("你吃过饭了吗？", {}).value("messages").toArray();
    if (messages.isEmpty())
        errors << "无法从内置词表组装模型参考资料";
    else {
        const auto context = messages.first().toObject()["content"].toString();
        for (const auto &row : readPhrases(path)) {
            if (!context.contains(row.mandarin + " → " + row.dialect))
                errors << "模型参考资料缺少 " + row.mandarin;
        }
    }

    // Independent expectations pin several important examples even if the
    // table itself is changed. Aliases must not claim the source of a quote.
    check("你吃过饭了吗？", "你个曾吃饭啊？", "市志 2031");
    check("天哪，又下雨了！", "么得命哦，又落雨捏！", "海陵调查 例9");
    check("你吃饭了吗", "你个曾吃饭啊", "口语拟写");
    check("吃过饭没?", "你个曾吃饭啊?", "口语拟写");
    check("你吃饭吗", "你个吃饭啊", "口语拟写");
    check("她吃晚饭了没有", "她个曾吃夜饭啊", "口语拟写");
    check("天呐！又下雨了", "么得命哦！又落雨捏", "口语拟写", 2);
    check("天啊！又下雨了", "么得命哦！又落雨捏", "口语拟写", 2);
    check("怎么还不回家？", "怎啊还不家去啊？", "口语拟写");
    check("你把碗洗一下", "你马碗洗下子啊", "口语拟写");
    check("你明天回家吗", "你明朝个家去啊", "口语拟写");
    check("她从哪里来", "她走哪块来啊", "口语拟写");
    check("他啥时候走", "他什呢时候走啊", "口语拟写");
    check("你想喝啥", "你想喝什呢", "口语拟写");
    check("皱眉头", "肐揪眉头", "局部换词");
    check("别皱着眉头夹菜", "别肐揪着眉头搛菜", "局部换词", 2);
    check("Hi @小王， 你吃饭了吗？😊\r\n\t回家！  ", "Hi @小王， 你个曾吃饭啊？😊\r\n\t家去！  ",
          "口语拟写", 2);
    check("https://example.org/回家?x=今天，夹菜", "https://example.org/回家?x=今天，搛菜", "兴化词例");
    check("🍚 12:30 夹菜 🍚", "🍚 12:30 搛菜 🍚", "兴化词例");
    for (const auto &s : QStringList{"", "  \t\r\n", "加菜", "再加菜吧", "回家乡", "回归家庭",
                                     "Test_123 🤝", "你个曾吃饭啊", "example.org/回家", "#今天回家#",
                                     "@今天 ＠回家 www.example.org/夹菜", "https://a.cn/皱眉头"})
        check(s, s, "暂无匹配", 0);

    engine.setPersonal({{"回家", "归去"},
                        {"回家吃饭", "归去开饭"},
                        {"归去", "二次匹配"},
                        {"你吃过饭了吗", "饭吃过啦"},
                        {"", "无效"},
                        {"空词", "   "}});
    check("你吃过饭了吗？", "饭吃过啦？", "我的说法");
    check("快回家吃饭呀", "快归去开饭呀", "我的说法");
    check("回家，回家", "归去，归去", "我的说法", 2);
    check("夹菜，回家", "搛菜，归去", "我的说法", 2);
    check("空词", "空词", "暂无匹配", 0);
    check("@回家 https://a.cn/回家 回家", "@回家 https://a.cn/回家 归去", "我的说法");
    engine.setPersonal({});
    check("回家", "家去", "市志 2031");
    check("你吃过饭了吗", "你个曾吃饭啊", "市志 2031");
    return errors;
}
