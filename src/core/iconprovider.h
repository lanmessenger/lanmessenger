// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QHash>
#include <QIcon>
#include <QString>
#include <QStringList>

//  v1: builtin pack only (:/icons/default, no light/dark, no userDir).
//  icon() returns the first loadable <id>.svg->.png->.ico; null is not cached.
//  resolvedPath() is existence order, diagnostic only. setSearchPaths()
//  replaces the list, keep builtin last.
enum class IconId {
  Close,
  Decline = Close,
  History,
  Info,
  Question,
  Messenger,
  Tools,
  SendFile,
  Transfer,
  Font,
  FontColor,
  Smiley,
  Save,
  Stop,
  Folder,
  Broadcast,
  OpenPublicChat,
  NewPrivateChat,
  AddContact,
  SettingsGeneral,
  SettingsAccount,
  SettingsMessage,
  SettingsHistory,
  SettingsAlert,
  SettingsNetwork,
  SettingsTransfer,
  SettingsTheme,
  SettingsHotkey,
  Refresh,
  Web,
  OpenChat,
  Play,
  SendFolder,
  Send,
  StatusOnline,
  StatusAway,
  StatusBusy,
  StatusNoDisturb,
  StatusOffline,
  WindowOnline,
  WindowAway,
  WindowBusy,
  WindowNoDisturb,
  WindowOffline
};

class IconProvider {
public:
  static QIcon icon(IconId id);
  static QString resolvedPath(IconId id);
  static void setSearchPaths(const QStringList& paths);
  static void resetSearchPaths();
  static void clearCache();
  static QStringList defaultSearchPaths();
};

inline size_t qHash(IconId id, size_t seed = 0) noexcept {
  return ::qHash(static_cast<int>(id), seed);
}
