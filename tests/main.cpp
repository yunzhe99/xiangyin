// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/controller.h"
#include "ui/panel.h"
#include <windows.h>
#include "smoke.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("XiangyinChecks");
    app.setApplicationDisplayName("乡音 · 泰州话转换");
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/dialect/seal.png"));
    Engine engine;
    if (!engine.load(":/dialect/phrases.tsv"))
        return 2;
    return runTests(app, engine);
}
