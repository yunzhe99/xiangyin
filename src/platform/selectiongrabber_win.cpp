// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 YoukaiCat. Adapted from QTranslate for Xiangyin, December 2026.
#include "platform/selectiongrabber.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QMimeData>
#include <QStringList>

#include <windows.h>

Q_LOGGING_CATEGORY(lcGrab, "qtranslate.grab", QtWarningMsg)

namespace
{

constexpr int kPollIntervalMs = 10;
constexpr int kMaxReleaseWaitMs = 1200;
constexpr int kMaxClipboardWaitMs = 400;
constexpr int kDefaultMaxLength = 20000;

bool isKeyDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

bool anyModifierDown()
{
    return isKeyDown(VK_CONTROL) || isKeyDown(VK_SHIFT) || isKeyDown(VK_MENU) || isKeyDown(VK_LWIN) ||
           isKeyDown(VK_RWIN);
}

bool sendCopy()
{
    INPUT inputs[4] = {};
    for (INPUT &input : inputs) {
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = VK_CONTROL;
    }
    // Ctrl down, C down, C up, Ctrl up. The last three entries override wVk.
    inputs[1].ki.wVk = 'C';
    inputs[2].ki.wVk = 'C';
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;

    return SendInput(4, inputs, sizeof(INPUT)) == 4;
}

DWORD ownerProcess(HWND window)
{
    DWORD pid = 0;
    if (window)
        GetWindowThreadProcessId(window, &pid);
    return pid;
}
} // namespace

std::unique_ptr<QMimeData> SelectionGrabber::snapshotClipboard()
{
    auto copy = std::make_unique<QMimeData>();
    const QMimeData *source = QGuiApplication::clipboard()->mimeData();
    if (!source)
        return copy;

    const QStringList formats = source->formats();
    for (const QString &format : formats)
        copy->setData(format, source->data(format));
    return copy;
}

namespace
{
// Reads CF_UNICODETEXT directly. QClipboard may still hold the previous
// contents for a moment after the clipboard sequence number changes.
bool readClipboardText(QString *text)
{
    if (!OpenClipboard(nullptr))
        return false;

    bool ok = true;
    if (HANDLE handle = GetClipboardData(CF_UNICODETEXT)) {
        const auto *data = static_cast<const wchar_t *>(GlobalLock(handle));
        if (data) {
            *text = QString::fromWCharArray(data);
            GlobalUnlock(handle);
        } else {
            ok = false;
        }
    } else {
        // The new contents have no text (for example, an image or files).
        text->clear();
    }
    CloseClipboard();
    return ok;
}

QString limitLength(QString text, int maxLength)
{
    // Never paste a truncated selection back into a user's document.
    return text.size() <= maxLength ? text : QString();
}

} // namespace

SelectionGrabber::SelectionGrabber(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(kPollIntervalMs);
    connect(&m_timer, &QTimer::timeout, this, &SelectionGrabber::poll);
}

SelectionGrabber::~SelectionGrabber()
{
    cancel();
}

void SelectionGrabber::grab(Callback callback)
{
    if (!callback)
        return;
    if (isBusy()) {
        qCDebug(lcGrab) << "Grab already in progress; ignoring";
        return;
    }

    m_callback = std::move(callback);
    m_snapshot.reset();
    m_state = State::WaitingForRelease;
    m_elapsed.start();
    m_timer.start();
    poll();
}

void SelectionGrabber::cancel()
{
    if (!isBusy())
        return;

    m_timer.stop();
    if (m_state == State::WaitingForClipboard)
        restoreClipboardData();
    else
        m_snapshot.reset();
    m_state = State::Idle;
    m_callback = nullptr;
    m_sequenceNumber = 0;
}

void SelectionGrabber::setMaxLength(int length)
{
    m_maxLength = length > 0 ? length : kDefaultMaxLength;
}

