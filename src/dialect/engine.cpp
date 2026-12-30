#include "engine.h"

#include "phrasetable.h"
#include <QRegularExpression>
#include <algorithm>

bool Engine::load(const QString &fileName)
{
    const auto rows = readPhrases(fileName);
    if (rows.isEmpty())
        return false;
    QHash<QString, Conversion> phrases;
    for (const auto &row : rows) {
        phrases.insert(row.mandarin, Conversion{row.dialect, row.source, 1});
    }
    m_phrases.swap(phrases);
    return true;
}

void Engine::setPersonal(const QMap<QString, QString> &items)
{
    m_personal.clear();
    m_byFirst.clear();
    for (auto it = items.cbegin(); it != items.cend(); ++it) {
        if (it.key().trimmed().isEmpty() || it.value().trimmed().isEmpty())
            continue;
        m_personal.insert(it.key(), it.value());
        m_byFirst[it.key().front()].append(it.key());
    }
    for (auto &keys : m_byFirst)
        std::sort(keys.begin(), keys.end(),
                  [](const QString &a, const QString &b) { return a.size() > b.size(); });
}

// Only assign a documentary source to an exact TSV match. These templates
// model whole clauses, so a question particle cannot leak into a statement.
static QString everyday(const QString &s)
{
    using namespace Qt::StringLiterals;
    static const QHash<QString, QString> variants = {{"天哪", "么得命哦"},
                                                     {"天啊", "么得命哦"},
                                                     {"天呐", "么得命哦"},
                                                     {"我的天", "么得命哦"},
                                                     {"我的天哪", "么得命哦"},
                                                     {"吓死我了", "吓煞我啊"},
                                                     {"下雨了", "落雨捏"},
                                                     {"又开始下雨了", "又落雨捏"},
                                                     {"我马上到", "我跟脚就来"},
                                                     {"我马上就到", "我跟脚就来"},
                                                     {"马上就到", "跟脚就来"},
                                                     {"我先回去了", "我先家去啦"},
                                                     {"我们回家吧", "我奈家去吧"},
                                                     {"吃完饭就回家", "吃嘎饭就家去"},
                                                     {"回家吃饭", "家去吃饭"},
                                                     {"我还没吃", "我还不曾吃"},
                                                     {"我还没吃过饭", "我还不曾吃饭"},
                                                     {"我吃饱了", "我吃嘎个饱"},
                                                     {"晚饭吃什么", "夜饭吃什呢"},
                                                     {"别着急", "不要急噢"},
                                                     {"别急", "不要急噢"},
                                                     {"你别急", "你不要急噢"},
                                                     {"我好想你", "我想你想儿啊么得命"},
                                                     {"我好喜欢你", "我蛮欢喜你的"},
                                                     {"累死我了", "累得没得命"},
                                                     {"我累死了", "我累得没得命"},
                                                     {"给我倒一杯水", "倒杯茶我"},
                                                     {"给我一杯水", "把杯茶我"},
                                                     {"给孩子夹菜", "搛菜给伢儿吃"},
                                                     {"给小孩夹点菜", "搛点菜给伢儿吃"},
                                                     {"你在说啥", "你在说什呢"},
                                                     {"你说啥", "你说什呢"},
                                                     {"你怎么知道", "你怎啊晓得的"},
                                                     {"你叫啥名字", "你叫什呢名字"},
                                                     {"你找谁啊", "你找哪个啊"},
                                                     {"谁啊", "哪个啊"},
                                                     {"怎么回事", "怎啊回事"},
                                                     {"怎么办", "怎啊办"},
                                                     {"早点回来", "早点家来"},
                                                     {"我回来了", "我家来啦"},
                                                     {"你回来了", "你家来啦"},
                                                     {"你到家了吗", "你个到家啊"},
                                                     {"到家了吗", "你个到家啊"},
                                                     {"我开玩笑呢", "我说嘎耍子的"}};
    if (auto it = variants.constFind(s); it != variants.cend())
        return it.value();

    static const QRegularExpression meal(
        uR"(^(你|他|她)?吃(过|完)?(早饭|午饭|中饭|晚饭|饭)?(了?[吗么]|了?没(?:有)?|了吗呀)$)"_s);
    static const QRegularExpression home(uR"(^(你|他|她)?(?:怎么|咋)还(不|没(?:有)?)回家[呢呀啊]?$)"_s);
    static const QRegularExpression dishes(
        uR"(^(你)?(帮我)?把碗洗(?:一下子?|一洗|下|了)(?:吧|啊|呀)?$)"_s);
    static const QRegularExpression where(
        uR"(^(你|他|她)?(在|去|要去|想去|从)(?:哪儿?|哪里)(了|来)?[啊呀呢]?$)"_s);
    static const QRegularExpression question(
        uR"(^(你|他|她)?(今天|明天|今晚|现在)?(回家|回来|去|去洗碗|去吃饭|来|忙|有空|在家|想回家|吃晚饭|下雨|要下雨|喜欢吃鱼|喜欢我)(?:吗|么)$)"_s);
    static const QRegularExpression when(
        uR"(^(你|他|她)?(?:什么时候|啥时候|几时)(回来|回家|去|来|走|吃饭|到)[啊呢呀]?$)"_s);
    static const QRegularExpression what(
        uR"(^(你|他|她|我们)?(今天|明天|今晚|今天晚上|明天晚上)?(想|要|喜欢|在)?(吃|喝|说|做|干|买|看)(?:什么|啥)(?:呢|呀|啊)?$)"_s);
    static const QHash<QString, QString> words = {
        {"今天", "今朝"},         {"明天", "明朝"},     {"今晚", "今朝晚上"}, {"今天晚上", "今朝晚上"},
        {"明天晚上", "明朝晚上"}, {"回家", "家去"},     {"回来", "家来"},     {"下雨", "落雨"},
        {"要下雨", "要落雨"},     {"吃晚饭", "吃夜饭"}, {"想回家", "想家去"}, {"喜欢吃鱼", "欢喜吃鱼"},
        {"喜欢我", "欢喜我"},     {"喜欢", "欢喜"},     {"晚饭", "夜饭"},     {"午饭", "中饭"},
        {"我们", "我奈"},         {"干", "做"}};
    const auto word = [](const QString &key) { return words.value(key, key); };
    if (auto m = meal.match(s); m.hasMatch()) {
        const bool past =
            !m.captured(2).isEmpty() || m.captured(4).contains(u'了') || m.captured(4).contains(u'没');
        const auto food = m.captured(3).isEmpty() && past ? QStringLiteral("饭") : word(m.captured(3));
        return (m.captured(1).isEmpty() ? QStringLiteral("你") : m.captured(1)) +
               (past ? "个曾吃" : "个吃") + food + "啊";
    }
    if (auto m = home.match(s); m.hasMatch())
        return m.captured(1) + "怎啊还" + (m.captured(2) == "不" ? "不" : "不曾") + "家去啊";
    if (auto m = dishes.match(s); m.hasMatch())
        return m.captured(1) + (m.captured(2).isEmpty() ? "" : "同我") + "马碗洗下子啊";
    if (auto m = where.match(s); m.hasMatch()) {
        const QString who = m.captured(1), verb = m.captured(2), tail = m.captured(3);
        if (verb == "在" && tail.isEmpty())
            return who + "在哪块啊";
        if (verb == "从" && tail == "来")
            return who + "走哪块来啊";
        if (verb.endsWith(u'去') && tail != "来")
            return who + verb.chopped(1) + "上哪块去" + tail;
    }
    if (auto m = question.match(s); m.hasMatch())
        return m.captured(1) + word(m.captured(2)) + "个" + word(m.captured(3)) + "啊";
    if (auto m = when.match(s); m.hasMatch())
        return m.captured(1) + "什呢时候" + word(m.captured(2)) + "啊";
    if (auto m = what.match(s); m.hasMatch())
        return word(m.captured(1)) + word(m.captured(2)) + word(m.captured(3)) + word(m.captured(4)) +
               "什呢";
    return {};
}

