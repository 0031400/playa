#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QString>
#include <QVector>

namespace playa::scrcpy {

enum class KeyMapInputType {
  Key,
  Mouse,
};

enum class KeyMapActionType {
  Hold,
  Tap,
};

struct KeyMapItem {
  KeyMapInputType type = KeyMapInputType::Key;
  KeyMapActionType action = KeyMapActionType::Hold;
  QString input;
  QString label;
  QPointF pos;
};

struct KeyMapData {
  QString filePath;
  QString name;
  QVector<KeyMapItem> items;

  [[nodiscard]] bool isEnabled() const { return !filePath.isEmpty(); }
  [[nodiscard]] const KeyMapItem *find(KeyMapInputType type, const QString &input) const;
  KeyMapItem *find(KeyMapInputType type, const QString &input);
  void upsert(KeyMapInputType type, const QString &input, const QString &label,
              KeyMapActionType action, QPointF pos);
  bool removeAt(QPointF pos, double radius);
};

QVector<KeyMapData> loadKeyMaps(const QString &dirPath);
QVector<KeyMapData> loadKeyMapProfiles(const QString &dirPath);
bool loadKeyMapFile(const QString &filePath, KeyMapData *out);
bool saveKeyMapFile(const KeyMapData &keyMap);

} // namespace playa::scrcpy
