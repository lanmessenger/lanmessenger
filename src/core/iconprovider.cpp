// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "core/iconprovider.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMutex>
#include <QMutexLocker>
#include <QPixmap>
#include <QSize>

#include "core/disablediconengine.h"
#include "core/lmccategories.h"
#include "core/shared.h"

namespace {

QMutex& cacheMutex() {
  static QMutex mutex;
  return mutex;
}

QHash<IconId, QIcon>& iconCache() {
  static QHash<IconId, QIcon> cache;
  return cache;
}

QStringList& searchPathsStorage() {
  static QStringList paths = IconProvider::defaultSearchPaths();
  return paths;
}

QString& activePackStorage() {
  static QString pack = QStringLiteral("fluent");
  return pack;
}

quint64& cacheGenerationStorage() {
  static quint64 generation = 0;
  return generation;
}

QString idToString(IconId id) {
  switch(id) {
  case IconId::Close:
    return QStringLiteral("action.close");
  case IconId::History:
    return QStringLiteral("action.history");
  case IconId::Info:
    return QStringLiteral("action.info");
  case IconId::Question:
    return QStringLiteral("action.question");
  case IconId::ShowMainWindow:
    return QStringLiteral("action.showmainwindow");
  case IconId::Tools:
    return QStringLiteral("action.tools");
  case IconId::SendFile:
    return QStringLiteral("action.file");
  case IconId::Transfer:
    return QStringLiteral("action.transfer");
  case IconId::Font:
    return QStringLiteral("action.font");
  case IconId::FontColor:
    return QStringLiteral("action.fontcolor");
  case IconId::Smiley:
    return QStringLiteral("action.smiley");
  case IconId::Save:
    return QStringLiteral("action.save");
  case IconId::Stop:
    return QStringLiteral("action.stop");
  case IconId::Folder:
    return QStringLiteral("action.folder");
  case IconId::Broadcast:
    return QStringLiteral("action.broadcast");
  case IconId::OpenPublicChat:
    return QStringLiteral("action.chatroom");
  case IconId::NewPrivateChat:
    return QStringLiteral("action.newchatroom");
  case IconId::AddContact:
    return QStringLiteral("action.addcontact");
  case IconId::SettingsGeneral:
    return QStringLiteral("settings.general");
  case IconId::SettingsAccount:
    return QStringLiteral("settings.account");
  case IconId::SettingsMessage:
    return QStringLiteral("settings.message");
  case IconId::SettingsHistory:
    return QStringLiteral("settings.history");
  case IconId::SettingsAlert:
    return QStringLiteral("settings.alert");
  case IconId::SettingsNetwork:
    return QStringLiteral("settings.network");
  case IconId::SettingsTransfer:
    return QStringLiteral("settings.transfer");
  case IconId::SettingsTheme:
    return QStringLiteral("settings.theme");
  case IconId::SettingsHotkey:
    return QStringLiteral("settings.hotkey");
  case IconId::Refresh:
    return QStringLiteral("action.refresh");
  case IconId::Web:
    return QStringLiteral("action.web");
  case IconId::OpenChat:
    return QStringLiteral("action.chat");
  case IconId::Play:
    return QStringLiteral("action.play");
  case IconId::SendFolder:
    return QStringLiteral("action.sendfolder");
  case IconId::Send:
    return QStringLiteral("action.send");
  case IconId::StatusOnline:
    return QStringLiteral("status.online");
  case IconId::StatusAway:
    return QStringLiteral("status.away");
  case IconId::StatusBusy:
    return QStringLiteral("status.busy");
  case IconId::StatusNoDisturb:
    return QStringLiteral("status.nodisturb");
  case IconId::StatusOffline:
    return QStringLiteral("status.offline");
  case IconId::WindowOnline:
    return QStringLiteral("window.online");
  case IconId::WindowAway:
    return QStringLiteral("window.away");
  case IconId::WindowBusy:
    return QStringLiteral("window.busy");
  case IconId::WindowNoDisturb:
    return QStringLiteral("window.nodisturb");
  case IconId::WindowOffline:
    return QStringLiteral("window.offline");
  }
  return QString();
}

QStringList candidatePathsFor(const QString& name, const QStringList& bases) {
  QStringList out;
  static const char* kExts[] = {"svg", "png", "ico"};
  for(const QString& base : bases) {
    for(const char* ext : kExts) {
      const QString candidate = base + QLatin1Char('/') + name + QLatin1Char('.') + QLatin1String(ext);
      if(QFile::exists(candidate))
        out.append(candidate);
    }
  }
  return out;
}

DisabledParams disabledParamsForPack(const QString& pack) {
  static QHash<QString, DisabledParams> cache;
  static QMutex mutex;
  QMutexLocker locker(&mutex);
  auto it = cache.constFind(pack);
  if(it != cache.constEnd())
    return it.value();

  DisabledParams params;
  QFile f(QStringLiteral(":/icons/") + pack + QStringLiteral("/pack.json"));
  if(f.open(QIODevice::ReadOnly))
    params = IconProvider::parseDisabledValue(
      QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("disabled")));