// Scan the original once, longest first. Never rewrite the output of a rule.
static Conversion localWords(const QString &s)
{
    static const QMap<QString, QString> lexicon = {{"皱着眉头", "肐揪着眉头"},
                                                   {"皱起眉头", "肐揪起眉头"},
                                                   {"皱眉头", "肐揪眉头"},
                                                   {"皱眉", "肐揪眉"},
                                                   {"夹菜", "搛菜"},
                                                   {"夹点菜", "搛点菜"},
                                                   {"夹一点菜", "搛一点菜"},
                                                   {"夹一筷子菜", "搛一筷子菜"},
                                                   {"夹块鱼", "搛块鱼"},
                                                   {"夹块肉", "搛块肉"},
                                                   {"夹一块鱼", "搛一块鱼"},
                                                   {"夹一块肉", "搛一块肉"},
                                                   {"吃完饭", "吃嘎饭"},
                                                   {"晚饭", "夜饭"},
                                                   {"饭粒", "米糂儿"},
                                                   {"回家", "家去"},
                                                   {"散散步", "踱一踱"},
                                                   {"聊聊天", "搭个呱儿"},
                                                   {"什么时候", "什呢时候"},
                                                   {"啥时候", "什呢时候"},
                                                   {"什么", "什呢"},
                                                   {"怎么", "怎啊"},
                                                   {"哪里", "哪块"},
                                                   {"哪儿", "哪块"},
                                                   {"这里", "这块"},
                                                   {"这儿", "这块"},
                                                   {"那里", "那块"},
                                                   {"那儿", "那块"},
                                                   {"今天", "今朝"},
                                                   {"明天", "明朝"},
                                                   {"我们", "我奈"},
                                                   {"一起", "做块儿"},
                                                   {"不知道", "不晓得"},
                                                   {"知道", "晓得"},
                                                   {"喜欢", "欢喜"},
                                                   {"小孩子", "伢儿"},
                                                   {"孩子", "伢儿"},
                                                   {"小孩", "伢儿"},
                                                   {"外面", "外头"},
                                                   {"下雨了", "落雨捏"},
                                                   {"下雨", "落雨"},
                                                   {"还没有吃饭", "还不曾吃饭"},
                                                   {"还没吃饭", "还不曾吃饭"},
                                                   {"还没回家", "还不曾家去"},
                                                   {"还没有回家", "还不曾家去"}};
    static const auto byFirst = [] {
        QHash<QChar, QStringList> groups;
        for (auto it = lexicon.cbegin(); it != lexicon.cend(); ++it)
            groups[it.key().front()].prepend(it.key()); // reverse lexical order puts extensions first
        return groups;
    }();
    Conversion result{s, "局部换词", 0};
    QString out;
    for (qsizetype pos = 0; pos < s.size();) {
        const auto rest = QStringView(s).sliced(pos);
        const auto it = byFirst.constFind(s.at(pos));
        qsizetype len = 0;
        if (it != byFirst.cend()) {
            for (const auto &key : it.value()) {
                if (!rest.startsWith(key))
                    continue;
                if (key == "回家" && (rest.startsWith(u"回家乡") || rest.startsWith(u"回家庭")))
                    continue;
                if (key == "明天" && pos && s.at(pos - 1) == u'说')
                    continue;
                out += lexicon.value(key);
                len = key.size();
                ++result.hits;
                break;
            }
        }
        if (len)
            pos += len;
        else
            out += s.at(pos++);
    }
    result.text = out;
    return result;
}

