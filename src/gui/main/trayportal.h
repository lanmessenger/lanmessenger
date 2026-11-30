// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QString>
#include <functional>

// Tray bubble via the xdg-desktop-portal Notification portal.
// Fire-and-forget, never blocks: the portal reports no delivery status
// by design. No tray fallback here, the direct bus is sandbox-blocked.
// Empty priority omits the key (normal); "urgent" highlights the bubble.
void lmcSendPortalNotification(const QString& title, const QString& body, const QString& priority = QString());

// Withdraws the tray bubble, mirroring QSystemTrayIcon hiding on shutdown.
void lmcWithdrawPortalNotification();

// Routes portal notification clicks to handler (same role as
// QSystemTrayIcon::messageClicked).
void lmcSetPortalActivationHandler(std::function<void()> handler);
