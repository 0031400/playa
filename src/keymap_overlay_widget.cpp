#include "keymap_overlay_widget.hpp"

#include <QAction>
#include <QDialog>
#include <QGridLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace playa::scrcpy {
namespace {

constexpr double kHitRadius = 22.0;

QString mouseInputName(Qt::MouseButton button) {
  return button == Qt::RightButton ? QStringLiteral("RightButton")
                                   : QStringLiteral("LeftButton");
}

QString mouseLabel(Qt::MouseButton button) {
  return button == Qt::RightButton ? QStringLiteral("右键")
                                   : QStringLiteral("左键");
}

QString mouseLabel(const QString &input) {
  return input == QStringLiteral("RightButton") ? QStringLiteral("右键")
                                                : QStringLiteral("左键");
}

QString actionLabel(KeyMapActionType action) {
  return action == KeyMapActionType::Tap ? QStringLiteral("单击")
                                         : QStringLiteral("长按");
}

} // namespace

KeyMapOverlayWidget::KeyMapOverlayWidget(YuvOpenGLWidget *videoWidget,
                                         QWidget *parent)
    : QWidget(parent), videoWidget_(videoWidget) {
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
  setAttribute(Qt::WA_TranslucentBackground, true);
  setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void KeyMapOverlayWidget::setKeyMap(KeyMapData keyMap) {
  keyMap_ = std::move(keyMap);
  clearPending();
  update();
}

const KeyMapData &KeyMapOverlayWidget::keyMap() const {
  return keyMap_;
}

void KeyMapOverlayWidget::clearKeyMap() {
  keyMap_ = {};
  clearPending();
  update();
}

void KeyMapOverlayWidget::setEditMode(bool enabled) {
  editMode_ = enabled;
  setAttribute(Qt::WA_TransparentForMouseEvents, !enabled);

  if (enabled) {
    setFocus();
  } else {
    clearPending();
  }

  update();
}

bool KeyMapOverlayWidget::editMode() const {
  return editMode_;
}

void KeyMapOverlayWidget::setShowOverlay(bool enabled) {
  showOverlay_ = enabled;
  update();
}

bool KeyMapOverlayWidget::showOverlay() const {
  return showOverlay_;
}

void KeyMapOverlayWidget::beginKeyBinding(const QString &input,
                                          const QString &label,
                                          KeyMapActionType action,
                                          QPointF overlayPos) {
  pendingType_ = KeyMapInputType::Key;
  pendingAction_ = action;
  pendingInput_ = input;
  pendingLabel_ = label;

  setEditMode(true);
  commitPendingAt(overlayPos);
}

void KeyMapOverlayWidget::beginMouseBinding(Qt::MouseButton button,
                                            KeyMapActionType action,
                                            QPointF overlayPos) {
  pendingType_ = KeyMapInputType::Mouse;
  pendingAction_ = action;
  pendingInput_ = mouseInputName(button);
  pendingLabel_ =
      QStringLiteral("%1 %2").arg(mouseLabel(button), actionLabel(action));

  setEditMode(true);
  commitPendingAt(overlayPos);
}

void KeyMapOverlayWidget::beginMouseBinding(Qt::MouseButton button) {
  pendingType_ = KeyMapInputType::Mouse;
  pendingAction_ = KeyMapActionType::Hold;
  pendingInput_ = mouseInputName(button);
  pendingLabel_ = mouseLabel(button);

  setEditMode(true);
  emit statusText(QStringLiteral("点击画面位置绑定 %1").arg(pendingLabel_));
}

void KeyMapOverlayWidget::addWasdJoystick(QPointF overlayPos) {
  keyMap_.upsert(KeyMapInputType::Joystick, QStringLiteral("WASD"),
                 QStringLiteral("WASD 摇杆"), KeyMapActionType::Hold,
                 toRelative(overlayPos), 0.12);
  emit keyMapChanged(keyMap_);
  emit statusText(QStringLiteral("已添加 WASD 摇杆"));
  update();
}

void KeyMapOverlayWidget::paintEvent(QPaintEvent *event) {
  Q_UNUSED(event);

  if ((!showOverlay_ && !editMode_) || !videoWidget_) {
    return;
  }

  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, true);

  const QRect videoRect = videoWidget_->renderedVideoRect();
  painter.setClipRect(videoRect);

  if (editMode_) {
    painter.fillRect(videoRect, QColor(0, 0, 0, 35));
  }

  QPen pen(QColor(255, 255, 255, 220));
  pen.setWidth(2);
  painter.setPen(pen);
  painter.setBrush(QColor(30, 144, 255, 180));

  const QFontMetrics metrics(painter.font());

  for (const auto &item : keyMap_.items) {
    const QPointF center = toOverlayPoint(item.pos);
    if (item.type == KeyMapInputType::Joystick) {
      const QRect videoRect = videoWidget_->renderedVideoRect();
      const double radius =
          item.radius * std::min(videoRect.width(), videoRect.height());
      painter.setPen(QPen(QColor(255, 255, 255, 120), 2));
      painter.setBrush(QColor(30, 144, 255, 45));
      painter.drawEllipse(center, radius, radius);
      painter.setPen(pen);
      painter.setBrush(QColor(30, 144, 255, 180));
    }

    const QRectF circle(center.x() - 16.0, center.y() - 16.0, 32.0, 32.0);

    painter.drawEllipse(circle);

    const QString label = item.label.isEmpty() ? item.input : item.label;
    const QSize textSize(metrics.horizontalAdvance(label) + 14,
                         metrics.height() + 8);
    const QRectF labelRect(center.x() + 20.0, center.y() - textSize.height() / 2.0,
                           textSize.width(), textSize.height());

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 170));
    painter.drawRoundedRect(labelRect, 4.0, 4.0);

    painter.setPen(QColor(255, 255, 255));
    painter.drawText(labelRect, Qt::AlignCenter, label);

    painter.setPen(pen);
    painter.setBrush(QColor(30, 144, 255, 180));
  }

  if (editMode_ && !pendingLabel_.isEmpty()) {
    painter.setClipRect(rect());
    painter.setPen(QColor(255, 255, 255));
    painter.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignLeft | Qt::AlignTop,
                     QStringLiteral("待绑定: %1").arg(pendingLabel_));
  }
}

