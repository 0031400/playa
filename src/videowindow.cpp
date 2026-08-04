#include "videowindow.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace playa::scrcpy {

VideoWindow::VideoWindow(QWidget *parent) : QWidget(parent) {
  setWindowTitle(QStringLiteral("Video"));
  setFocusPolicy(Qt::StrongFocus);

  auto *root = new QVBoxLayout(this);
  root->setContentsMargins(0, 0, 0, 0);
  root->setSpacing(0);

  auto *bar = new QHBoxLayout;

  editButton_ = new QToolButton(this);
  editButton_->setText(QStringLiteral("编辑"));
  editButton_->setCheckable(true);

  leftMouseButton_ = new QToolButton(this);
  leftMouseButton_->setText(QStringLiteral("添加左键"));

  rightMouseButton_ = new QToolButton(this);
  rightMouseButton_->setText(QStringLiteral("添加右键"));

  noKeyMapButton_ = new QToolButton(this);
  noKeyMapButton_->setText(QStringLiteral("不使用 keymap"));

  bar->addWidget(editButton_);
  bar->addWidget(leftMouseButton_);
  bar->addWidget(rightMouseButton_);
  bar->addWidget(noKeyMapButton_);
  bar->addStretch();

  root->addLayout(bar);

  stage_ = new QWidget(this);
  root->addWidget(stage_, 1);

  videoWidget_ = new YuvOpenGLWidget(stage_);
  overlay_ = new KeyMapOverlayWidget(videoWidget_, stage_);

  videoWidget_->installEventFilter(this);
  videoWidget_->setFocusPolicy(Qt::StrongFocus);

  connect(videoWidget_, &YuvOpenGLWidget::controlMsg, this,
          &VideoWindow::controlMsg);

  connect(editButton_, &QToolButton::toggled, overlay_,
          &KeyMapOverlayWidget::setEditMode);

  connect(leftMouseButton_, &QToolButton::clicked, this, [this]() {
    editButton_->setChecked(true);
    overlay_->beginMouseBinding(Qt::LeftButton);
  });

  connect(rightMouseButton_, &QToolButton::clicked, this, [this]() {
    editButton_->setChecked(true);
    overlay_->beginMouseBinding(Qt::RightButton);
  });

  connect(noKeyMapButton_, &QToolButton::clicked, this,
          &VideoWindow::clearKeyMap);

  connect(overlay_, &KeyMapOverlayWidget::keyMapChanged, this,
          [this](KeyMapData keyMap) {
            keyMap_ = std::move(keyMap);
            saveKeyMapFile(keyMap_);
          });

  connect(overlay_, &KeyMapOverlayWidget::statusText, this,
          &VideoWindow::statusText);

  syncStageGeometry();
}

void VideoWindow::setFrame(YuvFrame frame) {
  videoWidget_->setFrame(std::move(frame));
}

void VideoWindow::setKeyMap(KeyMapData keyMap) {
  keyMap_ = std::move(keyMap);
  overlay_->setKeyMap(keyMap_);
  emit statusText(QStringLiteral("Keymap: %1").arg(keyMap_.name));
}

void VideoWindow::clearKeyMap() {
  keyMap_ = {};
  overlay_->clearKeyMap();
  editButton_->setChecked(false);
  emit statusText(QStringLiteral("不使用 keymap"));
}

void VideoWindow::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);
  syncStageGeometry();
}

void VideoWindow::keyPressEvent(QKeyEvent *event) {
  if (handleMappedKeyEvent(event, true)) {
    return;
  }

  QWidget::keyPressEvent(event);
}

void VideoWindow::keyReleaseEvent(QKeyEvent *event) {
  if (handleMappedKeyEvent(event, false)) {
    return;
  }

  QWidget::keyReleaseEvent(event);
}

bool VideoWindow::eventFilter(QObject *watched, QEvent *event) {
  if (watched != videoWidget_) {
    return QWidget::eventFilter(watched, event);
  }

  if (event->type() == QEvent::MouseButtonPress ||
      event->type() == QEvent::MouseButtonRelease) {
    auto *mouseEvent = static_cast<QMouseEvent *>(event);
    const bool pressed = event->type() == QEvent::MouseButtonPress;
    if (handleMappedMouseEvent(mouseEvent, pressed)) {
      return true;
    }
  }

  return QWidget::eventFilter(watched, event);
}

void VideoWindow::syncStageGeometry() {
  if (!stage_ || !videoWidget_ || !overlay_) {
    return;
  }

  const QRect rect = stage_->rect();
  videoWidget_->setGeometry(rect);
  overlay_->setGeometry(rect);
  overlay_->raise();
}

Position VideoWindow::relativeToDevicePosition(QPointF relativePos) const {
  const QSize size = videoWidget_->currentFrameSize();
  if (!size.isValid() || size.width() <= 0 || size.height() <= 0) {
    return {.point = QPoint(0, 0), .screenSize = QSize(1, 1)};
  }

  const int x = std::clamp(static_cast<int>(relativePos.x() * size.width()), 0,
                           size.width() - 1);
  const int y = std::clamp(static_cast<int>(relativePos.y() * size.height()), 0,
                           size.height() - 1);

  return {.point = QPoint(x, y), .screenSize = size};
}

void VideoWindow::sendMappedPress(const KeyMapItem &item) {
  emit controlMsg(
      touchDown(static_cast<u64>(qHash(item.input)), relativeToDevicePosition(item.pos)));
}

void VideoWindow::sendMappedRelease(const KeyMapItem &item) {
  emit controlMsg(
      touchUp(static_cast<u64>(qHash(item.input)), relativeToDevicePosition(item.pos)));
}

QString VideoWindow::keyInputName(QKeyEvent *event) const {
  return QStringLiteral("Key_%1").arg(QKeySequence(event->key()).toString());
}

QString VideoWindow::mouseInputName(Qt::MouseButton button) const {
  return button == Qt::RightButton ? QStringLiteral("RightButton")
                                   : QStringLiteral("LeftButton");
}

bool VideoWindow::handleMappedKeyEvent(QKeyEvent *event, bool pressed) {
  if (!keyMap_.isEnabled() || editButton_->isChecked() || event->isAutoRepeat()) {
    return false;
  }

  const auto *item = keyMap_.find(KeyMapInputType::Key, keyInputName(event));
  if (!item) {
    return false;
  }

  pressed ? sendMappedPress(*item) : sendMappedRelease(*item);
  event->accept();
  return true;
}

bool VideoWindow::handleMappedMouseEvent(QMouseEvent *event, bool pressed) {
  if (!keyMap_.isEnabled() || editButton_->isChecked()) {
    return false;
  }

  if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) {
    return false;
  }

  const auto *item =
      keyMap_.find(KeyMapInputType::Mouse, mouseInputName(event->button()));
  if (!item) {
    return false;
  }

  pressed ? sendMappedPress(*item) : sendMappedRelease(*item);
  event->accept();
  return true;
}

} // namespace playa::scrcpy