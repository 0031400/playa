#include "mainwindow.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidgetItem>
#include <QLatin1StringView>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QStatusBar>
#include <QDateTime>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

namespace {

constexpr auto kSettingsGroup = "scrcpy";
constexpr auto kAdbPathKey = "adbPath";
constexpr auto kServerLocalPathKey = "serverLocalPath";
constexpr auto kVideoBitRateKey = "videoBitRate";

QString settingsFilePath() {
  QDir dataDir(QCoreApplication::applicationDirPath());
  if (!dataDir.exists(QStringLiteral("data"))) {
    dataDir.mkdir(QStringLiteral("data"));
  }
  dataDir.cd(QStringLiteral("data"));
  return dataDir.filePath(QStringLiteral("config.ini"));
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  resize(720, 520);
  setWindowTitle(QStringLiteral("Playa Device Manager"));

  auto *central = new QWidget(this);
  auto *rootLayout = new QVBoxLayout(central);

  auto *formLayout = new QFormLayout;

  adbPathEdit_ = new QLineEdit(this);
  serverLocalPathEdit_ = new QLineEdit(this);

  videoBitRateSpin_ = new QSpinBox(this);
  videoBitRateSpin_->setRange(1, 100);
  videoBitRateSpin_->setSingleStep(1);
  videoBitRateSpin_->setSuffix(QStringLiteral(" Mbps"));

  formLayout->addRow(QStringLiteral("adb path"), adbPathEdit_);
  formLayout->addRow(QStringLiteral("serverLocalPath"), serverLocalPathEdit_);
  formLayout->addRow(QStringLiteral("videoBitRate"), videoBitRateSpin_);
  rootLayout->addLayout(formLayout);

  auto *buttonLayout = new QHBoxLayout;

  saveButton_ = new QPushButton(QStringLiteral("保存设置"), this);
  refreshButton_ = new QPushButton(QStringLiteral("刷新设备"), this);
  reloadKeyMapButton_ = new QPushButton(QStringLiteral("刷新 keymap"), this);

  buttonLayout->addWidget(saveButton_);
  buttonLayout->addWidget(refreshButton_);
  buttonLayout->addWidget(reloadKeyMapButton_);
  buttonLayout->addStretch();

  rootLayout->addLayout(buttonLayout);

  rootLayout->addWidget(
      new QLabel(QStringLiteral("设备列表（双击 serial 打开）"), this));

  deviceList_ = new QListWidget(this);
  rootLayout->addWidget(deviceList_, 1);

  rootLayout->addWidget(new QLabel(QStringLiteral("Keymap（双击选择）"), this));

  auto *keyMapButtonLayout = new QHBoxLayout;
  addKeyMapButton_ = new QPushButton(QStringLiteral("新增"), this);
  renameKeyMapButton_ = new QPushButton(QStringLiteral("重命名"), this);
  deleteKeyMapButton_ = new QPushButton(QStringLiteral("删除"), this);

  keyMapButtonLayout->addWidget(addKeyMapButton_);
  keyMapButtonLayout->addWidget(renameKeyMapButton_);
  keyMapButtonLayout->addWidget(deleteKeyMapButton_);
  keyMapButtonLayout->addStretch();
  rootLayout->addLayout(keyMapButtonLayout);

  keyMapList_ = new QListWidget(this);
  rootLayout->addWidget(keyMapList_, 1);

  noKeyMapButton_ = new QPushButton(QStringLiteral("不使用 keymap"), this);
  rootLayout->addWidget(noKeyMapButton_);

  setCentralWidget(central);

  loadSettings();

  connect(saveButton_, &QPushButton::clicked, this, [this]() {
    saveSettings();
    statusBar()->showMessage(QStringLiteral("Settings saved"));
  });

  connect(refreshButton_, &QPushButton::clicked, this,
          &MainWindow::refreshDevices);

  connect(reloadKeyMapButton_, &QPushButton::clicked, this,
          &MainWindow::reloadKeyMaps);
  connect(addKeyMapButton_, &QPushButton::clicked, this,
          &MainWindow::createKeyMap);
  connect(renameKeyMapButton_, &QPushButton::clicked, this,
          &MainWindow::renameSelectedKeyMap);
  connect(deleteKeyMapButton_, &QPushButton::clicked, this,
          &MainWindow::deleteSelectedKeyMap);

  connect(deviceList_, &QListWidget::itemDoubleClicked, this,
          [this](QListWidgetItem *item) {
            if (item) {
              openDevice(item->text());
            }
          });

  connect(keyMapList_, &QListWidget::itemClicked, this,
          [this](QListWidgetItem *) { applySelectedKeyMap(); });

  connect(keyMapList_, &QListWidget::itemDoubleClicked, this,
          [this](QListWidgetItem *) { applySelectedKeyMap(); });

  connect(noKeyMapButton_, &QPushButton::clicked, this, [this]() {
    keyMapList_->clearSelection();
    keyMapList_->setCurrentRow(0);

    if (videoWindow_) {
      videoWindow_->clearKeyMap();
    }
  });

  connect(&devicesAdb_, &playa::adb::AdbProcess::finished, this,
          [this](int exitCode, QByteArray output, QByteArray errorOutput) {
            refreshButton_->setEnabled(true);

            if (exitCode != 0) {
              statusBar()->showMessage(
                  QStringLiteral("adb devices failed: %1")
                      .arg(QString::fromUtf8(errorOutput).trimmed()));
              return;
            }

            updateDeviceList(output);
          });

  connect(&devicesAdb_, &playa::adb::AdbProcess::errorOccurred, this,
          [this](const QString &message) {
            refreshButton_->setEnabled(true);
            statusBar()->showMessage(
                QStringLiteral("adb error: %1").arg(message));
          });

  connect(session_.videoDecoder(), &playa::scrcpy::VideoDecoder::frameReady,
          this, [this](playa::scrcpy::YuvFrame frame) {
            if (videoWindow_) {
              videoWindow_->setFrame(std::move(frame));
            }
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::connected, this,
          [this](playa::scrcpy::DeviceInfo info) {
            reconnectTimer_.stop();
            statusBar()->showMessage(
                QStringLiteral("Connected: %1").arg(info.name));
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::failed, this,
          [this](const QString &message) {
            statusBar()->showMessage(QStringLiteral("failed: %1").arg(message));
            scheduleReconnect();
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::stopped, this,
          [this]() {
            statusBar()->showMessage(QStringLiteral("Stopped"));
            scheduleReconnect();
          });

  reconnectTimer_.setInterval(1000);
  reconnectTimer_.setSingleShot(true);
  connect(&reconnectTimer_, &QTimer::timeout, this,
          &MainWindow::reconnectDevice);

  reloadKeyMaps();

  statusBar()->showMessage(QStringLiteral("Ready"));
  refreshDevices();
}

MainWindow::~MainWindow() {
  reconnectEnabled_ = false;
  reconnectTimer_.stop();
  session_.stop();
}

void MainWindow::loadSettings() {
  QSettings settings(settingsFilePath(), QSettings::IniFormat);
  settings.beginGroup(QLatin1StringView(kSettingsGroup));

  adbPathEdit_->setText(
      settings.value(QLatin1StringView(kAdbPathKey), QStringLiteral("adb"))
          .toString());

  serverLocalPathEdit_->setText(
      settings.value(QLatin1StringView(kServerLocalPathKey)).toString());

  videoBitRateSpin_->setValue(
      settings.value(QLatin1StringView(kVideoBitRateKey), 8).toInt());

  settings.endGroup();
}

void MainWindow::saveSettings() const {
  QSettings settings(settingsFilePath(), QSettings::IniFormat);
  settings.beginGroup(QLatin1StringView(kSettingsGroup));

  settings.setValue(QLatin1StringView(kAdbPathKey),
                    adbPathEdit_->text().trimmed());
  settings.setValue(QLatin1StringView(kServerLocalPathKey),
                    serverLocalPathEdit_->text().trimmed());
  settings.setValue(QLatin1StringView(kVideoBitRateKey),
                    videoBitRateSpin_->value());

  settings.endGroup();
}

void MainWindow::refreshDevices() {
  deviceList_->clear();
  refreshButton_->setEnabled(false);

  statusBar()->showMessage(QStringLiteral("Refreshing devices..."));

  devicesAdb_.setAdbPath(adbPathEdit_->text().trimmed());
  devicesAdb_.devices();
}

void MainWindow::updateDeviceList(const QByteArray &output) {
  const QString text = QString::fromUtf8(output);
  const QStringList lines = text.split(
      QRegularExpression(QStringLiteral("\\r?\\n")), Qt::SkipEmptyParts);
  const QRegularExpression deviceLine(QStringLiteral("^(.+?)\\s+device\\b"));

  for (const QString &line : lines) {
    if (line.startsWith(QStringLiteral("List of devices"))) {
      continue;
    }

    const QRegularExpressionMatch match = deviceLine.match(line);
    if (match.hasMatch()) {
      deviceList_->addItem(match.captured(1).trimmed());
    }
  }

  statusBar()->showMessage(
      QStringLiteral("Devices: %1").arg(deviceList_->count()));
}

playa::scrcpy::ServerOptions
MainWindow::makeOptions(const QString &serial) const {
  playa::scrcpy::ServerOptions options;

  options.serial = serial;
  options.adbPath = adbPathEdit_->text().trimmed();
  options.serverLocalPath = serverLocalPathEdit_->text().trimmed();
  options.localPort = 27183;
  options.videoBitRate =
      static_cast<quint32>(videoBitRateSpin_->value()) * 1000000;
  options.serverVersion = QStringLiteral("4.0");
  options.control = true;
  options.audio = false;

  return options;
}

void MainWindow::openDevice(const QString &serial) {
  if (!videoWindow_) {
    videoWindow_ = new playa::scrcpy::VideoWindow;
    videoWindow_->setAttribute(Qt::WA_DeleteOnClose);

    connect(videoWindow_, &QObject::destroyed, this, [this]() {
      reconnectEnabled_ = false;
      reconnectTimer_.stop();
      reconnectSerial_.clear();
      session_.stop();
      videoWindow_ = nullptr;
    });

    connect(videoWindow_, &playa::scrcpy::VideoWindow::controlMsg, this,
            [this](const playa::scrcpy::ControlMsg &msg) {
              session_.controlSocket()->send(msg);
            });

    connect(videoWindow_, &playa::scrcpy::VideoWindow::statusText, this,
            [this](const QString &text) { statusBar()->showMessage(text); });
  }

  videoWindow_->resize(960, 540);
  videoWindow_->setWindowTitle(serial);
  videoWindow_->show();
  videoWindow_->raise();
  videoWindow_->activateWindow();
  reconnectSerial_ = serial;
  reconnectEnabled_ = true;
  reconnectTimer_.stop();

  const int keyMapIndex = keyMapList_->currentRow();
  if (keyMapIndex <= 0) {
    videoWindow_->clearKeyMap();
  } else if (keyMapIndex - 1 < keyMaps_.size()) {
    videoWindow_->setKeyMapFile(keyMaps_[keyMapIndex - 1].filePath);
  }

  statusBar()->showMessage(QStringLiteral("Starting %1...").arg(serial));
  startingSession_ = true;
  session_.start(makeOptions(serial));
  startingSession_ = false;
}

void MainWindow::scheduleReconnect() {
  if (!reconnectEnabled_ || startingSession_ || !videoWindow_ ||
      reconnectSerial_.isEmpty()) {
    return;
  }

  if (reconnectTimer_.isActive()) {
    return;
  }

  statusBar()->showMessage(
      QStringLiteral("连接断开，1 秒后重连: %1").arg(reconnectSerial_));
  reconnectTimer_.start();
}

void MainWindow::reconnectDevice() {
  if (!reconnectEnabled_ || !videoWindow_ || reconnectSerial_.isEmpty()) {
    return;
  }

  statusBar()->showMessage(
      QStringLiteral("正在重连: %1").arg(reconnectSerial_));

  startingSession_ = true;
  session_.start(makeOptions(reconnectSerial_));
  startingSession_ = false;
}

QString MainWindow::keyMapDirPath() const {
  QDir dir(QCoreApplication::applicationDirPath());
  dir.mkpath(QStringLiteral("data/keymap"));
  dir.cd(QStringLiteral("data/keymap"));
  return dir.absolutePath();
}

void MainWindow::reloadKeyMaps() {
  const int previousRow = keyMapList_->currentRow();
  keyMaps_ = playa::scrcpy::loadKeyMapProfiles(keyMapDirPath());

  keyMapList_->clear();
  keyMapList_->addItem(QStringLiteral("不使用 keymap"));
  for (const auto &keyMap : keyMaps_) {
    keyMapList_->addItem(keyMap.name);
  }

  const int row = previousRow >= 0 && previousRow < keyMapList_->count()
                      ? previousRow
                      : 0;
  keyMapList_->setCurrentRow(row);

  statusBar()->showMessage(QStringLiteral("Keymaps: %1").arg(keyMaps_.size()));
}

void MainWindow::createKeyMap() {
  bool ok = false;
  const QString name =
      QInputDialog::getText(this, QStringLiteral("新增 keymap"),
                            QStringLiteral("名称"), QLineEdit::Normal,
                            QStringLiteral("新 keymap"), &ok)
          .trimmed();
  if (!ok || name.isEmpty()) {
    return;
  }

  playa::scrcpy::KeyMapData keyMap;
  keyMap.name = name;
  keyMap.filePath =
      QDir(keyMapDirPath())
          .filePath(QStringLiteral("keymap_%1.json")
                        .arg(QDateTime::currentMSecsSinceEpoch()));

  if (!playa::scrcpy::saveKeyMapFile(keyMap)) {
    statusBar()->showMessage(QStringLiteral("新增 keymap 失败"));
    return;
  }

  reloadKeyMaps();
  keyMapList_->setCurrentRow(keyMapList_->count() - 1);
  applySelectedKeyMap();
}

void MainWindow::renameSelectedKeyMap() {
  const int index = selectedKeyMapIndex();
  if (index < 0 || index >= keyMaps_.size()) {
    return;
  }

  bool ok = false;
  const QString name =
      QInputDialog::getText(this, QStringLiteral("重命名 keymap"),
                            QStringLiteral("名称"), QLineEdit::Normal,
                            keyMaps_[index].name, &ok)
          .trimmed();
  if (!ok || name.isEmpty()) {
    return;
  }

  playa::scrcpy::KeyMapData keyMap;
  if (!playa::scrcpy::loadKeyMapFile(keyMaps_[index].filePath, &keyMap)) {
    statusBar()->showMessage(QStringLiteral("读取 keymap 失败"));
    return;
  }

  keyMap.name = name;
  if (!playa::scrcpy::saveKeyMapFile(keyMap)) {
    statusBar()->showMessage(QStringLiteral("重命名 keymap 失败"));
    return;
  }

  reloadKeyMaps();
  keyMapList_->setCurrentRow(index + 1);
  applySelectedKeyMap();
}

void MainWindow::deleteSelectedKeyMap() {
  const int index = selectedKeyMapIndex();
  if (index < 0 || index >= keyMaps_.size()) {
    return;
  }

  const auto answer = QMessageBox::question(
      this, QStringLiteral("删除 keymap"),
      QStringLiteral("确定删除 \"%1\"？").arg(keyMaps_[index].name));
  if (answer != QMessageBox::Yes) {
    return;
  }

  if (!QFile::remove(keyMaps_[index].filePath)) {
    statusBar()->showMessage(QStringLiteral("删除 keymap 失败"));
    return;
  }

  reloadKeyMaps();
  keyMapList_->setCurrentRow(0);
  applySelectedKeyMap();
}

void MainWindow::applySelectedKeyMap() {
  if (!videoWindow_) {
    return;
  }

  const int index = selectedKeyMapIndex();
  if (index >= 0 && index < keyMaps_.size()) {
    videoWindow_->setKeyMapFile(keyMaps_[index].filePath);
  } else {
    videoWindow_->clearKeyMap();
  }
}

int MainWindow::selectedKeyMapIndex() const {
  return keyMapList_->currentRow() - 1;
}
