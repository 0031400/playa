#include "yuv_opengl_widget.hpp"

#include "control_msg.hpp"
#include <QCoreApplication>
#include <qcoreapplication.h>
#include <qnamespace.h>
#include <qopenglext.h>

#include <QKeySequence>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <optional>
#include <qopenglshaderprogram.h>
#include <utility>

namespace playa::scrcpy {
namespace {
constexpr GLfloat coordinates[] = {
    -1.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f, -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f,

    0.0f,  1.0f,  1.0f, 1.0f, 0.0f,  0.0f, 1.0f,  0.0f,
};
constexpr const char *vertexShader = R"(
attribute vec3 vertexIn;
attribute vec2 textureIn;
varying vec2 textureOut;
void main(){
    gl_Position = vec4(vertexIn, 1.0);
    textureOut = textureIn;
}
)";
QString fragmentShader() {
  QString source = R"(
varying vec2 textureOut;
uniform sampler2D textureY;
uniform sampler2D textureU;
uniform sampler2D textureV;

void main() {
  vec3 yuv;
  vec3 rgb;

  const vec3 rCoeff = vec3(1.1644,  0.0000,  1.7927);
  const vec3 gCoeff = vec3(1.1644, -0.2132, -0.5329);
  const vec3 bCoeff = vec3(1.1644,  2.1124,  0.0000);

  yuv.x = texture2D(textureY, textureOut).r - 0.0625;
  yuv.y = texture2D(textureU, textureOut).r - 0.5;
  yuv.z = texture2D(textureV, textureOut).r - 0.5;

  rgb.r = dot(yuv, rCoeff);
  rgb.g = dot(yuv, gCoeff);
  rgb.b = dot(yuv, bCoeff);

  gl_FragColor = vec4(rgb, 1.0);
}
)";
  if (QCoreApplication::testAttribute(Qt::AA_UseOpenGLES)) {
    source.prepend("precision mediump int;\nprecision mediump float;\n");
  }
  return source;
}

}; // namespace
YuvOpenGLWidget::YuvOpenGLWidget(QWidget *parent) : QOpenGLWidget(parent) {
  setMinimumSize(320, 240);
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
}
YuvOpenGLWidget::~YuvOpenGLWidget() {
  makeCurrent();
  vbo_.destroy();
  releaseTextures();
  doneCurrent();
}

QSize YuvOpenGLWidget::minimumSizeHint() const { return {320, 240}; }
QRect YuvOpenGLWidget::renderedVideoRect() const {
  if (!frame_.size.isValid() || width() <= 0 || height() <= 0) {
    return rect();
  }

  const QSize targetSize = frame_.size.scaled(size(), Qt::KeepAspectRatio);
  const QPoint topLeft((width() - targetSize.width()) / 2,
                       (height() - targetSize.height()) / 2);

  return {topLeft, targetSize};
}
QSize YuvOpenGLWidget::sizeHint() const {
  if (frame_.size.isValid()) {
    return frame_.size.scaled({960, 540}, Qt::KeepAspectRatio);
  }
  return {960, 540};
}

void YuvOpenGLWidget::setFrame(YuvFrame frame) {
  if (!frame.isValid()) {
    return;
  }
  const bool sizeChanged = frame_.size != frame.size;
  frame_ = std::move(frame);
  if (sizeChanged) {
    textureNeedRecreate_ = true;
  }
  update();
}

void YuvOpenGLWidget::initializeGL() {
  initializeOpenGLFunctions();
  glDisable(GL_DEPTH_TEST);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  vbo_.create();
  vbo_.bind();
  vbo_.allocate(coordinates, sizeof(coordinates));
  initShader();
}
std::optional<Position>
YuvOpenGLWidget::mapToDevicePosition(QPointF widgetPos) const {
  if (!frame_.size.isValid()) {
    return std::nullopt;
  }

  const QRect videoRect = renderedVideoRect();
  if (!videoRect.contains(widgetPos.toPoint())) {
    return std::nullopt;
  }

  const double xRatio =
      (widgetPos.x() - videoRect.x()) / static_cast<double>(videoRect.width());
  const double yRatio =
      (widgetPos.y() - videoRect.y()) / static_cast<double>(videoRect.height());

  const int x = std::clamp(static_cast<int>(xRatio * frame_.size.width()), 0,
                           frame_.size.width() - 1);
  const int y = std::clamp(static_cast<int>(yRatio * frame_.size.height()), 0,
                           frame_.size.height() - 1);

  return Position{.point = QPoint(x, y), .screenSize = frame_.size};
}
void YuvOpenGLWidget::mousePressEvent(QMouseEvent *event) {

  const auto position = mapToDevicePosition(event->position());
  if (!position) {
    return;
  }

  if (event->button() == Qt::LeftButton) {
    emit controlMsg(touchDown(pointer_id_mouse, *position));
    event->accept();
    return;
  }

  if (event->button() == Qt::RightButton) {
    emit controlMsg(keyDown(android::KeyCode::back));
    emit controlMsg(keyUp(android::KeyCode::back));
    event->accept();
    return;
  }

  if (event->button() == Qt::MiddleButton) {
    emit controlMsg(keyDown(android::KeyCode::home));
    emit controlMsg(keyUp(android::KeyCode::home));
    event->accept();
    return;
  }
}