Conversion Engine::convert(const QString &input) const
{
    Conversion result;
    result.text.reserve(input.size());
    const auto append = [&](const Conversion &part) {
        result.text += part.text;
        if (!part.hits)
            return;
        if (!result.hits || part.source == "我的说法")
            result.source = part.source;
        else if (result.source != part.source && result.source != "我的说法")
            result.source = "口语拟写";
        result.hits += part.hits;
    };
    const auto ordinary = [&](const QString &piece) {
        if (piece.isEmpty())
            return;
        // A complete example may contain internal punctuation. Preserve any
        // outer whitespace, quotes, emoji or trailing punctuation verbatim.
        // Use Script, not Script_Extensions: the latter includes 。 and 、.
        static const QRegularExpression han(QStringLiteral(R"(\p{sc:Han}+)"));
        auto runs = han.globalMatch(piece);
        qsizetype start = -1, end = 0;
        while (runs.hasNext()) {
            const auto m = runs.next();
            if (start < 0)
                start = m.capturedStart();
            end = m.capturedEnd();
        }
        if (start >= 0) {
            const auto match = m_phrases.constFind(piece.mid(start, end - start));
            if (match != m_phrases.cend()) {
                result.text += piece.left(start);
                append(match.value());
                result.text += piece.mid(end);
                return;
            }
        }
        qsizetype pos = 0;
        runs = han.globalMatch(piece);
        while (runs.hasNext()) {
            const auto m = runs.next();
            result.text += piece.mid(pos, m.capturedStart() - pos);
            const auto text = m.captured();
            if (auto it = m_phrases.constFind(text); it != m_phrases.cend())
                append(it.value());
            else if (auto draft = everyday(text); !draft.isEmpty())
                append({draft, "口语拟写", 1});
            else
                append(localWords(text));
            pos = m.capturedEnd();
        }
        result.text += piece.mid(pos);
    };
    const auto editable = [&](const QString &piece) {
        if (m_personal.isEmpty()) {
            ordinary(piece);
            return;
        }
        qsizetype start = 0;
        for (qsizetype pos = 0; pos < piece.size();) {
            auto it = m_byFirst.constFind(piece.at(pos));
            qsizetype len = 0;
            if (it != m_byFirst.cend()) {
                for (const auto &key : it.value()) {
                    if (!QStringView(piece).sliced(pos).startsWith(key))
                        continue;
                    ordinary(piece.mid(start, pos - start));
                    const auto replacement = m_personal.value(key);
                    append({replacement, "我的说法", replacement == key ? 0 : 1});
                    len = key.size();
                    start = pos + len;
                    break;
                }
            }
            pos += len ? len : 1;
        }
        ordinary(piece.mid(start));
    };

    static const QRegularExpression protectedText(
        QStringLiteral(
            R"((?:[a-z][a-z0-9+.-]*://|www\.|(?:[a-z0-9-]+\.)+[a-z]{2,}/)[^\s，。！？；、“”‘’（）《》<>]+|[\w.+-]*[@＠][\p{L}\p{N}_.-]+|#[^#\r\n]+#)"),
        QRegularExpression::CaseInsensitiveOption);
    auto matches = protectedText.globalMatch(input);
    qsizetype pos = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        editable(input.mid(pos, match.capturedStart() - pos));
        result.text += match.captured();
        pos = match.capturedEnd();
    }
    editable(input.mid(pos));
    if (result.hits == 0 || result.text == input) {
        result.source = "暂无匹配";
        result.hits = 0;
    }
    return result;
}
