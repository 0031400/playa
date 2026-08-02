#pragma once

#include "yuv_opengl_widget.hpp"
#include "scrcpy_session.hpp"
#include <QMainWindow>
#include <qaction.h>

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private:
  void startScrcpy();
  playa::scrcpy::YuvOpenGLWidget *videoWidget_ = nullptr;
  QAction *startAction_ = nullptr;
  QAction *stopAction_ = nullptr;
  playa::scrcpy::ScrcpySession session_;
};