void YuvOpenGLWidget::mouseMoveEvent(QMouseEvent *event) {
  if (!(event->buttons() & Qt::LeftButton)) {
    return;
  }

  const auto position = mapToDevicePosition(event->position());
  if (!position) {
    return;
  }

  emit controlMsg(touchMove(pointer_id_mouse, *position));
  event->accept();
}

void YuvOpenGLWidget::mouseReleaseEvent(QMouseEvent *event) {

  const auto position = mapToDevicePosition(event->position());
  if (!position) {
    return;
  }

  if (event->button() == Qt::LeftButton) {
    emit controlMsg(touchUp(pointer_id_mouse, *position));
    event->accept();
  }
}

void YuvOpenGLWidget::wheelEvent(QWheelEvent *event) {
  const auto position = mapToDevicePosition(event->position());
  if (!position) {
    return;
  }

  const QPoint angle = event->angleDelta();
  const float horizontal =
      angle.x() == 0 ? 0.0f : (angle.x() > 0 ? 1.0f : -1.0f);
  const float vertical = angle.y() == 0 ? 0.0f : (angle.y() > 0 ? 1.0f : -1.0f);

  emit controlMsg(::playa::scrcpy::scroll(*position, horizontal, vertical));
  event->accept();
}
void YuvOpenGLWidget::paintGL() {
  const qreal dpr = devicePixelRatioF();
  const int fullWidth = qRound(width() * dpr);
  const int fullHeight = qRound(height() * dpr);

  glViewport(0, 0, fullWidth, fullHeight);
  glClear(GL_COLOR_BUFFER_BIT);
  if (!frame_.isValid()) {
    return;
  }
  if (textureNeedRecreate_ || !texturesReady_) {
    releaseTextures();
    initTextures();
    textureNeedRecreate_ = false;
  }
  if (!texturesReady_) {
    return;
  }
  uploadTexture(textures_[0], frame_.size.width(), frame_.size.height(),
                frame_.strideY, frame_.y);
  uploadTexture(textures_[1], frame_.size.width() / 2, frame_.size.height() / 2,
                frame_.strideU, frame_.u);
  uploadTexture(textures_[2], frame_.size.width() / 2, frame_.size.height() / 2,
                frame_.strideV, frame_.v);
  shader_.bind();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, textures_[0]);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, textures_[1]);
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, textures_[2]);
  const QRect logicalVideoRect = renderedVideoRect();
  const int viewportX = qRound(logicalVideoRect.x() * dpr);
  const int viewportY = qRound(
      (height() - logicalVideoRect.y() - logicalVideoRect.height()) * dpr);
  const int viewportWidth = qRound(logicalVideoRect.width() * dpr);
  const int viewportHeight = qRound(logicalVideoRect.height() * dpr);

  glViewport(viewportX, viewportY, viewportWidth, viewportHeight);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  shader_.release();
}
QSize YuvOpenGLWidget::currentFrameSize() const { return frame_.size; }

void YuvOpenGLWidget::resizeGL(int width, int height) {
  glViewport(0, 0, width, height);
}
void YuvOpenGLWidget::initShader() {
  shader_.addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader);
  shader_.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader());
  shader_.link();
  shader_.bind();
  shader_.setAttributeBuffer("vertexIn", GL_FLOAT, 0, 3, 3 * sizeof(float));
  shader_.enableAttributeArray("vertexIn");
  shader_.setAttributeBuffer("textureIn", GL_FLOAT, 12 * sizeof(float), 2,
                             2 * sizeof(float));
  shader_.enableAttributeArray("textureIn");
  shader_.setUniformValue("textureY", 0);
  shader_.setUniformValue("textureU", 1);
  shader_.setUniformValue("textureV", 2);
  shader_.release();
}
void YuvOpenGLWidget::initTextures() {
  if (!frame_.size.isValid()) {
    return;
  }
  glGenTextures(3, textures_);
  for (GLuint texture : textures_) {
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  glBindTexture(GL_TEXTURE_2D, textures_[0]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, frame_.size.width(),
               frame_.size.height(), 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);

  glBindTexture(GL_TEXTURE_2D, textures_[1]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, frame_.size.width() / 2,
               frame_.size.height() / 2, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);

  glBindTexture(GL_TEXTURE_2D, textures_[2]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, frame_.size.width() / 2,
               frame_.size.height() / 2, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);

  texturesReady_ = true;
}
void YuvOpenGLWidget::releaseTextures() {
  if (texturesReady_) {
    glDeleteTextures(3, textures_);
  }
  textures_[0] = 0;
  textures_[1] = 0;
  textures_[2] = 0;
  texturesReady_ = false;
}
void YuvOpenGLWidget::uploadTexture(GLuint texture, int width, int height,
                                    int stride, const QByteArray &data) {
  if (!texture || data.isEmpty()) {
    return;
  }
  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, stride);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED,
                  GL_UNSIGNED_BYTE, data.constData());
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}
}; // namespace playa::scrcpy