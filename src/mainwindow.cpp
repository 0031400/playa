#include "mainwindow.hpp"
#include <QToolBar>

#include "scrcpy_server.hpp"
#include "scrcpy_session.hpp"
#include "scrcpy_tunnel.hpp"
#include "video_decoder.hpp"
#include "yuv_opengl_widget.hpp"
#include <QStatusBar>
#include <qaction.h>
#include <qhashfunctions.h>
#include <qmainwindow.h>
#include <qobject.h>
#include <utility>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  resize(960, 540);
  videoWidget_ = new playa::scrcpy::YuvOpenGLWidget(this);
  setCentralWidget(videoWidget_);
  auto *toolbar = addToolBar(QStringLiteral("Scrcpy"));
  toolbar->setMovable(false);
  startAction_ = toolbar->addAction(QStringLiteral("Start"));
  stopAction_ = toolbar->addAction(QStringLiteral("Stop"));
  stopAction_->setEnabled(false);
  connect(startAction_, &QAction::triggered, this, &MainWindow::startScrcpy);
  connect(stopAction_, &QAction::triggered, this, [this]() {
    session_.stop();
    statusBar()->showMessage(QStringLiteral("Stopped"));
    startAction_->setEnabled(true);
    stopAction_->setEnabled(false);
  });
  connect(session_.videoDecoder(), &playa::scrcpy::VideoDecoder::frameReady,
          videoWidget_, &playa::scrcpy::YuvOpenGLWidget::setFrame);
  connect(&session_, &playa::scrcpy::ScrcpySession::connected, this,
          [this](playa::scrcpy::DeviceInfo info) {
            statusBar()->showMessage(
                QStringLiteral("Connected: %1").arg(info.name));
            startAction_->setEnabled(false);
            stopAction_->setEnabled(true);
          });
  connect(&session_, &playa::scrcpy::ScrcpySession::failed, this,
          [this](const QString &message) {
            statusBar()->showMessage(QStringLiteral("failed: %1").arg(message));
            startAction_->setEnabled(true);
            stopAction_->setEnabled(false);
          });
  connect(&session_, &playa::scrcpy::ScrcpySession::stopped, this, [this]() {
    statusBar()->showMessage(QStringLiteral("Stopped"));
    startAction_->setEnabled(true);
    stopAction_->setEnabled(false);
  });
  statusBar()->showMessage(QStringLiteral("Ready"));
}

void MainWindow::startScrcpy() {
  playa::scrcpy::ServerOptions options;
  options.serial = QStringLiteral("cd190141");
  options.adbPath = QStringLiteral("adb");
  options.serverLocalPath =
      QStringLiteral(R"(D:\file\cpp\qt\playa\build\scrcpy-server-v4.0)");
  options.localPort = 27183;
  options.videoBitRate = 20000000;
  options.serverVersion = QStringLiteral("4.0");
  options.control = true;
  options.audio = false;
  statusBar()->showMessage(QStringLiteral("Starting..."));
  startAction_->setEnabled(false);
  stopAction_->setEnabled(true);
  session_.start(std::move(options));
}
MainWindow::~MainWindow() = default;
