// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/controller.h"
#include "ui/panel.h"
#include <QApplication>
#include <QDir>
#include <QMenu>
#include <QMessageBox>
#include <QSystemTrayIcon>
#include <windows.h>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("Xiangyin");
    app.setApplicationDisplayName("乡音 · 泰州话转换");
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/dialect/seal.png"));
    Engine engine;
    if (!engine.load(":/dialect/phrases.tsv")) {
        QMessageBox::critical(nullptr, "乡音", "无法载入内置词库。");
        return 2;
    }
    HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\Xiangyin-Taizhou");
    if (instance && GetLastError() == ERROR_ALREADY_EXISTS) {
        auto w = FindWindowW(nullptr, L"乡音 · 泰州话转换");
        if (w) {
            ShowWindowAsync(w, SW_RESTORE);
            SetForegroundWindow(w);
        } else {
            QMessageBox::information(nullptr, "乡音", "乡音已在运行，请从任务栏右下角打开。");
        }
        CloseHandle(instance);
        return 0;
    }
    Controller controller(engine);
    Panel panel(engine, QDir(app.applicationDirPath()).filePath("我的说法.json"));
    panel.hotkeyStatus(controller.shortcut().replace("+", " + "),
                       controller.previewShortcut().replace("+", " + "));
    controller.modelPreview = [&panel](const QString &text) { panel.previewSelection(text); };
    QMenu menu;
    QSystemTrayIcon tray(app.windowIcon());
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        auto open = [&panel] { panel.showMain(); };
        tray.setToolTip("乡音 · 模型对照  " + controller.previewShortcut());
        menu.addAction("打开乡音", &panel, open);
        menu.addAction("卸载模型，释放显存", &panel, &Panel::unloadModel);
        menu.addSeparator();
        menu.addAction("退出", &app, &QApplication::quit);
        tray.setContextMenu(&menu);
        QObject::connect(&tray, &QSystemTrayIcon::activated, &panel,
                         [open](QSystemTrayIcon::ActivationReason why) {
                             if (why == QSystemTrayIcon::Trigger || why == QSystemTrayIcon::DoubleClick)
                                 open();
                         });
        panel.minimize = [&] {
            if (tray.isVisible())
                panel.hide();
            else
                panel.showMinimized();
        };
        tray.show();
    }
    panel.showMain();
    if (app.arguments().contains("--demo"))
        panel.showExample();
    else
        panel.firstRun();
    int code = app.exec();
    if (instance)
        CloseHandle(instance);
    return code;
}