  cache.insert(pack, params);
  return params;
}

QHash<QString, QStringList> themeIconsForPack(const QString& pack) {
  static QHash<QString, QHash<QString, QStringList>> cache;
  static QMutex mutex;
  QMutexLocker locker(&mutex);
  auto it = cache.constFind(pack);
  if(it != cache.constEnd())
    return it.value();

  QHash<QString, QStringList> map;
  QFile f(QStringLiteral(":/icons/") + pack + QStringLiteral("/pack.json"));
  if(f.open(QIODevice::ReadOnly)) {
    const QJsonObject themeIcons =
      QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("themeIcons")).toObject();
    for(auto jt = themeIcons.constBegin(); jt != themeIcons.constEnd(); ++jt) {
      QStringList names;
      if(jt.value().isArray()) {
        for(const QJsonValue& v : jt.value().toArray())
          if(v.isString() && !v.toString().trimmed().isEmpty())
            names.append(v.toString().trimmed());
      } else if(jt.value().isString() && !jt.value().toString().trimmed().isEmpty()) {
        names.append(jt.value().toString().trimmed());
      }
      if(!names.isEmpty())
        map.insert(jt.key(), names);
    }
  }

  cache.insert(pack, map);
  return map;
}

bool iconCandidateIsLoadable(const QIcon& icon) {
  if(icon.isNull())
    return false;
  //  isNull() doesn't parse on Qt 6.2, force raster.
  return !icon.pixmap(QSize(16, 16)).isNull();
}

} // namespace

DisabledParams IconProvider::parseDisabledParams(const QJsonObject& disabled) {
  DisabledParams params;
  const QJsonValue enabled = disabled.value(QStringLiteral("enabled"));
  if(enabled.isBool())
    params.enabled = enabled.toBool();
  if(disabled.contains(QStringLiteral("opacity")))
    params.opacity = qBound(0.05, disabled.value(QStringLiteral("opacity")).toDouble(params.opacity), 1.0);
  if(disabled.contains(QStringLiteral("desaturation")))
    params.desaturation =
      qBound(0.0, disabled.value(QStringLiteral("desaturation")).toDouble(params.desaturation), 1.0);
  return params;
}

DisabledParams IconProvider::parseDisabledValue(const QJsonValue& disabled) {
  if(disabled.isBool()) {
    if(disabled.toBool())
      return DisabledParams();
    DisabledParams params;
    params.enabled = false;
    return params;
  }
  if(disabled.isObject())
    return parseDisabledParams(disabled.toObject());
  return DisabledParams();
}

QStringList IconProvider::defaultSearchPaths() {
  //  Same mode-split order as other packs; missing variant dirs are filtered
  //  by existence. Legacy PNGs stay last: a no-qsvg deploy still resolves.
  const QString mode = Helper::systemIsDark() ? QStringLiteral("dark") : QStringLiteral("light");
  const QString base = QStringLiteral(":/icons/fluent");
  return QStringList{base + QLatin1Char('/') + mode, base, QStringLiteral(":/icons/legacy")};
}

QStringList IconProvider::availablePacks() {
  QStringList packs;
  const QStringList dirs =
    QDir(QStringLiteral(":/icons")).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
  for(const QString& dir : dirs) {
    if(!QFile::exists(QStringLiteral(":/icons/") + dir + QStringLiteral("/pack.json")))
      continue;
    packs.append(dir);
  }
  packs.removeAll(QStringLiteral("fluent"));
  packs.sort(Qt::CaseInsensitive);
  packs.prepend(QStringLiteral("fluent"));
  return packs;
}

QString IconProvider::displayNameFor(const QString& pack) {
  QFile f(QStringLiteral(":/icons/") + pack + QStringLiteral("/pack.json"));
  if(f.open(QIODevice::ReadOnly)) {
    const QString display =
      QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("displayName")).toString().trimmed();
    if(!display.isEmpty())
      return display;
  }
  QString label = pack;
  label.replace(QLatin1Char('-'), QLatin1Char(' '));
  label.replace(QLatin1Char('_'), QLatin1Char(' '));
  if(!label.isEmpty())
    label[0] = label[0].toUpper();
  return label;
}

