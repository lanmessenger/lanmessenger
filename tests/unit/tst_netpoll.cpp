// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>

#include "network/network.h"

// Poll decision must converge: act only on observed change, never on
// already-adopted state, so the timer cannot drive reconnect loops.
class TstNetPoll : public QObject {
  Q_OBJECT

private slots:
  void stableStaysQuiet();
  void downUpStartsTransports();
  void upDownSuspends();
  void addressMoveReconnects();
  void downIgnoresValues();
  void flapConverges();
};

static lmcNetwork::NetLinkState link(bool connected, const char* ip = "", const char* mask = "",
                                     const char* iface = "") {
  lmcNetwork::NetLinkState s;
  s.connected = connected;
  s.ip = QString::fromLatin1(ip);
  s.mask = QString::fromLatin1(mask);
  s.iface = QString::fromLatin1(iface);
  return s;
}

void TstNetPoll::stableStaysQuiet() {
  const lmcNetwork::NetLinkState up = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  QVERIFY(lmcNetwork::pollAction(up, up) == lmcNetwork::NetPollAction::Noop);
  QVERIFY(lmcNetwork::pollAction(link(false), link(false)) == lmcNetwork::NetPollAction::Noop);
}

void TstNetPoll::downUpStartsTransports() {
  const lmcNetwork::NetLinkState up = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  QVERIFY(lmcNetwork::pollAction(link(false), up) == lmcNetwork::NetPollAction::Start);
}

void TstNetPoll::upDownSuspends() {
  const lmcNetwork::NetLinkState up = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  QVERIFY(lmcNetwork::pollAction(up, link(false)) == lmcNetwork::NetPollAction::Suspend);
  // Simultaneous address change on the way down is still just Suspend.
  QVERIFY(lmcNetwork::pollAction(up, link(false, "192.168.1.9", "255.255.0.0", "eth0")) ==
          lmcNetwork::NetPollAction::Suspend);
}

void TstNetPoll::addressMoveReconnects() {
  const lmcNetwork::NetLinkState a = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  QVERIFY(lmcNetwork::pollAction(a, link(true, "192.168.1.9", "255.255.255.0", "wlan0")) ==
          lmcNetwork::NetPollAction::Reconnect);
  QVERIFY(lmcNetwork::pollAction(a, link(true, "192.168.1.5", "255.255.0.0", "wlan0")) ==
          lmcNetwork::NetPollAction::Reconnect);
  QVERIFY(lmcNetwork::pollAction(a, link(true, "192.168.1.5", "255.255.255.0", "eth0")) ==
          lmcNetwork::NetPollAction::Reconnect);
}

void TstNetPoll::downIgnoresValues() {
  // While down, differing readings must not trigger anything.
  QVERIFY(lmcNetwork::pollAction(link(false), link(false, "192.168.1.5", "255.255.255.0", "wlan0")) ==
          lmcNetwork::NetPollAction::Noop);
}

void TstNetPoll::flapConverges() {
  // A->B->A while up: exactly two reconnects, then quiet forever.
  lmcNetwork::NetLinkState stored = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  const lmcNetwork::NetLinkState b = link(true, "192.168.1.9", "255.255.255.0", "wlan0");
  QVERIFY(lmcNetwork::pollAction(stored, b) == lmcNetwork::NetPollAction::Reconnect);
  stored = b; // timer adopts observed values via getIPAddress members
  QVERIFY(lmcNetwork::pollAction(stored, link(true, "192.168.1.5", "255.255.255.0", "wlan0")) ==
          lmcNetwork::NetPollAction::Reconnect);
  stored = link(true, "192.168.1.5", "255.255.255.0", "wlan0");
  for(int i = 0; i < 5; i++)
    QVERIFY(lmcNetwork::pollAction(stored, stored) == lmcNetwork::NetPollAction::Noop);
}

QTEST_MAIN(TstNetPoll)
#include "tst_netpoll.moc"
