#pragma once

#include "adb_process.hpp"
#include "keymap.hpp"
#include "scrcpy_session.hpp"
#include "videowindow.hpp"

#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVector>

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

  void reloadKeyMaps();
  void createKeyMap();
  void renameSelectedKeyMap();
  void deleteSelectedKeyMap();
  void applySelectedKeyMap();
  [[nodiscard]] int selectedKeyMapIndex() const;
  void scheduleReconnect();
  void reconnectDevice();
  QString keyMapDirPath() const;

  QLineEdit *adbPathEdit_ = nullptr;
  QLineEdit *serverLocalPathEdit_ = nullptr;
  QSpinBox *videoBitRateSpin_ = nullptr;

  QPushButton *saveButton_ = nullptr;
  QPushButton *refreshButton_ = nullptr;
  QPushButton *reloadKeyMapButton_ = nullptr;
  QPushButton *addKeyMapButton_ = nullptr;
  QPushButton *renameKeyMapButton_ = nullptr;
  QPushButton *deleteKeyMapButton_ = nullptr;
  QPushButton *noKeyMapButton_ = nullptr;

  QListWidget *deviceList_ = nullptr;
  QListWidget *keyMapList_ = nullptr;

  playa::adb::AdbProcess devicesAdb_;
  playa::scrcpy::ScrcpySession session_;

  QVector<playa::scrcpy::KeyMapData> keyMaps_;
  playa::scrcpy::VideoWindow *videoWindow_ = nullptr;
  QTimer reconnectTimer_;
  QString reconnectSerial_;
  bool reconnectEnabled_ = false;
  bool startingSession_ = false;
};
