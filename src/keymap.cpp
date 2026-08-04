#include "keymap.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>


namespace playa::scrcpy {

const KeyMapItem *KeyMapData::find(KeyMapInputType type,
                                   const QString &input) const {
  for (const auto &item : items) {
    if (item.type == type && item.input == input) {
      return &item;
    }
  }
  return nullptr;
}

KeyMapItem *KeyMapData::find(KeyMapInputType type, const QString &input) {
  for (auto &item : items) {
    if (item.type == type && item.input == input) {
      return &item;
    }
  }
  return nullptr;
}

void KeyMapData::upsert(KeyMapInputType type, const QString &input,
                        const QString &label, KeyMapActionType action,
                        QPointF pos, double radius) {
  if (auto *item = find(type, input)) {
    item->action = action;
    item->label = label;
    item->pos = pos;
    item->radius = radius;
    return;
  }
  items.push_back({type, action, input, label, pos, radius});
}

bool KeyMapData::removeAt(QPointF pos, double radius) {
  for (int i = 0; i < items.size(); ++i) {
    const QPointF delta = items[i].pos - pos;
    if (delta.x() * delta.x() + delta.y() * delta.y() <= radius * radius) {
      items.removeAt(i);
      return true;
    }
  }
  return false;
}

bool loadKeyMapFile(const QString &filePath, KeyMapData *out) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return false;
  }

  const auto doc = QJsonDocument::fromJson(file.readAll());
  if (!doc.isObject()) {
    return false;
  }

  const QJsonObject root = doc.object();
  KeyMapData keyMap;
  keyMap.filePath = filePath;
  keyMap.name = root.value(QStringLiteral("name"))
                    .toString(QFileInfo(filePath).baseName());

  const QJsonArray mappings = root.value(QStringLiteral("mappings")).toArray();
  for (const auto &value : mappings) {
    const QJsonObject obj = value.toObject();
    KeyMapItem item;
    const QString type = obj.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("mouse")) {
      item.type = KeyMapInputType::Mouse;
    } else if (type == QStringLiteral("joystick")) {
      item.type = KeyMapInputType::Joystick;
    } else {
      item.type = KeyMapInputType::Key;
    }
    item.action =
        obj.value(QStringLiteral("action")).toString() == QStringLiteral("tap")
            ? KeyMapActionType::Tap
            : KeyMapActionType::Hold;
    item.input = obj.value(QStringLiteral("input")).toString();
    item.label = obj.value(QStringLiteral("label")).toString(item.input);
    item.pos = QPointF(obj.value(QStringLiteral("x")).toDouble(),
                       obj.value(QStringLiteral("y")).toDouble());
    item.radius = obj.value(QStringLiteral("radius")).toDouble(0.12);
    if (!item.input.isEmpty()) {
      keyMap.items.push_back(item);
    }
  }

  *out = keyMap;
  return true;
}

QVector<KeyMapData> loadKeyMaps(const QString &dirPath) {
  QDir dir(dirPath);
  if (!dir.exists()) {
    dir.mkpath(QStringLiteral("."));
  }

  QVector<KeyMapData> result;
  for (const QString &fileName :
       dir.entryList({QStringLiteral("*.json")}, QDir::Files)) {
    KeyMapData keyMap;
    if (loadKeyMapFile(dir.filePath(fileName), &keyMap)) {
      result.push_back(keyMap);
    }
  }
  return result;
}

QVector<KeyMapData> loadKeyMapProfiles(const QString &dirPath) {
  QDir dir(dirPath);
  if (!dir.exists()) {
    dir.mkpath(QStringLiteral("."));
  }

  QVector<KeyMapData> result;
  for (const QString &fileName :
       dir.entryList({QStringLiteral("*.json")}, QDir::Files)) {
    const QString filePath = dir.filePath(fileName);
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
      continue;
    }

    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
      continue;
    }

    const QJsonObject root = doc.object();
    KeyMapData keyMap;
    keyMap.filePath = filePath;
    keyMap.name = root.value(QStringLiteral("name"))
                      .toString(QFileInfo(filePath).baseName());
    result.push_back(keyMap);
  }

  return result;
}

bool saveKeyMapFile(const KeyMapData &keyMap) {
  if (keyMap.filePath.isEmpty()) {
    return false;
  }

  QJsonObject root;
  root.insert(QStringLiteral("name"), keyMap.name);

  QJsonArray mappings;
  for (const auto &item : keyMap.items) {
    QJsonObject obj;
    QString type = QStringLiteral("key");
    if (item.type == KeyMapInputType::Mouse) {
      type = QStringLiteral("mouse");
    } else if (item.type == KeyMapInputType::Joystick) {
      type = QStringLiteral("joystick");
    }
    obj.insert(QStringLiteral("type"), type);
    obj.insert(QStringLiteral("action"), item.action == KeyMapActionType::Tap
                                             ? QStringLiteral("tap")
                                             : QStringLiteral("hold"));
    obj.insert(QStringLiteral("input"), item.input);
    obj.insert(QStringLiteral("label"), item.label);
    obj.insert(QStringLiteral("x"), item.pos.x());
    obj.insert(QStringLiteral("y"), item.pos.y());
    obj.insert(QStringLiteral("radius"), item.radius);
    mappings.append(obj);
  }
  root.insert(QStringLiteral("mappings"), mappings);

  QFile file(keyMap.filePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
  return true;
}

} // namespace playa::scrcpy
