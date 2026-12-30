// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/panel.h"
#include "dialect/phrasetable.h"
#include <QtWidgets>
#include <QSaveFile>

namespace
{
constexpr int Limit = 1200;
QPushButton *button(const QString &s, const char *name = "sub")
{
    auto b = new QPushButton(s);
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    return b;
}
QLabel *label(const QString &s, const char *name = "muted")
{
    auto l = new QLabel(s);
    l->setObjectName(name);
    l->setTextFormat(Qt::PlainText);
    return l;
}

// A line drawing of a waterside pavilion, kept inside the masthead.
class River : public QWidget
{
  public:
    River()
    {
        setMinimumWidth(100);
        setFixedHeight(70);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate((width() - 180) / 2., 0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#e7a184"));
        p.drawEllipse(QPointF(124, 26), 11, 11);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#b7ccc1"), 1.1));
        QPainterPath hill;
        hill.moveTo(5, 51);
        hill.cubicTo(29, 51, 26, 39, 45, 43);
        hill.cubicTo(71, 49, 74, 36, 97, 39);
        hill.cubicTo(121, 42, 126, 31, 146, 43);
        hill.cubicTo(158, 51, 167, 48, 178, 50);
        p.drawPath(hill);
        p.setPen(QPen(QColor("#5d9183"), 1.35, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(84, 6, 84, 14);
        for (int i = 0; i < 3; i++) {
            int w = 12 + i * 4, y = 20 + i * 11;
            p.setBrush(QColor("#e2eee5"));
            QPainterPath roof;
            roof.moveTo(84 - w - 4, y - 2);
            roof.quadTo(84 - w + 2, y + 1, 84, y - 8);
            roof.quadTo(84 + w - 2, y + 1, 84 + w + 4, y - 2);
            roof.lineTo(84 + w, y + 1);
            roof.lineTo(84 - w, y + 1);
            roof.closeSubpath();
            p.drawPath(roof);
            p.drawRect(QRectF(84 - w + 5, y + 1, 2 * w - 10, 9));
            p.drawLine(80, y + 2, 80, y + 9);
            p.drawLine(88, y + 2, 88, y + 9);
        }
        p.drawLine(30, 52, 146, 52);
        p.setPen(QPen(QColor("#94b7a9"), 1.15));
        p.drawLine(11, 56, 58, 56);
        p.drawLine(65, 56, 115, 56);
        p.drawLine(124, 56, 167, 56);
        p.drawLine(53, 60, 83, 60);
        p.drawLine(98, 61, 126, 61);
        p.drawLine(74, 65, 104, 65);
        p.drawLine(37, 23, 41, 25);
        p.drawLine(41, 25, 45, 22);
        p.drawLine(47, 18, 50, 20);
        p.drawLine(50, 20, 54, 18);
    }
};

const char *panelStyle = R"qss(
QWidget { color:#183f3b; font-family:"Microsoft YaHei UI"; font-size:14px; }
QWidget#main,QDialog {background:#f7f7f1;}
QLabel {background:transparent;}
QLabel#brand {font-family:"SimSun";font-weight:bold;font-size:32px;color:#143e38;}
QLabel#place {font-size:14px;font-weight:600;}
QLabel#muted {font-size:13px;color:#5a746e;}
QLabel#mark {font-size:13px;color:#a34e32;font-weight:600;}
QLabel#title {font-size:16px;color:#204c43;font-weight:600;}
QLabel#tag {font-size:12px;color:#2c685d;background:#d8ebe0;padding:3px 9px;border-radius:5px;}
QLabel#key {font-weight:600;background:white;border:1px solid #c8d7cf;border-radius:6px;padding:4px 9px;}
QFrame#paper {background:white;border:1px solid #d7dfd8;border-radius:16px;}
QFrame#reply {background:#e9f3eb;border:1px solid #cadfd2;border-radius:16px;}
QPlainTextEdit {border:none;background:transparent;font-size:20px;color:#1e3835;
selection-color:white;selection-background-color:#287461;padding:0;}
QPlainTextEdit#dialect {font-size:23px;font-weight:600;color:#134f42;}
QPushButton {border:1px solid transparent;border-radius:8px;background:transparent;padding:6px 9px;}
QPushButton:hover {background:#e3ece4;}
QPushButton:pressed {background:#c6decf;}
QPushButton:disabled {color:#8a9c95;}
QPushButton:focus {border-color:#538776;}
QPushButton#chip {background:#fff;border:1px solid #d6e1d9;color:#345b51;font-size:13px;padding:5px 11px;}
QPushButton#chip:hover {background:#e7f0e9;border-color:#8aa99c;}
QPushButton#solid {background:#135e50;color:white;font-weight:600;padding:8px 19px;}
QPushButton#solid:hover {background:#0b4e41;}
QPushButton#solid:pressed {background:#083d35;}
QPushButton#solid:disabled {background:#a8c3b7;color:#f4f7f4;}
QPushButton#cloud {background:#215579;color:white;font-weight:600;padding:8px 15px;}
QPushButton#cloud:hover {background:#164664;}
QPushButton#cloud:disabled {background:#9cabb6;color:white;}
QPushButton#local {background:#e8f1e9;color:#145344;font-weight:600;padding:8px 12px;}
QPushButton#local:hover {background:#d7eae0;}
QPushButton#local:disabled {color:#91a69e;}
QPushButton#edit {font-size:13px;color:#226454;}
QPushButton#danger {color:#9d3a2b;}
QPlainTextEdit#field, QLineEdit {background:#fff;border:1px solid #c9d9cf;border-radius:9px;padding:8px;font-size:16px;}
QPlainTextEdit#field:focus,QLineEdit:focus {border-color:#247560;}
QTableWidget {background:white;border:1px solid #d6dfd6;alternate-background-color:#f6f9f5;selection-background-color:#d6ebe1;selection-color:#133f34;}
QHeaderView::section {border:0px;background:#e1eee6;color:#305449;padding:7px;font-weight:bold;}
QMenu {background:#fff;padding:6px;border:1px solid #bfcfc8;}
QMenu::item {padding:6px 18px;}
QMenu::item:selected {background:#d9ede4;}
)qss";
} // namespace
Panel::Panel(Engine &engine, const QString &personalFile)
    : m_engine(engine), file(personalFile),
      settingsPath(QFileInfo(personalFile).dir().filePath("xiangyin.ini"))
{
    setObjectName("main");
    setWindowTitle("乡音 · 泰州话转换");
    setStyleSheet(QString::fromUtf8(panelStyle));
    resize(754, 668);
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(26, 13, 26, 17);
    root->setSpacing(13);
    auto head = new QHBoxLayout;
    head->setSpacing(10);
    auto seal = label("");
    seal->setPixmap(windowIcon().pixmap(43, 43));
    head->addWidget(seal);
    head->addWidget(label("乡音", "brand"));
    head->addSpacing(3);
    head->addWidget(label("泰州话  /  模型对照", "muted"));
    head->addWidget(new River, 1);
    auto blind = button("盲选试读", "chip");
    head->addWidget(blind);
    connect(blind, &QPushButton::clicked, this, &Panel::openBlindTest);
    book = button("我的词库", "chip");
    head->addWidget(book);
    connect(book, &QPushButton::clicked, this, [this] { openBook(); });
    configureApi = button("API 设置", "chip");
    head->addWidget(configureApi);
    connect(configureApi, &QPushButton::clicked, this, [this] { apiSettings(); });
    root->addLayout(head);

    auto *paper = new QFrame;
    paper->setObjectName("paper");
    auto p = new QVBoxLayout(paper);
    p->setContentsMargins(19, 13, 15, 13);
    p->setSpacing(6);
    auto upper = new QHBoxLayout;
    upper->addWidget(label("普通话", "title"));
    upper->addStretch();
    counter = label("");
    upper->addWidget(counter);
    auto reset = button("清空", "edit");
    upper->addWidget(reset);
    p->addLayout(upper);
    m_input = new QPlainTextEdit;
    m_input->setAccessibleName("普通话原文");
    m_input->setPlaceholderText("写一句想说的话，也可以粘贴一段文字…");
    m_input->setTabChangesFocus(true);
    m_input->setMinimumHeight(66);
    p->addWidget(m_input, 1);
    auto tools = new QHBoxLayout;
    modelStatus = label("词表即时预览，千问参考方言资料改写");
    modelStatus->setWordWrap(true);
    modelStatus->setMinimumWidth(160);
    tools->addWidget(modelStatus, 1);
    ask = button("本机千问 4B", "local");
    ask->setAccessibleName("用本地千问转换");
    ask->setToolTip("Ctrl + Enter · 在本机运行，不上传原文");
    tools->addWidget(ask);
    askCloud = button("Codex 订阅", "local");
    askCloud->setAccessibleName("发送给 Codex 订阅的 GPT-6.3 Astra");
    askCloud->setToolTip("使用 Codex 订阅发送当前原文和公开资料。个人词库留在本机。");
    tools->addWidget(askCloud);
    askApi = button("我的 API", "cloud");
    askApi->setAccessibleName("使用自己的 API 改写");
    tools->addWidget(askApi);
    connect(askApi, &QPushButton::clicked, this, &Panel::translateApi);
    connect(askCloud, &QPushButton::clicked, this, [this] { translateCloud(); });
    p->addLayout(tools);
    connect(ask, &QPushButton::clicked, this, [this] { translate(); });
    auto submit = new QShortcut(QKeySequence("Ctrl+Return"), this);
    submit->setContext(Qt::WindowShortcut);
    connect(submit, &QShortcut::activated, this, [this] {
        if (!busy())
            translate();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        m_input->clear();
        m_input->setFocus();
    });
    root->addWidget(paper, 9);

    auto samples = new QHBoxLayout;
    samples->setSpacing(7);
    samples->addWidget(label("试一句"));
    samples->addSpacing(3);
    const QList<QPair<QString, QString>> examples = {
        {"下班碰面", "你明天几点下班？我想去你家坐坐，顺便把书还给你。"},
        {"吃饭了吗", "你吃过饭了吗？"},
        {"又下雨了", "天哪，又下雨了！"},
        {"想你了", "她特别想你。"},
        {"洗碗", "你把碗洗一下。"},
        {"回家", "你今天回家吗？"}};
    for (const auto &it : examples) {
        auto b = button(it.first, "chip");
        b->setToolTip(it.second);
        samples->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, s = it.second] { setInput(s); });
    }
    samples->addStretch();
    root->addLayout(samples);

    auto reply = new QFrame;
    reply->setObjectName("reply");
    auto out = new QVBoxLayout(reply);
    out->setContentsMargins(19, 16, 19, 15);
    out->setSpacing(8);
    auto top = new QHBoxLayout;
    top->addWidget(label("泰州话", "title"));
    top->addSpacing(5);
    source = label("", "tag");
    top->addWidget(source);
    top->addStretch();
    switchModel = button("看千问结果", "chip");
    top->addWidget(switchModel);
    switchModel->setAccessibleName("切换千问和 GPT 结果");
    connect(switchModel, &QPushButton::clicked, this, [this] {
        showCloud = !showCloud;
        showModel = true;
        refresh();
    });
    compare = button("看词表结果", "chip");
    compare->setAccessibleName("切换词表结果");
    top->addWidget(compare);
    connect(compare, &QPushButton::clicked, this, [this] {
        showModel = !showModel;
        refresh();
    });
    out->addLayout(top);
    m_output = new QPlainTextEdit;
    m_output->setObjectName("dialect");
    m_output->setAccessibleName("泰州话建议写法");
    m_output->setMinimumHeight(68);
    m_output->setReadOnly(true);
    m_output->setTabChangesFocus(true);
    m_output->setPlaceholderText("转换结果会显示在这里");
    out->addWidget(m_output, 1);
    auto bottom = new QHBoxLayout;
    hint = label("");
    bottom->addWidget(hint, 1);
    edit = button("我家这么说", "edit");
    edit->setToolTip("修改并加入本机词库");
    copy = button("复制泰州话", "solid");
    bottom->addWidget(edit);
    bottom->addWidget(copy);
    out->addLayout(bottom);
    root->addWidget(reply, 11);
    auto footer = new QHBoxLayout;
    footer->setSpacing(8);
    footer->addWidget(label("选中文字"));
    modelKeyLabel = label("Alt + Q", "key");
    footer->addWidget(modelKeyLabel);
    footer->addWidget(label("千问预览"));
    footer->addSpacing(7);
    hotkey = label("Alt + T", "key");
    footer->addWidget(hotkey);
    auto quick = label("词表原地替换");
    quick->setToolTip("60 秒内在原输入框选中完整结果，再按一次还原");
    footer->addWidget(quick);
    footer->addStretch();
    auto tray = button("收起到托盘", "edit");
    footer->addWidget(tray);
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        tray->hide();
    root->addLayout(footer);
    connect(tray, &QPushButton::clicked, this, [this] {
        if (minimize)
            minimize();
    });
    connect(m_input, &QPlainTextEdit::textChanged, this, [this] {
        clearModelResult();
        refresh();
    });
    connect(&model, &LocalModel::progress, this, [this](const QString &s) {
        status = s;
        refresh();
    });
    connect(&model, &LocalModel::completed, this, [this](const QString &text, const QString &error) {
        if (!text.isEmpty()) {
            answer = text;
            showModel = true;
            showCloud = false;
            sampleLocal = false;
        }
        errorText = error;
        status.clear();
        refresh();
    });
    connect(&codex, &CodexModel::progress, this, [this](const QString &s) {
        status = s;
        refresh();
    });
    connect(&api, &ApiModel::progress, this, [this](const QString &s) {
        status = s;
        refresh();
    });
    auto cloudDone = [this](const QString &text, const QString &error) {
        if (!text.isEmpty()) {
            apiResultName = sender() == &api ? apiModelName : QString();
            cloudAnswer = text;
            showModel = true;
            showCloud = true;
            sampleCloud = false;
        }
        errorText = error;
        status.clear();
        refresh();
    };
    connect(&codex, &CodexModel::completed, this, cloudDone);
    connect(&api, &ApiModel::completed, this, cloudDone);
    connect(edit, &QPushButton::clicked, this, [this] { changePair(m_input->toPlainText(), result()); });
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(result());
        message("已复制到剪贴板");
    });
    readPersonal();
    setInput("你吃过饭了吗？");
    m_input->selectAll();
}

void Panel::setInput(const QString &text)
{
    m_input->setPlainText(text);
    m_input->moveCursor(QTextCursor::End);
    m_input->setFocus();
}
void Panel::openBlindTest()
{
    // Only the bundled, synthetic comparison page is written here. Never
    // interpolate current selections, personal phrases or model output.
    if (!blindDirectory)
        blindDirectory = std::make_unique<QTemporaryDir>();
    if (!blindDirectory->isValid())
        return message("无法创建临时目录");
    const auto path = blindDirectory->filePath("blind-test.html");
    if (!QFileInfo::exists(path) && !QFile::copy(":/dialect/blind-test.html", path))
        return message("试读页准备失败");
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        message("请从源码的 examples 目录打开试读页");
}
void Panel::showExample()
{
    // The two saved outputs are explicitly labelled. Opening the demo never sends text.
    QFile f(":/dialect/demo.json");
    if (!f.open(QIODevice::ReadOnly) || f.size() > 16000)
        return;
    const auto row = QJsonDocument::fromJson(f.readAll()).object();
    const auto input = row["source"].toString(), a = row["local"].toString(),
               b = row["cloud"].toString();
    if (input.isEmpty() || input.size() > Limit || a.isEmpty() || b.isEmpty())
        return;
    setInput(input);
    answer = a;
    cloudAnswer = b;
    showCloud = showModel = sampleCloud = sampleLocal = true;
    refresh();
    m_input->selectAll();
}
void Panel::showMain()
{
    showNormal();
    raise();
    activateWindow();
    m_input->setFocus();
}
QString Panel::result() const
{
    return m_output->toPlainText();
}
void Panel::hotkeyStatus(const QString &key, const QString &modelKey)
{
    modelKeyLabel->setText(modelKey.isEmpty() ? QString("未注册") : modelKey);
    hotkey->setText(key.isEmpty() ? QString("快捷键冲突") : key);
    if (key.isEmpty())
        hotkey->setToolTip("快捷键已占用，仍可在窗口内转换");
}
void Panel::clearModelResult()
{
    model.cancel();
    codex.cancel();
    api.cancel();
    apiResultName.clear();
    answer.clear();
    cloudAnswer.clear();
    status.clear();
    errorText.clear();
    showModel = false;
    showCloud = false;
    sampleCloud = sampleLocal = false;
}
void Panel::translate()
{
    const auto text = m_input->toPlainText();
    if (codex.busy() || api.busy())
        return;
    if (model.busy()) {
        model.cancel();
        status.clear();
        refresh();
        message("已取消");
        return;
    }
    if (text.trimmed().isEmpty() || text.size() > Limit)
        return;
    errorText.clear();
    model.translate(text, personal);
}
void Panel::translateCloud()
{
    if (model.busy() || api.busy())
        return;
    if (codex.busy()) {
        codex.cancel();
        status.clear();
        refresh();
        message("已停止等待，已发请求可能占用额度");
        return;
    }
    const auto text = m_input->toPlainText();
    if (text.trimmed().isEmpty() || text.size() > Limit)
        return;
    errorText.clear();
    codex.translate(text);
}
void Panel::previewSelection(const QString &text)
{
    if (!text.isEmpty())
        setInput(text);
    showMain();
    if (!busy())
        translate();
}
void Panel::unloadModel()
{
    model.stop();
    if (!codex.busy() && !api.busy())
        status.clear();
    refresh();
    message("千问已卸载，下次转换会重新加载");
}
void Panel::refresh()
{
    const auto s = m_input->toPlainText();
    const bool ok = !s.trimmed().isEmpty() && s.size() <= Limit;
    counter->setText(QString("%1 / %2").arg(s.size()).arg(Limit));
    const auto c = ok ? m_engine.convert(s) : Conversion{};
    auto origin = c.source;
    if (origin.startsWith("市志 "))
        origin = "《泰州市志》第 " + origin.mid(3) + " 页";
    const bool working = busy();
    ask->setEnabled(ok && !codex.busy() && !api.busy());
    askCloud->setEnabled(ok && !model.busy() && !api.busy());
    askApi->setEnabled(ok && !model.busy() && !codex.busy());
    configureApi->setEnabled(!working);
    ask->setText(model.busy() ? "取消生成" : "本机千问 4B");
    askCloud->setText(codex.busy() ? "取消等待" : "Codex 订阅");
    askApi->setText(api.busy() ? "取消等待" : apiHost.isEmpty() ? "配置 API" : "我的 API");
    askApi->setToolTip(apiHost.isEmpty() ? "填写自己的模型与密钥"
                                         : "发送至 " + apiHost + " · " + apiModelName + "，可能计费");
    const QString cloudLabel = apiResultName.isEmpty() ? "看 GPT 结果" : "看 API 结果";
    compare->setVisible(!answer.isEmpty() || !cloudAnswer.isEmpty());
    compare->setText(showModel ? "看词表结果" : showCloud ? cloudLabel : "看千问结果");
    switchModel->setVisible(!answer.isEmpty() && !cloudAnswer.isEmpty());
    switchModel->setText(showCloud ? "看千问结果" : cloudLabel);
    const auto info =
        apiHost.isEmpty()
            ? QString("离线预览 · 点击 Codex 会上传原文并使用订阅")
            : QString("云端会发送原文 · 我的 API 可能计费\n%1")
                  .arg(modelStatus->fontMetrics().elidedText(apiHost, Qt::ElideMiddle, 210));
    modelStatus->setText(working ? status : !errorText.isEmpty() ? errorText : info);
    modelStatus->setStyleSheet(errorText.isEmpty() ? "" : "color:#a34e32;");
    if (showModel)
        origin = !showCloud ? "千问 4B · 本机"
                 : apiResultName.isEmpty()
                     ? "GPT-6.3 Astra · Codex"
                     : "API · " + source->fontMetrics().elidedText(apiResultName, Qt::ElideRight, 190);
    if (showModel && (showCloud ? sampleCloud : sampleLocal))
        origin += " · 实测样例";
    source->setVisible(ok);
    source->setText(origin);
    const auto result = showModel ? (showCloud ? cloudAnswer : answer) : c.text;
    m_output->setPlainText(result);
    edit->setEnabled(ok && !working);
    copy->setEnabled(ok && !working && (showModel || result != s));
    if (s.size() > Limit)
        hint->setText("这段太长，请分段输入");
    else if (!ok)
        hint->setText("输入时自动转换");
    else if (working)
        hint->setText("保留已有结果，修改原文可取消");
    else if (showModel)
        hint->setText(result == s ? "模型保留了原文" : "发之前核对人名、语气和意思");
    else if (c.text == s)
        hint->setText("词表没匹配到，可选择模型改写");
    else if (c.source.contains("拟写"))
        hint->setText("拟写供参考，可按家里的习惯修改");
    else
        hint->setText("可按家里的习惯修改写法");
}
void Panel::message(const QString &text)
{
    hint->setText(text);
    QTimer::singleShot(2300, this, [this, text] {
        if (hint->text() == text)
            refresh();
    });
}
void Panel::readPersonal()
{
    QFile f(file);
    if (f.exists()) {
        if (!f.open(QIODevice::ReadOnly) || f.size() > 4000000) {
            file.clear();
        } else {
            auto doc = QJsonDocument::fromJson(f.readAll());
            if (!doc.isObject())
                file.clear();
            const auto obj = doc.object();
            for (auto it = obj.begin(); it != obj.end(); ++it)
                if (!it.key().trimmed().isEmpty() && it.value().isString() &&
                    !it.value().toString().trimmed().isEmpty())
                    personal.insert(it.key(), it.value().toString());
        }
    }
    m_engine.setPersonal(personal);
}
bool Panel::updatePersonal(const QString &key, const QString &value)
{
    auto entries = personal;
    if (value.isEmpty())
        entries.remove(key);
    else
        entries[key] = value;
    QJsonObject obj;
    for (auto it = entries.cbegin(); it != entries.cend(); ++it)
        obj.insert(it.key(), it.value());
    QSaveFile f(file);
    auto bytes = QJsonDocument(obj).toJson();
    if (file.isEmpty() || bytes.size() > 4000000 || !f.open(QIODevice::WriteOnly) ||
        f.write(bytes) != bytes.size() || !f.commit()) {
        QMessageBox::warning(this, "词库未保存",
                             "请检查程序目录是否可写、我的说法.json 是否完好。原文件已保留。");
        return false;
    }
    personal = entries;
    m_engine.setPersonal(personal);
    clearModelResult();
    refresh();
    return true;
}
void Panel::changePair(QString key, QString value)
{
    QDialog d(this);
    d.setWindowTitle("我家这么说");
    d.resize(492, 350);
    auto layout = new QVBoxLayout(&d);
    layout->setSpacing(11);
    layout->setContentsMargins(20, 20, 20, 20);
    auto a = new QPlainTextEdit;
    auto b = new QPlainTextEdit;
    for (auto x : {a, b}) {
        x->setObjectName("field");
        x->setTabChangesFocus(true);
    }
    a->setPlainText(key);
    b->setPlainText(value);
    a->setReadOnly(!key.isEmpty());
    layout->addWidget(label("普通话", "title"));
    layout->addWidget(a);
    layout->addWidget(label("我家的说法", "title"));
    layout->addWidget(b);
    auto row = new QHBoxLayout;
    row->addWidget(label("只保存在本机，优先于内置词库"));
    row->addStretch();
    auto cancel = button("取消");
    auto save = button("保存", "solid");
    row->addWidget(cancel);
    row->addWidget(save);
    layout->addLayout(row);
    auto check = [=] {
        const auto x = a->toPlainText().trimmed(), y = b->toPlainText().trimmed();
        save->setEnabled(!x.isEmpty() && !y.isEmpty() && x.size() <= Limit && y.size() <= Limit &&
                         x != y);
    };
    connect(a, &QPlainTextEdit::textChanged, &d, check);
    connect(b, &QPlainTextEdit::textChanged, &d, check);
    check();
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    connect(save, &QPushButton::clicked, &d, [&] {
        auto x = a->toPlainText().trimmed(), y = b->toPlainText().trimmed();
        if (personal.contains(x) && key.isEmpty() &&
            QMessageBox::question(&d, "已有写法", "更新词库里已有的这条写法？") != QMessageBox::Yes)
            return;
        if (updatePersonal(x, y)) {
            d.accept();
            setInput(x);
            message("已记住这句，下次优先用你的写法");
        }
    });
    if (key.isEmpty())
        a->setFocus();
    else {
        b->setFocus();
        b->selectAll();
    }
    d.exec();
}
void Panel::openBook(bool personalOnly)
{
    QDialog d(this);
    d.setWindowTitle("我的词库  ·  乡音");
    d.resize(680, 510);
    auto layout = new QVBoxLayout(&d);
    layout->setContentsMargins(17, 17, 17, 17);
    layout->setSpacing(12);
    auto row = new QHBoxLayout;
    auto search = new QLineEdit;
    search->setClearButtonEnabled(true);
    search->setPlaceholderText("搜索普通话或泰州话");
    auto mine = new QCheckBox("只看我的");
    mine->setChecked(personalOnly);
    auto add = button("添加说法", "solid");
    row->addWidget(search);
    row->addWidget(mine);
    row->addWidget(add);
    layout->addLayout(row);
    auto table = new QTableWidget(0, 3);
    table->setHorizontalHeaderLabels({"普通话", "泰州话", "来源"});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(37);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->setShowGrid(false);
    layout->addWidget(table, 1);
    auto foot = new QHBoxLayout;
    auto count = label("");
    foot->addWidget(count);
    foot->addStretch();
    auto remove = button("删除我的写法", "danger");
    auto change = button("修改写法");
    auto use = button("试用这句", "solid");
    for (auto b : {remove, change, use})
        foot->addWidget(b);
    layout->addLayout(foot);
    auto selected = [&](int col) {
        auto item = table->item(table->currentRow(), col);
        return item ? item->text() : QString();
    };
    auto state = [&] {
        remove->setEnabled(personal.contains(selected(0)));
        change->setEnabled(table->currentRow() >= 0);
        use->setEnabled(change->isEnabled());
    };
    auto refreshList = [&] {
        table->setRowCount(0);
        auto insert = [&](const QString &x, const QString &y, const QString &z) {
            if (!x.contains(search->text()) && !y.contains(search->text()))
                return;
            const int i = table->rowCount();
            table->insertRow(i);
            int col = 0;
            for (const auto &s : {x, y, z}) {
                auto item = new QTableWidgetItem(s);
                item->setToolTip(s.toHtmlEscaped());
                table->setItem(i, col++, item);
            }
        };
        for (auto i = personal.cbegin(); i != personal.cend(); ++i)
            insert(i.key(), i.value(), "我的说法");
        if (!mine->isChecked()) {
            static const auto builtin = readPhrases(":/dialect/phrases.tsv");
            for (const auto &row : builtin) {
                if (!personal.contains(row.mandarin))
                    insert(row.mandarin, row.dialect,
                           row.source.startsWith("市志 ") ? row.source + " 页" : row.source);
            }
        }
        if (table->rowCount())
            table->setCurrentCell(0, 0);
        count->setText(QString("共 %1 条  ·  我的 %2 条").arg(table->rowCount()).arg(personal.size()));
        state();
    };
    connect(table, &QTableWidget::itemSelectionChanged, &d, state);
    connect(search, &QLineEdit::textChanged, &d, refreshList);
    connect(mine, &QCheckBox::toggled, &d, refreshList);
    connect(use, &QPushButton::clicked, &d, [&] {
        setInput(selected(0));
        d.accept();
    });
    connect(table, &QTableWidget::cellDoubleClicked, &d, [&] { use->click(); });
    connect(change, &QPushButton::clicked, &d, [&] {
        changePair(selected(0), selected(1));
        refreshList();
    });
    connect(add, &QPushButton::clicked, &d, [&] {
        changePair({}, {});
        refreshList();
    });
    connect(remove, &QPushButton::clicked, &d, [&] {
        if (QMessageBox::question(&d, "删除写法", "删除这条个人写法？内置说法会保留。") ==
            QMessageBox::Yes) {
            updatePersonal(selected(0), {});
            refreshList();
        }
    });
    refreshList();
    d.exec();
}
