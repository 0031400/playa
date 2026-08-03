#pragma once

#include "adb_process.hpp"
#include "scrcpy_session.hpp"
#include "yuv_opengl_widget.hpp"

#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QSpinBox>

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private:
  void loadSettings();
  void saveSettings() const;
  void refreshDevices();
  void updateDeviceList(const QByteArray &output);
  void openDevice(const QString &serial);
  playa::scrcpy::ServerOptions makeOptions(const QString &serial) const;

  QLineEdit *adbPathEdit_ = nullptr;
  QLineEdit *serverLocalPathEdit_ = nullptr;
  QSpinBox *videoBitRateSpin_ = nullptr;
  QPushButton *saveButton_ = nullptr;
  QPushButton *refreshButton_ = nullptr;
  QListWidget *deviceList_ = nullptr;

  playa::adb::AdbProcess devicesAdb_;
  playa::scrcpy::YuvOpenGLWidget *videoWidget_ = nullptr;
  playa::scrcpy::ScrcpySession session_;
};