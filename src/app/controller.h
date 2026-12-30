#pragma once
#include "platform/hotkeymanager.h"
#include "platform/selectiongrabber.h"
#include "dialect/engine.h"
#include <QMimeData>

class Controller final : public QObject
{
  public:
    explicit Controller(Engine &engine, quintptr testWindow = 0);
    ~Controller() override;
    QString shortcut() const { return key; }
    QString previewShortcut() const { return previewKey; }
    std::function<void(const QString &)> modelPreview;
    void suspend(bool suspended) { hotkeys.setSuspended(suspended); }

  private:
    void activated(bool preview);
    bool sameTarget() const;
    void restore();
    void notice(const QString &message);
    QString convertSelection(const QString &text) const;
    void remember(const QString &before, const QString &after);
    void forget();
    QTimer expiry;
    QString original, converted;
    quintptr lastTarget = 0, lastFocus = 0;
    Engine &engine;
    HotkeyManager hotkeys;
    SelectionGrabber grabber;
    QString key, previewKey;
    quintptr target = 0, focus = 0, testOnly = 0;
    quint32 seq = 0;
    std::unique_ptr<QMimeData> saved;
};
