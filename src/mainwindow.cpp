#include "mainwindow.hpp"

#include "scrcpy_server.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLatin1StringView>
#include <QRegularExpression>
#include <QSettings>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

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
  resize(720, 480);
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
  buttonLayout->addWidget(saveButton_);
  buttonLayout->addWidget(refreshButton_);
  buttonLayout->addStretch();
  rootLayout->addLayout(buttonLayout);

  rootLayout->addWidget(
      new QLabel(QStringLiteral("设备列表（双击 serial 打开）"), this));
  deviceList_ = new QListWidget(this);
  rootLayout->addWidget(deviceList_, 1);

  setCentralWidget(central);

  loadSettings();

  connect(saveButton_, &QPushButton::clicked, this, [this]() {
    saveSettings();
    statusBar()->showMessage(QStringLiteral("Settings saved"));
  });

  connect(refreshButton_, &QPushButton::clicked, this,
          &MainWindow::refreshDevices);

  connect(deviceList_, &QListWidget::itemDoubleClicked, this,
          [this](QListWidgetItem *item) {
            if (item) {
              openDevice(item->text());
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
            if (videoWidget_) {
              videoWidget_->setFrame(std::move(frame));
            }
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::connected, this,
          [this](playa::scrcpy::DeviceInfo info) {
            statusBar()->showMessage(
                QStringLiteral("Connected: %1").arg(info.name));
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::failed, this,
          [this](const QString &message) {
            statusBar()->showMessage(QStringLiteral("failed: %1").arg(message));
          });

  connect(&session_, &playa::scrcpy::ScrcpySession::stopped, this,
          [this]() { statusBar()->showMessage(QStringLiteral("Stopped")); });

  statusBar()->showMessage(QStringLiteral("Ready"));
  refreshDevices();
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

  if (!videoWidget_) {
    videoWidget_ = new playa::scrcpy::YuvOpenGLWidget;
    videoWidget_->setAttribute(Qt::WA_DeleteOnClose);
    connect(videoWidget_, &QObject::destroyed, this, [this]() {
      session_.stop();
      videoWidget_ = nullptr;
    });
    connect(videoWidget_, &playa::scrcpy::YuvOpenGLWidget::controlMsg, this,
            [this](const playa::scrcpy::ControlMsg &msg) {
              session_.controlSocket()->send(msg);
            });
  }

  videoWidget_->resize(960, 540);
  videoWidget_->setWindowTitle(serial);
  videoWidget_->show();
  videoWidget_->raise();
  videoWidget_->activateWindow();

  statusBar()->showMessage(QStringLiteral("Starting %1...").arg(serial));
  session_.start(makeOptions(serial));
}

MainWindow::~MainWindow() { session_.stop(); }