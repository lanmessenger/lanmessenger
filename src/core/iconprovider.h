// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QHash>
#include <QIcon>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

//  icon() returns the first loadable <id>.svg->.png->.ico with a unified
//  Disabled fade (overrides in pack.json, false disables the fade); null is not cached.
//  resolvedPath() is existence order, diagnostic only.
enum class IconId {
  Close,
  Decline = Close,
  History,
  Info,
  Question,
  ShowMainWindow,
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

struct DisabledParams {
  bool enabled = true;
  double opacity = 0.5;
  double desaturation = 0.4;
};

class IconProvider {
public:
  static QIcon icon(IconId id);
  static QString resolvedPath(IconId id);
  static void setSearchPaths(const QStringList& paths);
  //  Custom paths only: leaves the active pack unchanged, prefer setPack()
  //  for builtin packs. Tests stay isolated via resetSearchPaths() in init.
  static void resetSearchPaths();
  //  Applies a builtin pack: search paths plus the pack whose pack.json
  //  tunes Disabled. All icons dim by the active pack, uniformly.
  static void setPack(const QString& pack);
  static void clearCache();
  static QStringList defaultSearchPaths();
  //  Builtin pack ids from :/icons/*/pack.json (default first, rest sorted).
  static QStringList availablePacks();
  static QString displayNameFor(const QString& pack);
  static QStringList searchPathsFor(const QString& pack);
  //  Empty when the pack declares no "themeIcons". No shipped pack uses it;
  //  docs/examples/system-pack.json is the reference mapping (test-only fixture).
  static QStringList themeIconNames(IconId id);
  static DisabledParams parseDisabledParams(const QJsonObject& disabled);
  static DisabledParams parseDisabledValue(const QJsonValue& disabled);
};

inline size_t qHash(IconId id, size_t seed = 0) noexcept {
  return ::qHash(static_cast<int>(id), seed);
}
