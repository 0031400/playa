#include "videowindow.hpp"

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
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

  keyMapMenuButton_ = new QToolButton(this);
  keyMapMenuButton_->setText(QStringLiteral("Keymap"));
  keyMapMenuButton_->setPopupMode(QToolButton::InstantPopup);

  editButton_ = new QToolButton(this);
  editButton_->setText(QStringLiteral("编辑"));
  editButton_->setCheckable(true);

  saveKeyMapButton_ = new QToolButton(this);
  saveKeyMapButton_->setText(QStringLiteral("保存 keymap"));
  saveKeyMapButton_->setEnabled(false);

  leftMouseButton_ = new QToolButton(this);
  leftMouseButton_->setText(QStringLiteral("添加左键"));

  rightMouseButton_ = new QToolButton(this);
  rightMouseButton_->setText(QStringLiteral("添加右键"));

  noKeyMapButton_ = new QToolButton(this);
  noKeyMapButton_->setText(QStringLiteral("不使用 keymap"));

  bar->addWidget(keyMapMenuButton_);
  bar->addWidget(editButton_);
  bar->addWidget(saveKeyMapButton_);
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
          [this](const ControlMsg &msg) {
            if (!editButton_->isChecked()) {
              emit controlMsg(msg);
            }
          });

  auto *keyMapMenu = new QMenu(keyMapMenuButton_);
  auto *editAction = keyMapMenu->addAction(QStringLiteral("编辑 keymap"));
  editAction->setCheckable(true);
  closeKeyMapAction_ = keyMapMenu->addAction(QStringLiteral("关闭 keymap"));
  closeKeyMapAction_->setEnabled(false);
  keyMapMenuButton_->setMenu(keyMapMenu);

  connect(editAction, &QAction::toggled, editButton_, &QToolButton::setChecked);
  connect(editButton_, &QToolButton::toggled, editAction, &QAction::setChecked);
  connect(closeKeyMapAction_, &QAction::triggered, this, &VideoWindow::clearKeyMap);

  connect(editButton_, &QToolButton::toggled, overlay_,
          &KeyMapOverlayWidget::setEditMode);

  connect(saveKeyMapButton_, &QToolButton::clicked, this, [this]() {
    if (!keyMap_.isEnabled()) {
      emit statusText(QStringLiteral("没有可保存的 keymap"));
      return;
    }

    if (saveKeyMapFile(keyMap_)) {
      emit statusText(QStringLiteral("已保存 keymap: %1").arg(keyMap_.name));
    } else {
      emit statusText(QStringLiteral("保存 keymap 失败: %1").arg(keyMap_.name));
    }
  });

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
  closeKeyMapAction_->setEnabled(true);
  saveKeyMapButton_->setEnabled(true);
  emit statusText(QStringLiteral("Keymap: %1").arg(keyMap_.name));
}

void VideoWindow::setKeyMapFile(const QString &filePath) {
  KeyMapData keyMap;
  if (!loadKeyMapFile(filePath, &keyMap)) {
    clearKeyMap();
    emit statusText(QStringLiteral("读取 keymap 失败: %1").arg(filePath));
    return;
  }

  setKeyMap(std::move(keyMap));
}

void VideoWindow::clearKeyMap() {
  keyMap_ = {};
  overlay_->clearKeyMap();
  editButton_->setChecked(false);
  closeKeyMapAction_->setEnabled(false);
  saveKeyMapButton_->setEnabled(false);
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
  const auto pointerId = static_cast<u64>(qHash(item.input));
  const auto position = relativeToDevicePosition(item.pos);

  emit controlMsg(touchDown(pointerId, position));

  if (item.action == KeyMapActionType::Tap) {
    emit controlMsg(touchUp(pointerId, position));
  }
}

void VideoWindow::sendMappedRelease(const KeyMapItem &item) {
  if (item.action == KeyMapActionType::Tap) {
    return;
  }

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
