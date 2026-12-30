// Windows selection workflow adapted from YoukaiCat/QTranslate (GPL-3.0-or-later).
#include "app/controller.h"
#include "platform/windowactivation.h"
#include <QApplication>
#include <QClipboard>
#include <QPlainTextEdit>
#include <QTextDocumentFragment>
#include <QToolTip>
#include <windows.h>

namespace
{
quintptr focused(quintptr window)
{
    if (!window)
        return 0;
    GUITHREADINFO info{};
    info.cbSize = sizeof(info);
    auto tid = GetWindowThreadProcessId(reinterpret_cast<HWND>(window), nullptr);
    if (!tid || !GetGUIThreadInfo(tid, &info) || !info.hwndFocus || info.flags & GUI_INMENUMODE)
        return 0;
    return reinterpret_cast<quintptr>(info.hwndFocus);
}
QString windowClass(quintptr h)
{
    WCHAR name[256]{};
    GetClassNameW(reinterpret_cast<HWND>(h), name, 256);
    return QString::fromWCharArray(name).toLower();
}
bool unsafeControl(quintptr top, quintptr focus)
{
    const auto cls = windowClass(top);
    const auto edit = windowClass(focus);
    if (cls.contains("consolewindow") || cls.contains("cascadia") || cls == "progman" ||
        cls == "cabinetwclass" || cls == "workerw" || cls == "mintty" || cls == "putty" ||
        edit.contains("terminal"))
        return true;
    if (edit == "edit" || edit.startsWith("richedit")) {
        auto field = reinterpret_cast<HWND>(focus);
        if (GetWindowLongPtrW(field, GWL_STYLE) & (ES_PASSWORD | ES_READONLY))
            return true;
        DWORD_PTR sel = 0;
        if (!SendMessageTimeoutW(field, EM_GETSEL, 0, 0, SMTO_ABORTIFHUNG, 75, &sel) ||
            LOWORD(sel) == HIWORD(sel))
            return true;
    }
    return false;
}
bool modifiers()
{
    for (int k : {VK_MENU, VK_CONTROL, VK_SHIFT, VK_LWIN, VK_RWIN, VK_LBUTTON, VK_RBUTTON})
        if (GetAsyncKeyState(k) & 0x8000)
            return true;
    return false;
}
} // namespace

Controller::Controller(Engine &e, quintptr testWindow) : engine(e), testOnly(testWindow)
{
    expiry.setSingleShot(true);
    connect(&expiry, &QTimer::timeout, this, &Controller::forget);
    grabber.setMaxLength(1200);
    grabber.canCopy = [this] { return sameTarget(); };
    connect(&hotkeys, &HotkeyManager::activated, this,
            [this](HotkeyAction action) { activated(action == HotkeyAction::TranslateToMainWindow); });
    for (const auto &combo : {QString("Alt+Q"), QString("Ctrl+Alt+Q")}) {
        if (hotkeys.registerHotkey(HotkeyAction::TranslateToMainWindow, QKeySequence(combo))) {
            previewKey = combo;
            break;
        }
    }
    for (const auto &combo : {QString("Alt+T"), QString("Ctrl+Alt+T")}) {
        if (hotkeys.registerHotkey(HotkeyAction::TranslateAndReplace, QKeySequence(combo))) {
            key = combo;
            break;
        }
    }
}

Controller::~Controller()
{
    grabber.cancel();
    restore();
}

void Controller::notice(const QString &message)
{
    if (!testOnly)
        QToolTip::showText(QCursor::pos(), message, nullptr, {}, 2200);
}
QString Controller::convertSelection(const QString &text) const
{
    if (expiry.isActive() && target == lastTarget && focus == lastFocus && text == converted)
        return original;
    return engine.convert(text).text;
}
void Controller::remember(const QString &before, const QString &after)
{
    if (expiry.isActive() && target == lastTarget && focus == lastFocus && before == converted) {
        forget();
        return;
    }
    lastTarget = target;
    lastFocus = focus;
    original = before;
    converted = after;
    expiry.start(60000);
}
void Controller::forget()
{
    expiry.stop();
    original.clear();
    converted.clear();
    lastTarget = lastFocus = 0;
}
bool Controller::sameTarget() const
{
    return target && (!testOnly || target == testOnly) && Platform::isForegroundWindow(target) &&
           focus && focused(target) == focus && !modifiers() && !unsafeControl(target, focus);
}
void Controller::restore()
{
    if (!saved)
        return;
    if (GetClipboardSequenceNumber() == seq &&
        (QApplication::clipboard()->ownsClipboard() || CountClipboardFormats() == 0))
        SelectionGrabber::setTemporary(std::move(saved));
    saved.reset();
}

void Controller::activated(bool preview)
{
    if (grabber.isBusy() || saved)
        return;
    target = Platform::foregroundWindow();
    focus = focused(target);
    if (!target || !focus || (testOnly && target != testOnly))
        return;
    // Inside the preview, replace the selection directly as one undoable action.
    if (!testOnly && QApplication::activeWindow()) {
        auto box = qobject_cast<QPlainTextEdit *>(QApplication::focusWidget());
        if (QApplication::activeModalWidget())
            return;
        if (preview && modelPreview) {
            modelPreview({});
            return;
        }
        if (!box || box->isReadOnly())
            return;
        auto cursor = box->textCursor();
        const auto input = cursor.selection().toPlainText();
        if (input.isEmpty() || input.size() > 1200)
            return notice("请先选中 1 至 1200 字");
        const auto out = convertSelection(input);
        if (out != input) {
            cursor.insertText(out);
            remember(input, out);
        } else
            notice("没有匹配的说法，已保留原文");
        return;
    }
    if (unsafeControl(target, focus))
        return notice("请在可编辑的文本框内选中文字");
    grabber.grab([this, preview](const QString &input) {
        if (input.trimmed().isEmpty() || !sameTarget())
            return notice("未取到选区，请选中短句再试");
        if (preview) {
            if (modelPreview)
                QTimer::singleShot(0, this, [this, input] { modelPreview(input); });
            return;
        }
        const auto out = convertSelection(input);
        if (out == input)
            return notice("没有匹配的说法，已保留原文");
        if (!sameTarget())
            return;
        // Native edit controls expose an undoable, selection-only operation.
        if (windowClass(focus) == "edit" && IsWindowUnicode(HWND(focus))) {
            DWORD_PTR reply = 0;
            if (!SendMessageTimeoutW(HWND(focus), EM_REPLACESEL, TRUE, LPARAM(out.utf16()),
                                     SMTO_ABORTIFHUNG, 300, &reply))
                notice("原应用未响应，请在乡音窗口内转换");
            else
                remember(input, out);
            return;
        }
        saved = grabber.takeSnapshot();
        if (!saved)
            return;
        auto replacement = std::make_unique<QMimeData>();
        replacement->setText(out);
        SelectionGrabber::setTemporary(std::move(replacement));
        seq = GetClipboardSequenceNumber();
        if (!QApplication::clipboard()->ownsClipboard() || !sameTarget() ||
            !Platform::sendPasteShortcut()) {
            restore();
            return notice("无法粘贴，请在乡音窗口内转换");
        }
        remember(input, out);
        QTimer::singleShot(450, this, [this] { restore(); });
    });
}
