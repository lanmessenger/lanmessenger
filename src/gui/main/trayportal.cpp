// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "gui/main/trayportal.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include "core/lmccategories.h"

namespace {

class PortalActivationRouter : public QObject {
  Q_OBJECT
public:
  std::function<void()> handler;

public slots:
  void onActionInvoked(const QString& id, const QString& action, const QVariantList&) {
    if(id == QLatin1String("lmc-tray") && action == QLatin1String("default") && handler)
      handler();
  }
};

PortalActivationRouter& portalRouter() {
  static PortalActivationRouter router;
  return router;
}

bool portalConnected = false;

void ensurePortalSubscribed() {
  if(portalConnected)
    return;
  PortalActivationRouter& router = portalRouter();
  QDBusConnection bus = QDBusConnection::sessionBus();
  if(!bus.isConnected())
    return;
  portalConnected = bus.connect(
    QString(), QStringLiteral("/org/freedesktop/portal/desktop"),
    QStringLiteral("org.freedesktop.portal.Notification"), QStringLiteral("ActionInvoked"), &router,
    SLOT(onActionInvoked(QString, QString, QVariantList)));
  if(!portalConnected)
    qCDebug(lmcUi(), "PortalNotify: ActionInvoked subscription deferred");
}

} // namespace

void lmcSendPortalNotification(const QString& title, const QString& body, const QString& priority) {
  ensurePortalSubscribed();
  QDBusConnection bus = QDBusConnection::sessionBus();
  if(!bus.isConnected()) {
    qCWarning(lmcUi(), "PortalNotify: no session bus");
    return;
  }
  QVariantMap notification;
  notification.insert(QStringLiteral("title"), title);
  notification.insert(QStringLiteral("body"), body);
  notification.insert(QStringLiteral("default-action"), QStringLiteral("default"));
  if(!priority.isEmpty())
    notification.insert(QStringLiteral("priority"), priority);
  QDBusMessage msg = QDBusMessage::createMethodCall(
    QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
    QStringLiteral("org.freedesktop.portal.Notification"), QStringLiteral("AddNotification"));
  // Fixed id: a new bubble replaces the previous one, same as QSystemTrayIcon.
  msg << QStringLiteral("lmc-tray") << notification;
  // Fire-and-forget: no delivery feedback by design, and a hung portal must
  // never freeze the UI. No tray fallback, the direct bus is sandbox-blocked.
  // Generous timeout: the call is async, and a cold portal needs seconds
  // to activate on the bus.
  QDBusPendingCall call = bus.asyncCall(msg, 10000);
  auto* watcher = new QDBusPendingCallWatcher(call, &portalRouter());
  QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &portalRouter(),
                   [](QDBusPendingCallWatcher* self) {
                     if(self->isError())
                       qCWarning(lmcUi(), "PortalNotify: request failed: %s",
                                 qPrintable(self->error().message()));
                     else
                       qCDebug(lmcUi(), "PortalNotify: accepted");
                     self->deleteLater();
                   });
}

void lmcWithdrawPortalNotification() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if(!bus.isConnected()) {
    qCWarning(lmcUi(), "PortalNotify: no session bus");
    return;
  }
  QDBusMessage msg = QDBusMessage::createMethodCall(
    QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
    QStringLiteral("org.freedesktop.portal.Notification"), QStringLiteral("RemoveNotification"));
  msg << QStringLiteral("lmc-tray");
  // Blocking: shutdown is the one place where stalling briefly is fine,
  // and the event loop may already be going away.
  QDBusMessage reply = bus.call(msg, QDBus::Block, 1000);
  if(reply.type() == QDBusMessage::ReplyMessage)
    qCDebug(lmcUi(), "PortalNotify: withdrawn");
  else
    qCWarning(lmcUi(), "PortalNotify: withdraw failed: %s", qPrintable(QDBusError(reply).message()));
}

void lmcSetPortalActivationHandler(std::function<void()> handler) {
  portalRouter().handler = std::move(handler);
  ensurePortalSubscribed();
}

#include "trayportal.moc"
