#pragma once

#include "control_msg.hpp"
#include "keymap.hpp"
#include "keymap_overlay_widget.hpp"
#include "yuv_frame.hpp"
#include "yuv_opengl_widget.hpp"

#include <QToolButton>
#include <QWidget>

class QAction;

namespace playa::scrcpy {

class VideoWindow final : public QWidget {
  Q_OBJECT

public:
  explicit VideoWindow(QWidget *parent = nullptr);

  void setFrame(YuvFrame frame);
  void setKeyMap(KeyMapData keyMap);
  void setKeyMapFile(const QString &filePath);
  void clearKeyMap();

signals:
  void controlMsg(playa::scrcpy::ControlMsg msg);
  void statusText(QString text);

protected:
  void resizeEvent(QResizeEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void keyReleaseEvent(QKeyEvent *event) override;
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  void syncStageGeometry();
  [[nodiscard]] Position relativeToDevicePosition(QPointF relativePos) const;
  void sendMappedPress(const KeyMapItem &item);
  void sendMappedRelease(const KeyMapItem &item);
  [[nodiscard]] QString keyInputName(QKeyEvent *event) const;
  [[nodiscard]] QString mouseInputName(Qt::MouseButton button) const;
  bool handleMappedKeyEvent(QKeyEvent *event, bool pressed);
  bool handleMappedMouseEvent(QMouseEvent *event, bool pressed);

  QWidget *stage_ = nullptr;
  YuvOpenGLWidget *videoWidget_ = nullptr;
  KeyMapOverlayWidget *overlay_ = nullptr;
  QToolButton *keyMapMenuButton_ = nullptr;
  QToolButton *editButton_ = nullptr;
  QToolButton *saveKeyMapButton_ = nullptr;
  QToolButton *leftMouseButton_ = nullptr;
  QToolButton *rightMouseButton_ = nullptr;
  QToolButton *noKeyMapButton_ = nullptr;
  QAction *closeKeyMapAction_ = nullptr;

  KeyMapData keyMap_;
};

} // namespace playa::scrcpy
