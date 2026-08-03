#pragma once

#include "yuv_frame.hpp"

#include "control_msg.hpp"
#include <QOpenGLBuffer>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <qopenglbuffer.h>
#include <qopenglfunctions.h>
#include <qopenglshaderprogram.h>
#include <qopenglwidget.h>
#include <qtmetamacros.h>

#include <QMouseEvent>
#include <QWheelEvent>
#include <optional>
namespace playa::scrcpy {
class YuvOpenGLWidget final : public QOpenGLWidget, protected QOpenGLFunctions {
  Q_OBJECT
public:
  explicit YuvOpenGLWidget(QWidget *parent = nullptr);
  ~YuvOpenGLWidget() override;
  [[nodiscard]] QSize minimumSizeHint() const override;
  [[nodiscard]] QSize sizeHint() const override;
public slots:
  void setFrame(YuvFrame frame);

protected:
  void initializeGL() override;
  void paintGL() override;
  void resizeGL(int width, int height) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
signals:
  void controlMsg(playa::scrcpy::ControlMsg msg);

private:
  [[nodiscard]] QRect videoRect() const;
  void initShader();
  void initTextures();
  void releaseTextures();
  void uploadTexture(GLuint texture, int width, int height, int stride,
                     const QByteArray &data);
  YuvFrame frame_;
  QSize textureSize_;
  bool texturesReady_ = false;
  bool textureNeedRecreate_ = false;
  QOpenGLBuffer vbo_;
  QOpenGLShaderProgram shader_;
  GLuint textures_[3] = {};
  [[nodiscard]] std::optional<Position>
  mapToDevicePosition(QPointF widgetPos) const;
};
} // namespace playa::scrcpy