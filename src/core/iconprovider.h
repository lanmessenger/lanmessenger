// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QIcon>
#include <QString>
#include <QStringList>

//  v1: builtin pack only (:/icons/default, no light/dark, no userDir).
//  icon() returns the first loadable <id>.svg->.png->.ico; null is not cached.
//  resolvedPath() is existence order, diagnostic only. setSearchPaths()
//  replaces the list, keep builtin last.
class IconProvider {
public:
  static QIcon icon(const QString& id);
  static QString resolvedPath(const QString& id);
  static void setSearchPaths(const QStringList& paths);
  static void resetSearchPaths();
  static void clearCache();
  static QStringList defaultSearchPaths();
};