QStringList IconProvider::searchPathsFor(const QString& pack) {
  if(pack.isEmpty() || pack == QStringLiteral("fluent"))
    return defaultSearchPaths();
  //  Icons follow the system palette, not Appearance Mode; the variant
  //  suffix is optional and filtered by existence.
  const QString mode = Helper::systemIsDark() ? QStringLiteral("dark") : QStringLiteral("light");
  const QString base = QStringLiteral(":/icons/") + pack;
  QStringList paths{base + QLatin1Char('/') + mode, base};
  paths.append(defaultSearchPaths());
  return paths;
}

void IconProvider::setSearchPaths(const QStringList& paths) {
  QMutexLocker locker(&cacheMutex());
  searchPathsStorage() = paths;
  iconCache().clear();
  ++cacheGenerationStorage();
}

void IconProvider::setPack(const QString& pack) {
  QMutexLocker locker(&cacheMutex());
  searchPathsStorage() = searchPathsFor(pack);
  activePackStorage() = pack;
  iconCache().clear();
  ++cacheGenerationStorage();
}

void IconProvider::resetSearchPaths() {
  QMutexLocker locker(&cacheMutex());
  searchPathsStorage() = defaultSearchPaths();
  activePackStorage() = QStringLiteral("fluent");
  iconCache().clear();
  ++cacheGenerationStorage();
}

void IconProvider::clearCache() {
  QMutexLocker locker(&cacheMutex());
  iconCache().clear();
  ++cacheGenerationStorage();
}

QString IconProvider::resolvedPath(IconId id) {
  const QString name = idToString(id);
  if(name.isEmpty())
    return QString();

  for(const QString& themeName : themeIconNames(id)) {
    if(QIcon::hasThemeIcon(themeName))
      return QStringLiteral("theme:") + themeName;
  }

  QMutexLocker locker(&cacheMutex());
  const QStringList paths = searchPathsStorage();
  locker.unlock();

  return candidatePathsFor(name, paths).value(0);
}

QStringList IconProvider::themeIconNames(IconId id) {
  const QString name = idToString(id);
  if(name.isEmpty())
    return QStringList();

  QMutexLocker locker(&cacheMutex());
  const QString pack = activePackStorage();
  locker.unlock();

  return themeIconsForPack(pack).value(name);
}

QIcon IconProvider::icon(IconId id) {
  const QString earlyName = idToString(id);
  if(earlyName.isEmpty()) {
    qCWarning(lmcUi, "IconProvider: no icon for invalid id '%d'", static_cast<int>(id));
    return QIcon();
  }

  {
    QMutexLocker locker(&cacheMutex());
    auto it = iconCache().constFind(id);
    if(it != iconCache().constEnd())
      return it.value();
  }

  QMutexLocker locker(&cacheMutex());
  const QStringList paths = searchPathsStorage();
  const QString pack = activePackStorage();
  const quint64 generation = cacheGenerationStorage();
  locker.unlock();

  //  Disabled dims uniformly by the active pack, wherever the file came from.
  //  File IO stays outside cacheMutex(); params have their own cache.
  const DisabledParams params = disabledParamsForPack(pack);

  //  System theme first, bundled files below.
  const QString name = earlyName;
  for(const QString& themeName : themeIconsForPack(pack).value(name)) {
    if(!QIcon::hasThemeIcon(themeName))
      continue;
    const QIcon themed = QIcon::fromTheme(themeName);
    if(iconCandidateIsLoadable(themed)) {
      const QIcon out = params.enabled ? QIcon(new DimIconEngine(themed, params)) : themed;
      QMutexLocker cacheLocker(&cacheMutex());
      //  Paths may have changed mid-load; don't poison a fresh cache.
      if(generation == cacheGenerationStorage())
        iconCache().insert(id, out);
      return out;
    }
  }

  //  First loadable wins.
  const QStringList candidates = candidatePathsFor(name, paths);
  for(const QString& candidate : candidates) {
    const QIcon loaded(candidate);
    if(iconCandidateIsLoadable(loaded)) {
      const QIcon out = params.enabled ? QIcon(new DimIconEngine(loaded, params)) : loaded;
      QMutexLocker cacheLocker(&cacheMutex());
      //  Paths may have changed mid-load; don't poison a fresh cache.
      if(generation == cacheGenerationStorage())
        iconCache().insert(id, out);
      return out;
    }
  }

  //  Don't cache null, retry later.
  if(candidates.isEmpty())
    qCWarning(lmcUi, "IconProvider: no icon for id '%s'", qPrintable(name));
  else
    qCWarning(lmcUi, "IconProvider: no loadable icon for id '%s'", qPrintable(name));
  return QIcon();
}