void SelectionGrabber::poll()
{
    if (m_state == State::WaitingForRelease) {
        if (!anyModifierDown()) {
            startCopy();
        } else if (m_elapsed.elapsed() >= kMaxReleaseWaitMs) {
            qCDebug(lcGrab) << "Modifiers are still down after" << kMaxReleaseWaitMs << "ms";
            finish({});
        }
        return;
    }

    if (m_state != State::WaitingForClipboard)
        return;

    if (GetClipboardSequenceNumber() == m_sequenceNumber) {
        if (m_elapsed.elapsed() >= kMaxClipboardWaitMs) {
            qCDebug(lcGrab) << "Clipboard did not change; no selection";
            finish(QString());
        }
        return;
    }

    if (ownerProcess(GetClipboardOwner()) != m_copyProcess) {
        if (m_elapsed.elapsed() >= kMaxClipboardWaitMs) {
            qCDebug(lcGrab) << "Foreign clipboard" << (GetClipboardOwner() != nullptr);
            finish({});
        }
        return;
    }
    QString text;
    if (!readClipboardText(&text)) {
        if (m_elapsed.elapsed() >= kMaxClipboardWaitMs) {
            qCWarning(lcGrab) << "Cannot read the clipboard";
            restoreClipboardData();
            finish(QString());
        }
        return;
    }

    if (ownerProcess(GetClipboardOwner()) != m_copyProcess) {
        finish({});
        return;
    }
    const QString limited = limitLength(text, m_maxLength);
    qCDebug(lcGrab) << "Grabbed" << limited.size() << "characters in" << m_elapsed.elapsed() << "ms";
    // Leave the snapshot in place for an immediate replacement. An unchanged
    // selection is restored here. A paste takes ownership until Ctrl+V lands.
    m_timer.stop();
    auto callback = std::move(m_callback);
    const auto seq = GetClipboardSequenceNumber();
    if (callback)
        callback(limited);
    if (seq == GetClipboardSequenceNumber())
        restoreClipboardData();
    m_snapshot.reset();
    m_state = State::Idle;
    m_sequenceNumber = 0;
}

std::unique_ptr<QMimeData> SelectionGrabber::takeSnapshot()
{
    return std::move(m_snapshot);
}

void SelectionGrabber::startCopy()
{
    if (m_restoreClipboard)
        m_snapshot = snapshotClipboard();
    m_sequenceNumber = GetClipboardSequenceNumber();

    m_copyProcess = ownerProcess(GetForegroundWindow());
    if (!m_copyProcess || (canCopy && !canCopy())) {
        finish({});
        return;
    }
    if (!sendCopy()) {
        qCWarning(lcGrab) << "SendInput failed:" << int(GetLastError());
        finish(QString());
        return;
    }

    m_state = State::WaitingForClipboard;
    m_elapsed.start();
}

void SelectionGrabber::finish(const QString &text)
{
    m_timer.stop();
    m_state = State::Idle;
    m_sequenceNumber = 0;
    m_snapshot.reset();

    auto callback = std::move(m_callback);
    m_callback = nullptr;
    if (callback)
        callback(text);
}

void SelectionGrabber::restoreClipboardData()
{
    if (!m_snapshot)
        return;
    if (!m_restoreClipboard || GetClipboardSequenceNumber() == m_sequenceNumber ||
        ownerProcess(GetClipboardOwner()) != m_copyProcess) {
        m_snapshot.reset();
        return;
    }
    setTemporary(std::move(m_snapshot));
}

void SelectionGrabber::setTemporary(std::unique_ptr<QMimeData> data)
{
    auto clipboard = QGuiApplication::clipboard();
    if (data->formats().isEmpty()) {
        clipboard->clear();
        return;
    }
    for (const QString &name :
         {QString("ExcludeClipboardContentFromMonitorProcessing"),
          QString("CanIncludeInClipboardHistory"), QString("CanUploadToCloudClipboard")}) {
        data->setData("application/x-qt-windows-mime;value=\"" + name + "\"", QByteArray(4, '\0'));
    }
    // Clipboard observers can briefly hold the Windows clipboard open.
    // Qt owns each submitted QMimeData, including on OleSetClipboard failure.
    auto seq = GetClipboardSequenceNumber();
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (attempt)
            Sleep(12);
        if (seq != GetClipboardSequenceNumber())
            return;
        if (GetOpenClipboardWindow() && attempt < 4)
            continue;
        auto copy = std::make_unique<QMimeData>();
        for (const auto &f : data->formats())
            copy->setData(f, data->data(f));
        clipboard->setMimeData(copy.release());
        if (clipboard->ownsClipboard())
            return;
        if (seq != GetClipboardSequenceNumber() && CountClipboardFormats() != 0)
            return;
        seq = GetClipboardSequenceNumber();
    }
}
