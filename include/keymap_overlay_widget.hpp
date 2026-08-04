#pragma once

#include "keymap.hpp"
#include "yuv_opengl_widget.hpp"

#include <QPointF>
#include <QWidget>

namespace playa::scrcpy {

class KeyMapOverlayWidget final : public QWidget {
  Q_OBJECT

public:
  explicit KeyMapOverlayWidget(YuvOpenGLWidget *videoWidget,
                               QWidget *parent = nullptr);

  void setKeyMap(KeyMapData keyMap);
  [[nodiscard]] const KeyMapData &keyMap() const;

  void clearKeyMap();

  void setEditMode(bool enabled);
  [[nodiscard]] bool editMode() const;

  void setShowOverlay(bool enabled);
  [[nodiscard]] bool showOverlay() const;

  void beginKeyBinding(const QString &input, const QString &label,
                       KeyMapActionType action, QPointF overlayPos);
  void beginMouseBinding(Qt::MouseButton button, KeyMapActionType action,
                         QPointF overlayPos);
  void beginMouseBinding(Qt::MouseButton button);
  void addWasdJoystick(QPointF overlayPos);

signals:
  void keyMapChanged(playa::scrcpy::KeyMapData keyMap);
  void statusText(QString text);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;

private:
  [[nodiscard]] QPointF toRelative(QPointF overlayPos) const;
  [[nodiscard]] QPointF toOverlayPoint(QPointF relativePos) const;
  [[nodiscard]] int hitTest(QPointF overlayPos) const;

  void showContextMenu(QPointF overlayPos, QPoint globalPos);
  void showItemContextMenu(int index, QPoint globalPos);
  void showVirtualKeyboard(QPointF overlayPos, KeyMapActionType action,
                           int replaceIndex = -1);
  void commitPendingAt(QPointF overlayPos);
  void clearPending();
  void setPendingKey(QKeyEvent *event);

  YuvOpenGLWidget *videoWidget_ = nullptr;
  KeyMapData keyMap_;

  bool editMode_ = false;
  bool showOverlay_ = true;

  QString pendingInput_;
  QString pendingLabel_;
  KeyMapInputType pendingType_ = KeyMapInputType::Key;
  KeyMapActionType pendingAction_ = KeyMapActionType::Hold;

  int draggingIndex_ = -1;
};

} // namespace playa::scrcpy
