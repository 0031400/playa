#include "videowindow.hpp"

#include <QAction>
#include <QEvent>
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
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

  saveKeyMapButton_ = new QToolButton(this);
  saveKeyMapButton_->setText(QStringLiteral("保存"));
  saveKeyMapButton_->setEnabled(false);

  switchKeyMapButton_ = new QToolButton(this);
  switchKeyMapButton_->setText(QStringLiteral("切换"));
  switchKeyMapButton_->setPopupMode(QToolButton::InstantPopup);
  switchKeyMapMenu_ = new QMenu(switchKeyMapButton_);
  switchKeyMapButton_->setMenu(switchKeyMapMenu_);

  bar->addWidget(editButton_);
  bar->addWidget(saveKeyMapButton_);
  bar->addWidget(switchKeyMapButton_);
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

  connect(overlay_, &KeyMapOverlayWidget::keyMapChanged, this,
          [this](KeyMapData keyMap) {
            keyMap_ = std::move(keyMap);
            saveKeyMapFile(keyMap_);
          });

  connect(overlay_, &KeyMapOverlayWidget::statusText, this,
          &VideoWindow::statusText);

  syncStageGeometry();
  rebuildSwitchMenu();
}

void VideoWindow::setFrame(YuvFrame frame) {
  videoWidget_->setFrame(std::move(frame));
}

void VideoWindow::setKeyMapProfiles(QVector<KeyMapData> profiles) {
  keyMapProfiles_ = std::move(profiles);
  rebuildSwitchMenu();
}

void VideoWindow::setKeyMap(KeyMapData keyMap) {
  releaseJoystick();
  keyMap_ = std::move(keyMap);
  overlay_->setKeyMap(keyMap_);
  saveKeyMapButton_->setEnabled(true);
  rebuildSwitchMenu();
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
  releaseJoystick();
  keyMap_ = {};
  overlay_->clearKeyMap();
  editButton_->setChecked(false);
  saveKeyMapButton_->setEnabled(false);
  rebuildSwitchMenu();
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

void VideoWindow::focusOutEvent(QFocusEvent *event) {
  releaseJoystick();
  QWidget::focusOutEvent(event);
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

void VideoWindow::rebuildSwitchMenu() {
  if (!switchKeyMapMenu_) {
    return;
  }

  switchKeyMapMenu_->clear();

  auto *noneAction =
      switchKeyMapMenu_->addAction(QStringLiteral("不使用 keymap"));
  noneAction->setCheckable(true);
  noneAction->setChecked(!keyMap_.isEnabled());
  connect(noneAction, &QAction::triggered, this, &VideoWindow::clearKeyMap);

  if (!keyMapProfiles_.isEmpty()) {
    switchKeyMapMenu_->addSeparator();
  }

  for (const auto &profile : keyMapProfiles_) {
    auto *action = switchKeyMapMenu_->addAction(profile.name);
    action->setCheckable(true);
    action->setChecked(keyMap_.filePath == profile.filePath);
    connect(action, &QAction::triggered, this,
            [this, filePath = profile.filePath]() { setKeyMapFile(filePath); });
  }
}

void VideoWindow::resetJoystickState() {
  joystickUp_ = false;
  joystickDown_ = false;
  joystickLeft_ = false;
  joystickRight_ = false;
  joystickActive_ = false;
  joystickCurrentPos_ = {};
}

void VideoWindow::releaseJoystick() {
  if (!joystickActive_) {
    resetJoystickState();
    return;
  }

  emit controlMsg(touchUp(static_cast<u64>(qHash(QStringLiteral("Joystick_WASD"))),
                          relativeToDevicePosition(joystickCurrentPos_)));
  resetJoystickState();
}

void VideoWindow::updateJoystickTouch() {
  const auto *item = wasdJoystick();
  if (!item) {
    releaseJoystick();
    return;
  }

  if (!joystickUp_ && !joystickDown_ && !joystickLeft_ && !joystickRight_) {
    releaseJoystick();
    return;
  }

  const auto pointerId = static_cast<u64>(qHash(QStringLiteral("Joystick_WASD")));
  const QPointF target = joystickTarget(*item);

  if (!joystickActive_) {
    emit controlMsg(touchDown(pointerId, relativeToDevicePosition(item->pos)));
    joystickActive_ = true;
  }

  joystickCurrentPos_ = target;
  emit controlMsg(touchMove(pointerId, relativeToDevicePosition(target)));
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

QPointF VideoWindow::joystickTarget(const KeyMapItem &item) const {
  double dx = 0.0;
  double dy = 0.0;

  if (joystickLeft_) {
    dx -= 1.0;
  }
  if (joystickRight_) {
    dx += 1.0;
  }
  if (joystickUp_) {
    dy -= 1.0;
  }
  if (joystickDown_) {
    dy += 1.0;
  }

  const double length = std::sqrt(dx * dx + dy * dy);
  if (length > 0.0) {
    dx /= length;
    dy /= length;
  }

  return {std::clamp(item.pos.x() + dx * item.radius, 0.0, 1.0),
          std::clamp(item.pos.y() + dy * item.radius, 0.0, 1.0)};
}

const KeyMapItem *VideoWindow::wasdJoystick() const {
  if (!keyMap_.isEnabled()) {
    return nullptr;
  }

  return keyMap_.find(KeyMapInputType::Joystick, QStringLiteral("WASD"));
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

  if (wasdJoystick()) {
    bool *state = nullptr;
    switch (event->key()) {
    case Qt::Key_W:
      state = &joystickUp_;
      break;
    case Qt::Key_A:
      state = &joystickLeft_;
      break;
    case Qt::Key_S:
      state = &joystickDown_;
      break;
    case Qt::Key_D:
      state = &joystickRight_;
      break;
    default:
      break;
    }

    if (state) {
      if (*state != pressed) {
        *state = pressed;
        updateJoystickTouch();
      }
      event->accept();
      return true;
    }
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