void KeyMapOverlayWidget::mousePressEvent(QMouseEvent *event) {
  if (!editMode_) {
    event->ignore();
    return;
  }

  if (event->button() == Qt::RightButton) {
    const int index = hitTest(event->position());
    if (index >= 0) {
      showItemContextMenu(index, event->globalPosition().toPoint());
    } else {
      showContextMenu(event->position(), event->globalPosition().toPoint());
    }
    event->accept();
    return;
  }

  if (event->button() != Qt::LeftButton) {
    event->ignore();
    return;
  }

  if (!pendingInput_.isEmpty()) {
    commitPendingAt(event->position());
    event->accept();
    return;
  }

  draggingIndex_ = hitTest(event->position());
  if (draggingIndex_ >= 0) {
    event->accept();
    return;
  }

  emit statusText(QStringLiteral("按键盘按键或点击“添加左键/添加右键”后再点位置"));
  event->accept();
}

void KeyMapOverlayWidget::mouseMoveEvent(QMouseEvent *event) {
  if (!editMode_ || draggingIndex_ < 0 || draggingIndex_ >= keyMap_.items.size()) {
    event->ignore();
    return;
  }

  keyMap_.items[draggingIndex_].pos = toRelative(event->position());
  emit keyMapChanged(keyMap_);
  update();
  event->accept();
}

void KeyMapOverlayWidget::mouseReleaseEvent(QMouseEvent *event) {
  if (draggingIndex_ >= 0) {
    draggingIndex_ = -1;
    event->accept();
    return;
  }

  event->ignore();
}

void KeyMapOverlayWidget::keyPressEvent(QKeyEvent *event) {
  if (!editMode_) {
    QWidget::keyPressEvent(event);
    return;
  }

  if (event->key() == Qt::Key_Escape) {
    clearPending();
    emit statusText(QStringLiteral("已取消绑定"));
    event->accept();
    return;
  }

  setPendingKey(event);
  event->accept();
}

