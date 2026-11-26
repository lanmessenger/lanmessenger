// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "core/iconprovider.h"

#include <QFile>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>

#include "core/lmccategories.h"

namespace {

QMutex& cacheMutex() {
  static QMutex mutex;
  return mutex;
}

QHash<QString, QIcon>& iconCache() {
  static QHash<QString, QIcon> cache;
  return cache;
}

QStringList& searchPathsStorage() {
  static QStringList paths = IconProvider::defaultSearchPaths();
  return paths;
}

QStringList candidatePathsFor(const QString& id, const QStringList& bases) {
  QStringList out;
  static const char* kExts[] = {"svg", "png", "ico"};
  for(const QString& base : bases) {
    for(const char* ext : kExts) {
      const QString candidate = base + QLatin1Char('/') + id + QLatin1Char('.') + QLatin1String(ext);
      if(QFile::exists(candidate))
        out.append(candidate);
    }
  }
  return out;
}

} // namespace

QStringList IconProvider::defaultSearchPaths() {
  return QStringList(QStringLiteral(":/icons/default"));
}

void IconProvider::setSearchPaths(const QStringList& paths) {
  QMutexLocker locker(&cacheMutex());
  searchPathsStorage() = paths;
  iconCache().clear();
}

void IconProvider::resetSearchPaths() {
  QMutexLocker locker(&cacheMutex());
  searchPathsStorage() = defaultSearchPaths();
  iconCache().clear();
}

void IconProvider::clearCache() {
  QMutexLocker locker(&cacheMutex());
  iconCache().clear();
}

QString IconProvider::resolvedPath(const QString& id) {
  if(id.isEmpty())
    return QString();

  QMutexLocker locker(&cacheMutex());
  const QStringList paths = searchPathsStorage();
  locker.unlock();

  return candidatePathsFor(id, paths).value(0);
}

QIcon IconProvider::icon(const QString& id) {
  if(id.isEmpty()) {
    qCWarning(lmcUi, "IconProvider: no icon for empty id");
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
  locker.unlock();

  //  First loadable wins; QIcon keeps .ico layers and picks @2x.
  const QStringList candidates = candidatePathsFor(id, paths);
  for(const QString& candidate : candidates) {
    const QIcon loaded(candidate);
    if(!loaded.isNull()) {
      QMutexLocker cacheLocker(&cacheMutex());
      iconCache().insert(id, loaded);
      return loaded;
    }
  }

  //  No null caching, a later call retries.
  if(candidates.isEmpty())
    qCWarning(lmcUi, "IconProvider: no icon for id '%s'", qPrintable(id));
  else
    qCWarning(lmcUi, "IconProvider: no loadable icon for id '%s'", qPrintable(id));
  return QIcon();
}
