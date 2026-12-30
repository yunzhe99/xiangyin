#pragma once
// Only built in the CONFIG+=smoke test target. Use isolated, synthetic text.
#include "dialect_tests.h"
#include "api_tests.h"
#include "dialect/prompt.h"
#include "app/localmodel.h"
#include "comparisonchecks.h"
#include <QtWidgets>
#include <QProcess>
#include <QTemporaryDir>

inline bool writeReport(const QString &path, const QString &text)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(text.toUtf8()) >= 0;
}
inline int panelTests(QApplication &app, Engine &engine, const QString &folder)
{
    QStringList errors = testEngine();
    errors += testApi();
    QTemporaryDir tmp;
    const QString file = tmp.filePath("我的说法.json");
    if (!tmp.isValid())
        return 2;
    Panel panel(engine, file);
    panel.show();
    app.processEvents();
    if (!panel.grab().save(folder + "/preview.png"))
        errors << "Screenshot";
    if (panel.result() != "你个曾吃饭啊？")
        errors << "Default";
    bool sawWelcome = false;
    QTimer::singleShot(40, &panel, [&] {
        auto dialog = qobject_cast<QDialog *>(app.activeModalWidget());
        if (!dialog)
            return;
        sawWelcome = true;
        if (!dialog->grab().save(folder + "/welcome.png"))
            errors << "Welcome screenshot";
        dialog->reject();
    });
    panel.firstRun();
    if (!sawWelcome)
        errors << "First launch did not prompt";
    QTimer::singleShot(40, &panel, [&] {
        if (auto dialog = qobject_cast<QDialog *>(app.activeModalWidget())) {
            errors << "Welcome repeated";
            dialog->reject();
        }
    });
    panel.firstRun();
    QEventLoop wait;
    QTimer::singleShot(80, &wait, &QEventLoop::quit);
    wait.exec();
    // This target links an in-memory credential store. Saving must not translate.
    QTimer::singleShot(40, &panel, [&] {
        auto dialog = qobject_cast<QDialog *>(app.activeModalWidget());
        if (!dialog)
            return;
        const auto fields = dialog->findChildren<QLineEdit *>();
        if (fields.size() == 3 && fields[2]->echoMode() == QLineEdit::Password) {
            fields[0]->setText("https://example.invalid/v1/chat/completions");
            fields[1]->setText("test-model");
            fields[2]->setText("synthetic-test-key");
            dialog->findChild<QPushButton *>("solid")->click();
        } else {
            errors << "Key field";
        }
        if (dialog->isVisible())
            dialog->reject();
    });
    panel.apiSettings();
    ApiStore::Config stored;
    QString storeError;
    if (!ApiStore::load(stored, storeError) || stored.key != "synthetic-test-key" ||
        panel.result() != "你个曾吃饭啊？")
        errors << "API setup";
    QFile flags(tmp.filePath("xiangyin.ini"));
    if (!flags.open(QIODevice::ReadOnly) || flags.readAll().contains("synthetic-test-key"))
        errors << "Welcome file";
    QTimer::singleShot(40, &panel, [&] {
        auto dialog = qobject_cast<QDialog *>(app.activeModalWidget());
        if (!dialog)
            return;
        const auto fields = dialog->findChildren<QLineEdit *>();
        if (fields.size() != 3 || !fields[2]->text().isEmpty())
            errors << "Stored API key exposed to form";
        QTimer::singleShot(30, &panel, [&] {
            if (auto confirm = qobject_cast<QMessageBox *>(app.activeModalWidget()))
                confirm->button(QMessageBox::Yes)->click();
        });
        dialog->findChild<QPushButton *>("danger")->click();
        if (dialog->isVisible())
            dialog->reject();
    });
    panel.apiSettings();
    if (!ApiStore::load(stored, storeError) || !stored.key.isEmpty())
        errors << "API removal";
    panel.showExample();
    panel.editor()->moveCursor(QTextCursor::End);
    panel.editor()->clearFocus();
    app.processEvents();
    app.processEvents();
    if (panel.result() != "我电脑没得电了，你个能帮我找下子充电器啊？" ||
        !QFile::exists(":/dialect/blind-test.html"))
        errors << "Embedded examples";
    if (!panel.grab().save(folder + "/sample.png"))
        errors << "Sample screenshot";
    const QMap<QString, QString> examples = {{"吃饭了吗", "你个曾吃饭啊？"},
                                             {"又下雨了", "么得命哦，又落雨捏！"},
                                             {"洗碗", "你马碗洗下子啊。"},
                                             {"想你了", "她想你想儿啊么得命。"},
                                             {"回家", "你今朝个家去啊？"}};
    auto chips = panel.findChildren<QPushButton *>("chip");
    int seen = 0;
    for (auto b : chips)
        if (examples.contains(b->text())) {
            ++seen;
            b->click();
            if (panel.result() != examples.value(b->text()))
                errors << b->text() + " = " + panel.result();
        }
    if (seen != 5)
        errors << "Example buttons";
    panel.setInput(QString(1201, u'雨'));
    if (!panel.result().isEmpty())
        errors << "Limit";
    panel.setInput("你吃过饭了吗");
    QTimer::singleShot(30, &panel, [&] {
        auto d = qobject_cast<QDialog *>(app.activeModalWidget());
        if (!d) {
            errors << "Dialog";
            return;
        }
        auto editors = d->findChildren<QPlainTextEdit *>("field");
        if (editors.size() != 2) {
            errors << "Fields";
            d->reject();
            return;
        }
        editors.last()->setPlainText("测试个人说法");
        d->findChild<QPushButton *>("solid")->click();
        if (d->isVisible())
            d->reject();
    });
    panel.changePair("你吃过饭了吗", panel.result());
    if (panel.result() != "测试个人说法")
        errors << "Override";
    Panel again(engine, file);
    if (again.result() != "测试个人说法？")
        errors << "Persistence";
    QTimer::singleShot(50, &panel, [&] {
        auto d = qobject_cast<QDialog *>(app.activeModalWidget());
        if (!d) {
            errors << "Book dialog";
            return;
        }
        auto table = d->findChild<QTableWidget *>();
        if (table->rowCount() != engine.size())
            errors << "List";
        if (!d->grab().save(folder + "/book.png"))
            errors << "Book screenshot";
        d->findChild<QLineEdit *>()->setText("测试个人说法");
        if (table->rowCount() != 1)
            errors << "Search";
        d->findChild<QCheckBox *>()->setChecked(true);
        QTimer::singleShot(30, &panel, [&] {
            if (auto confirm = qobject_cast<QMessageBox *>(app.activeModalWidget()))
                confirm->button(QMessageBox::Yes)->click();
        });
        d->findChild<QPushButton *>("danger")->click();
        if (table->rowCount() != 0)
            errors << "Delete";
        d->reject();
    });
    panel.openBook();
    if (panel.result() != "你个曾吃饭啊")
        errors << "Revert";
    if (!writeReport(folder + "/checks.txt", errors.isEmpty()
                                                 ? "PASS - onboarding, API (simulated), engine, "
                                                   "examples, limit, persistence, search, deletion"
                                                 : errors.join("\n")))
        return 3;
    return errors.isEmpty() ? 0 : 1;
}
inline int desktopTests(QApplication &app, const QString &folder)
{
    QTemporaryDir temp;
    QStringList log;
    auto done = [&](bool ok) {
        log << (ok ? "PASS" : "FAIL");
        writeReport(folder + "/hotkeys.txt", log.join("\n"));
        return ok ? 0 : 1;
    };
    if (!temp.isValid())
        return done(false);
    const bool native = app.arguments().contains("native");
    const bool preview = app.arguments().contains("preview");
    QPlainTextEdit view, second;
    view.setWindowTitle("乡音 · 快捷键自测");
    second.setWindowTitle("乡音 · 切换窗口自测");
    view.setGeometry(100, 150, 430, 120);
    second.setGeometry(100, 320, 430, 120);
    HWND edit = HWND(view.winId()), other = HWND(second.winId());
    HWND field =
        native ? CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOHSCROLL,
                                 0, 0, 400, 90, edit, nullptr, GetModuleHandleW(nullptr), nullptr)
               : edit;
    if (!edit || !other)
        return done(false);
    QProcess host;
    auto channel = temp.filePath("ready");
    host.start(app.applicationFilePath(),
               {"host", QString::number(quintptr(edit)), channel, preview ? "preview" : "quick"});
    auto pump = [&](int t) {
        QEventLoop loop;
        QTimer::singleShot(t, &loop, &QEventLoop::quit);
        loop.exec();
    };
    for (int i = 0; i < 50 && !QFileInfo::exists(channel); ++i)
        pump(50);
    QFile r(channel);
    if (!r.open(QIODevice::ReadOnly)) {
        log << "Host failed";
        return done(false);
    }
    const auto key = QString::fromUtf8(r.readAll());
    log << "Registered " + key;
    if (preview ? (key != "Alt+Q" && key != "Ctrl+Alt+Q") : (key != "Alt+T" && key != "Ctrl+Alt+T"))
        return done(false);
    auto select = [&](const QString &s) {
        view.show();
        view.raise();
        view.activateWindow();
        view.setFocus();
        ShowWindow(edit, SW_SHOW);
        SetForegroundWindow(edit);
        pump(60);
        if (native) {
            SetFocus(field);
            SetWindowTextW(field, reinterpret_cast<const wchar_t *>(s.utf16()));
            SendMessageW(field, EM_SETSEL, 0, -1);
        } else {
            SetFocus(edit);
            view.setPlainText(s);
            view.selectAll();
        }
        pump(50);
    };
    auto current = [&](HWND w) {
        if (w == other)
            return second.toPlainText();
        if (!native)
            return view.toPlainText();
        wchar_t text[2048]{};
        GetWindowTextW(field, text, 2048);
        return QString::fromWCharArray(text);
    };
    auto hit = [&](bool change = false) {
        if (GetForegroundWindow() != edit || GetFocus() != field) {
            log << "Focus unavailable";
            return false;
        }
        for (int k : {VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN, 'T' - 0, 'Q' - 0})
            if (GetAsyncKeyState(k) & 0x8000) {
                log << "Key already pressed";
                return false;
            }
        INPUT inputs[6]{};
        UINT n = 0;
        auto add = [&](WORD k, bool up) {
            auto &a = inputs[n++];
            a.type = INPUT_KEYBOARD;
            a.ki.wVk = k;
            a.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        };
        if (key.startsWith("Ctrl"))
            add(VK_CONTROL, false);
        add(VK_MENU, false);
        add(preview ? 'Q' : 'T', false);
        add(preview ? 'Q' : 'T', true);
        if (change) {
            if (SendInput(n, inputs, sizeof(INPUT)) != n)
                return false;
            pump(90);
            second.show();
            second.activateWindow();
            second.setFocus();
            SetForegroundWindow(other);
            SetFocus(other);
            n = 0;
        }
        add(VK_MENU, true);
        if (key.startsWith("Ctrl"))
            add(VK_CONTROL, true);
        if (SendInput(n, inputs, sizeof(INPUT)) != n)
            return false;
        if (change && GetFocus() != other)
            return false;
        pump(change ? 170 : 160);
        return true;
    };
    const QString orig = "  你吃过饭了吗？  ", converted = "  你个曾吃饭啊？  ";
    select(orig);
    if (GetForegroundWindow() != edit || GetFocus() != field) {
        log << "No foreground";
        return done(false);
    }
    auto before = SelectionGrabber::snapshotClipboard();
    const QString marker = "Xiangyin temporary clipboard test";
    auto cm = std::make_unique<QMimeData>();
    cm->setText(marker);
    SelectionGrabber::setTemporary(std::move(cm));
    bool ok = hit();
    if (preview) {
        pump(300);
        const bool passed = QFileInfo::exists(channel + ".received");
        const auto clip = QApplication::clipboard()->text();
        ok &= passed && current(edit) == orig && clip == marker;
        log << QString("received=%1 unchanged=%2 clipboard=%3")
                   .arg(passed)
                   .arg(current(edit) == orig)
                   .arg(clip == marker);
        if (clip == marker || clip == orig)
            SelectionGrabber::setTemporary(std::move(before));
        writeReport(channel + ".stop", "end");
        host.waitForFinished(1000);
        return done(ok);
    }
    auto diagnostics = [&] {
        const auto clip = QApplication::clipboard()->text();
        log << QString("selection=%1 clipboard=%2 ownEdit=%3 seq=%4 len=%5")
                   .arg(current(edit) == orig        ? "original"
                        : current(edit) == converted ? "converted"
                                                     : "other",
                        clip == marker      ? "marker"
                        : clip == orig      ? "original"
                        : clip == converted ? "converted"
                        : clip.isEmpty()    ? "empty"
                                            : "other")
                   .arg(GetClipboardOwner() == edit)
                   .arg(GetClipboardSequenceNumber())
                   .arg(current(edit).size());
    };
    diagnostics();
    bool replaced = current(edit) == converted;
    log << (replaced ? "PASS replace + spaces" : "FAIL replacement");
    if (native && replaced && GetForegroundWindow() == edit && GetFocus() == field) {
        SendMessageW(field, EM_SETSEL, 0, -1);
        ok &= hit();
    } else if (!native && GetForegroundWindow() == edit && GetFocus() == field && replaced) {
        INPUT keys[4]{};
        for (int k = 0; k < 4; k++) {
            keys[k].type = INPUT_KEYBOARD;
            keys[k].ki.wVk = (k == 0 || k == 3) ? VK_CONTROL : 'Z';
            if (k >= 2)
                keys[k].ki.dwFlags = KEYEVENTF_KEYUP;
        }
        SendInput(4, keys, sizeof(INPUT));
        pump(100);
    }
    diagnostics();
    bool undo = replaced && current(edit) == orig;
    log << QString(undo ? "PASS " : "FAIL ") + (native ? "Alt+T restore" : "Ctrl+Z undo");
    ok &= replaced && undo;
    pump(400);
    if (!native && undo) {
        view.selectAll();
        bool recall = hit();
        pump(430);
        recall &= current(edit) == converted;
        if (recall) {
            view.selectAll();
            recall = hit() && current(edit) == orig;
        }
        log << (recall ? "PASS Alt+T restore" : "FAIL Alt+T restore");
        ok &= recall;
        pump(430);
    }
    const auto longInput = QString(1201, u'雨') + "今天回家";
    select(longInput);
    bool length = hit() && current(edit) == longInput;
    log << (length ? "PASS long selection" : "FAIL long selection");
    ok &= length;
    select(orig);
    bool focus = hit(true) && current(edit) == orig && current(other).isEmpty();
    log << QString("change=%1 unchanged=%2 empty=%3")
               .arg(GetForegroundWindow() == other)
               .arg(current(edit) == orig)
               .arg(current(other).isEmpty());
    log << (focus ? "PASS focus change" : "FAIL focus change");
    ok &= focus;
    const auto clip = QApplication::clipboard()->text();
    log << (clip == marker ? "PASS clipboard restored" : "FAIL clipboard");
    ok &= (clip == marker);
    if (clip == marker || clip == orig || clip == converted || clip == longInput)
        SelectionGrabber::setTemporary(std::move(before));
    writeReport(channel + ".stop", "end");
    host.waitForFinished(1000);
    log << QString::fromUtf8(host.readAllStandardError());
    return done(ok);
}
inline int modelChecks(Engine &engine, const QString &logFile)
{
    LocalModel model;
    const QStringList inputs = {"你明天几点下班？我想去你家坐坐，顺便把书还给你。",
                                "我刚才在菜场碰巧遇见你妈妈了，她说你经常一边做饭一边听歌。",
                                "我电脑没电了，你能不能帮我找一下充电器？",
                                "今天晚上别等我吃饭了，我得加班到8点半。",
                                "你吃过饭了吗？",
                                "这件衣服真耐穿，买了3年还跟新的一样。"};
    int failed = 0;
    QFile file(logFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return 4;
    if (!DialectPrompt::check("钱是8元", "钱是9元").size() ||
        DialectPrompt::restoreNotation("住了5年", "住了五年") != "住了5年" ||
        DialectPrompt::restoreNotation("住了5年", "住了十五年") != "住了十五年" ||
        !DialectPrompt::check("看 https://example.com", "看 https://example.org").size() ||
        !DialectPrompt::check("明天", "译文：明朝").size() ||
        DialectPrompt::request("天哪", {}).value("messages").toArray().size() != 8)
        return 3;
    for (const auto &s : inputs) {
        QEventLoop loop;
        QElapsedTimer t;
        t.start();
        bool done = false;
        QString raw;
        QObject::connect(&model, &LocalModel::rawAnswer, &loop, [&](const QString &s) { raw = s; });
        QObject::connect(&model, &LocalModel::completed, &loop,
                         [&](const QString &out, const QString &error) {
                             const QJsonObject row{{"source", s},    {"rule", engine.convert(s).text},
                                                   {"output", out},  {"raw", raw},
                                                   {"error", error}, {"elapsed_ms", t.elapsed()}};
                             file.write(QJsonDocument(row).toJson(QJsonDocument::Compact) + "\n");
                             file.flush();
                             done = true;
                             loop.quit();
                             if (!error.isEmpty() || out.isEmpty())
                                 ++failed;
                         });
        model.translate(s, {});
        if (!done)
            loop.exec();
        if (t.elapsed() > 50000 || failed >= 2)
            break;
    }
    model.stop();
    return failed ? 1 : 0;
}
inline int livePanelTest(QApplication &app, Engine &engine)
{
    QTemporaryDir dir;
    if (!dir.isValid())
        return 2;
    Panel p(engine, dir.filePath("personal.json"));
    p.show();
    app.processEvents();
    QPushButton *ask = nullptr, *compare = nullptr;
    for (auto b : p.findChildren<QPushButton *>()) {
        if (b->accessibleName() == "用本地千问转换")
            ask = b;
        if (b->accessibleName() == "切换词表结果")
            compare = b;
    }
    if (!ask || !compare)
        return 3;
    auto pump = [&](int ms) {
        QEventLoop loop;
        QTimer::singleShot(ms, &loop, &QEventLoop::quit);
        loop.exec();
    };
    p.setInput("这句要取消。");
    ask->click();
    const QString text = "我刚才在菜场碰巧遇见你妈妈了，她说你经常一边做饭一边听歌。";
    p.setInput(text);
    if (p.result() != engine.convert(text).text || compare->isVisible())
        return 4;
    ask->click();
    QElapsedTimer timeout;
    timeout.start();
    while (ask->text() == "取消生成" && timeout.elapsed() < 95000)
        pump(70);
    p.grab().save("model-view.png");
    if (!compare->isVisible())
        return 5;
    auto ai = p.result();
    compare->click();
    const auto rule = p.result();
    compare->click();
    bool ok = rule == engine.convert(text).text && p.result() == ai && !ai.isEmpty() && ai != rule;
    writeReport("model-view.txt", text + "\n" + rule + "\n" + ai + "\n" + (ok ? "PASS" : "FAIL"));
    p.unloadModel();
    return ok ? 0 : 6;
}
inline int cloudPanelTest(QApplication &app, Engine &engine, const QString &dest)
{
    QTemporaryDir dir;
    QFile file(dest);
    if (!dir.isValid() || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return 4;
    Panel p(engine, dir.filePath("personal.json"));
    p.show();
    app.processEvents();
    QPushButton *local = nullptr, *cloud = nullptr, *change = nullptr, *rules = nullptr;
    for (auto b : p.findChildren<QPushButton *>()) {
        if (b->accessibleName() == "用本地千问转换")
            local = b;
        if (b->accessibleName().startsWith("发送给 Codex"))
            cloud = b;
        if (b->accessibleName() == "切换千问和 GPT 结果")
            change = b;
        if (b->accessibleName() == "切换词表结果")
            rules = b;
    }
    if (!local || !cloud || !change || !rules)
        return 3;
    auto pump = [&](int ms) {
        QEventLoop loop;
        QTimer::singleShot(ms, &loop, &QEventLoop::quit);
        loop.exec();
    };
    const QString text = "你明天几点下班？我想去你家坐坐，顺便把书还给你。";
    p.setInput(text);
    const auto plain = p.result();
    QElapsedTimer timer;
    timer.start();
    local->click();
    while (local->text() == "取消生成" && timer.elapsed() < 95000)
        pump(100);
    const QString small = p.result();
    if (!rules->isVisible() || !cloud->isEnabled())
        return 5;
    QJsonObject row{{"index", 0},
                    {"backend", "codex"},
                    {"source", text},
                    {"rule", plain},
                    {"local_again", small},
                    {"input_tokens", QJsonValue::Null},
                    {"output_tokens", QJsonValue::Null}};
    QObject::connect(&p.testCloud(), &CodexModel::billing, &p, [&](int in, int out) {
        if (in >= 0)
            row["input_tokens"] = in;
        if (out >= 0)
            row["output_tokens"] = out;
    });
    QObject::connect(&p.testCloud(), &CodexModel::rawAnswer, &p,
                     [&](const QString &s) { row["raw"] = s; });
    QObject::connect(&p.testCloud(), &CodexModel::completed, &p,
                     [&](const QString &s, const QString &e) {
                         row["output"] = s;
                         row["error"] = e;
                         row["elapsed_ms"] = timer.elapsed();
                         row["ok"] = !s.isEmpty() && e.isEmpty();
                     });
    timer.restart();
    cloud->click();
    while (p.testCloud().busy() && timer.elapsed() < 124000)
        pump(100);
    app.processEvents();
    p.grab().save("cloud-panel.png");
    bool ok = change->isVisible() && row["ok"].toBool() && row["output"].toString() == p.result();
    change->click();
    ok &= p.result() == small;
    rules->click();
    ok &= p.result() == plain;
    rules->click();
    change->click();
    ok &= p.result() == row["output"].toString();
    p.setInput("换个新句子");
    ok &= !change->isVisible() && !rules->isVisible() && p.result() == "换个新句子";
    row["ui_pass"] = ok;
    file.write(QJsonDocument(row).toJson(QJsonDocument::Compact) + "\n");
    p.unloadModel();
    return ok ? 0 : 6;
}
inline int runTests(QApplication &app, Engine &engine)
{
    auto args = app.arguments();
    if (args.value(1) == "cloud-panel")
        return cloudPanelTest(app, engine, args.value(2));
    if (args.value(1) == "cmp" && args.size() == 6)
        return comparisonChecks(engine, args.at(2) == "codex", args.at(3), args.at(4).toInt(),
                                args.at(5).toInt());
    if (args.value(1) == "live-panel")
        return livePanelTest(app, engine);
    if (args.value(1) == "model")
        return modelChecks(engine, args.value(2));
    if (args.value(1) == "host" && args.value(2).toULongLong()) {
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &msg) {
            fprintf(stderr, "%s\n", msg.toUtf8().constData());
            fflush(stderr);
        });
        QLoggingCategory::setFilterRules("qtranslate.*.debug=true\nqtranslate.*.info=true");
        Controller controller(engine, args[2].toULongLong());
        controller.modelPreview = [&](const QString &text) {
            if (text == "  你吃过饭了吗？  ")
                writeReport(args.value(3) + ".received", "ok");
        };
        writeReport(args.value(3),
                    args.value(4) == "preview" ? controller.previewShortcut() : controller.shortcut());
        QTimer stop;
        QObject::connect(&stop, &QTimer::timeout, &app, [&] {
            if (QFileInfo::exists(args.value(3) + ".stop"))
                app.quit();
        });
        stop.start(50);
        QTimer::singleShot(12000, &app, &QApplication::quit);
        return app.exec();
    }
    if (args.value(1) == "desktop")
        return desktopTests(app, QDir::currentPath());
    return panelTests(app, engine, QDir::currentPath());
}