QPointF KeyMapOverlayWidget::toRelative(QPointF overlayPos) const {
  const QRect videoRect = videoWidget_->renderedVideoRect();

  if (videoRect.width() <= 0 || videoRect.height() <= 0) {
    return {};
  }

  const double x =
      (overlayPos.x() - videoRect.x()) / static_cast<double>(videoRect.width());
  const double y =
      (overlayPos.y() - videoRect.y()) / static_cast<double>(videoRect.height());

  return {std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0)};
}

QPointF KeyMapOverlayWidget::toOverlayPoint(QPointF relativePos) const {
  const QRect videoRect = videoWidget_->renderedVideoRect();

  return {videoRect.x() + relativePos.x() * videoRect.width(),
          videoRect.y() + relativePos.y() * videoRect.height()};
}

int KeyMapOverlayWidget::hitTest(QPointF overlayPos) const {
  for (int i = keyMap_.items.size() - 1; i >= 0; --i) {
    const QPointF center = toOverlayPoint(keyMap_.items[i].pos);
    const QPointF delta = center - overlayPos;

    if (delta.x() * delta.x() + delta.y() * delta.y() <=
        kHitRadius * kHitRadius) {
      return i;
    }
  }

  return -1;
}

void KeyMapOverlayWidget::commitPendingAt(QPointF overlayPos) {
  if (pendingInput_.isEmpty()) {
    return;
  }

  keyMap_.upsert(pendingType_, pendingInput_, pendingLabel_, pendingAction_,
                 toRelative(overlayPos));
  emit keyMapChanged(keyMap_);

  emit statusText(QStringLiteral("已绑定: %1").arg(pendingLabel_));

  clearPending();
  update();
}

void KeyMapOverlayWidget::clearPending() {
  pendingInput_.clear();
  pendingLabel_.clear();
  pendingType_ = KeyMapInputType::Key;
  pendingAction_ = KeyMapActionType::Hold;
  draggingIndex_ = -1;
}

void KeyMapOverlayWidget::setPendingKey(QKeyEvent *event) {
  const QString keyText = QKeySequence(event->key()).toString();

  if (keyText.isEmpty()) {
    return;
  }

  pendingType_ = KeyMapInputType::Key;
  pendingInput_ = QStringLiteral("Key_%1").arg(keyText);
  pendingLabel_ = keyText;

  emit statusText(QStringLiteral("点击画面位置绑定按键 %1").arg(pendingLabel_));
}

void KeyMapOverlayWidget::showContextMenu(QPointF overlayPos, QPoint globalPos) {
  QMenu menu(this);

  auto *keyboardHold = menu.addAction(QStringLiteral("键盘按键 - 长按"));
  auto *keyboardTap = menu.addAction(QStringLiteral("键盘按键 - 单击"));
  menu.addSeparator();
  auto *leftHold = menu.addAction(QStringLiteral("左键 - 长按"));
  auto *leftTap = menu.addAction(QStringLiteral("左键 - 单击"));
  auto *rightHold = menu.addAction(QStringLiteral("右键 - 长按"));
  auto *rightTap = menu.addAction(QStringLiteral("右键 - 单击"));
  menu.addSeparator();
  auto *wasdJoystick = menu.addAction(QStringLiteral("WASD 摇杆"));

  QAction *selected = menu.exec(globalPos);
  if (!selected) {
    return;
  }

  if (selected == keyboardHold) {
    showVirtualKeyboard(overlayPos, KeyMapActionType::Hold);
  } else if (selected == keyboardTap) {
    showVirtualKeyboard(overlayPos, KeyMapActionType::Tap);
  } else if (selected == leftHold) {
    beginMouseBinding(Qt::LeftButton, KeyMapActionType::Hold, overlayPos);
  } else if (selected == leftTap) {
    beginMouseBinding(Qt::LeftButton, KeyMapActionType::Tap, overlayPos);
  } else if (selected == rightHold) {
    beginMouseBinding(Qt::RightButton, KeyMapActionType::Hold, overlayPos);
  } else if (selected == rightTap) {
    beginMouseBinding(Qt::RightButton, KeyMapActionType::Tap, overlayPos);
  } else if (selected == wasdJoystick) {
    addWasdJoystick(overlayPos);
  }
}

