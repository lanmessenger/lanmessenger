// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QFile>
#include <QtGlobal>

namespace lmc {

inline bool isFlatpak(void) {
  return QFile::exists(QStringLiteral("/.flatpak-info")) || qEnvironmentVariableIsSet("FLATPAK_ID");
}

} // namespace lmc