void KeyMapOverlayWidget::showItemContextMenu(int index, QPoint globalPos) {
  if (index < 0 || index >= keyMap_.items.size()) {
    return;
  }

  QMenu menu(this);
  auto *setKey = menu.addAction(QStringLiteral("设置键盘按键"));
  menu.addSeparator();
  auto *hold = menu.addAction(QStringLiteral("类型: 长按"));
  auto *tap = menu.addAction(QStringLiteral("类型: 单击"));
  menu.addSeparator();
  auto *remove = menu.addAction(QStringLiteral("删除"));

  QAction *selected = menu.exec(globalPos);
  if (!selected) {
    return;
  }

  auto &item = keyMap_.items[index];
  if (selected == setKey) {
    if (item.type == KeyMapInputType::Joystick) {
      emit statusText(QStringLiteral("WASD 摇杆不需要设置单个按键"));
      return;
    }
    showVirtualKeyboard(toOverlayPoint(item.pos), item.action, index);
  } else if (selected == hold) {
    if (item.type == KeyMapInputType::Joystick) {
      return;
    }
    item.action = KeyMapActionType::Hold;
    item.label = item.type == KeyMapInputType::Mouse
                     ? QStringLiteral("%1 %2")
                           .arg(mouseLabel(item.input), actionLabel(item.action))
                     : item.label;
    emit keyMapChanged(keyMap_);
    update();
  } else if (selected == tap) {
    if (item.type == KeyMapInputType::Joystick) {
      return;
    }
    item.action = KeyMapActionType::Tap;
    item.label = item.type == KeyMapInputType::Mouse
                     ? QStringLiteral("%1 %2")
                           .arg(mouseLabel(item.input), actionLabel(item.action))
                     : item.label;
    emit keyMapChanged(keyMap_);
    update();
  } else if (selected == remove) {
    keyMap_.items.removeAt(index);
    emit keyMapChanged(keyMap_);
    update();
    emit statusText(QStringLiteral("已删除 keymap 项"));
  }
}

void KeyMapOverlayWidget::showVirtualKeyboard(QPointF overlayPos,
                                              KeyMapActionType action,
                                              int replaceIndex) {
  auto *dialog = new QDialog(this);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(QStringLiteral("选择按键"));

  auto *root = new QVBoxLayout(dialog);
  auto *grid = new QGridLayout;
  root->addLayout(grid);

  const QStringList keys = {
      QStringLiteral("Esc"),   QStringLiteral("Tab"), QStringLiteral("Q"),
      QStringLiteral("W"),     QStringLiteral("E"),   QStringLiteral("R"),
      QStringLiteral("A"),     QStringLiteral("S"),   QStringLiteral("D"),
      QStringLiteral("F"),     QStringLiteral("G"),   QStringLiteral("Z"),
      QStringLiteral("X"),     QStringLiteral("C"),   QStringLiteral("V"),
      QStringLiteral("Space"), QStringLiteral("Shift"), QStringLiteral("Ctrl"),
      QStringLiteral("Alt"),
  };

  constexpr int kColumns = 6;
  for (int i = 0; i < keys.size(); ++i) {
    const QString key = keys[i];
    auto *button = new QPushButton(key, dialog);
    grid->addWidget(button, i / kColumns, i % kColumns);
    connect(button, &QPushButton::clicked, this, [this, dialog, key, action,
                                                  overlayPos, replaceIndex]() {
      const QString input = QStringLiteral("Key_%1").arg(key);
      if (replaceIndex >= 0 && replaceIndex < keyMap_.items.size()) {
        auto &item = keyMap_.items[replaceIndex];
        item.type = KeyMapInputType::Key;
        item.action = action;
        item.input = input;
        item.label = key;
        emit keyMapChanged(keyMap_);
        emit statusText(QStringLiteral("已绑定: %1").arg(key));
        update();
      } else {
        beginKeyBinding(input, key, action, overlayPos);
      }
      dialog->accept();
    });
  }

  dialog->open();
}

} // namespace playa::scrcpy
