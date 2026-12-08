// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>

#include "core/shared.h"

// compareVersions must tolerate short/empty/garbage input.
class TstShared : public QObject {
  Q_OBJECT

private slots:
  void compareVersionsEqual();
  void compareVersionsOrder();
  void compareVersionsShortOrEmpty();
  void compareVersionsGarbage();
  void compareVersionsLonger();
  void statusIndexKnown();
  void statusIndexUnknownDefaultsOnline();
};

void TstShared::compareVersionsEqual() {
  QCOMPARE(Helper::compareVersions(QStringLiteral("1.3.1"), QStringLiteral("1.3.1")), 0);
  QCOMPARE(Helper::compareVersions(QStringLiteral("1.3"), QStringLiteral("1.3.0")), 0);
  QCOMPARE(Helper::compareVersions(QStringLiteral("1"), QStringLiteral("1.0.0")), 0);
  QCOMPARE(Helper::compareVersions(QString(), QString()), 0);
  QCOMPARE(Helper::compareVersions(QString(), QStringLiteral("0.0.0")), 0);
}

void TstShared::compareVersionsOrder() {
  QVERIFY(Helper::compareVersions(QStringLiteral("1.3.3"), QStringLiteral("1.3.1")) > 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.3.1"), QStringLiteral("1.3.3")) < 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.4"), QStringLiteral("1.3.9")) > 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("2.0"), QStringLiteral("10.0")) < 0);
}

void TstShared::compareVersionsShortOrEmpty() {
  QVERIFY(Helper::compareVersions(QString(), QStringLiteral("1.3.1")) < 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.3.1"), QString()) > 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.3"), QStringLiteral("1.3.1")) < 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.3.1"), QStringLiteral("1.3")) > 0);
}

void TstShared::compareVersionsGarbage() {
  // Non-numeric parts convert to 0.
  QVERIFY(Helper::compareVersions(QStringLiteral("abc"), QStringLiteral("1.2.3")) < 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("<html>"), QStringLiteral("1.3.1")) < 0);
  QCOMPARE(Helper::compareVersions(QStringLiteral("1.2.x"), QStringLiteral("1.2.0")), 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.2.x"), QStringLiteral("1.2.1")) < 0);
}

void TstShared::compareVersionsLonger() {
  QVERIFY(Helper::compareVersions(QStringLiteral("1.2.3.4"), QStringLiteral("1.2.3")) > 0);
  QVERIFY(Helper::compareVersions(QStringLiteral("1.2.3"), QStringLiteral("1.2.3.4")) < 0);
  QCOMPARE(Helper::compareVersions(QStringLiteral("1.2.3.4"), QStringLiteral("1.2.3.4")), 0);
  QCOMPARE(Helper::compareVersions(QStringLiteral("1.2"), QStringLiteral("1.2.0.0")), 0);
}

void TstShared::statusIndexKnown() {
  // Every known code round-trips; statusCode[0] is the online code.
  for(int i = 0; i < ST_COUNT; i++)
    QCOMPARE(Helper::statusIndexFromCode(statusCode[i]), i);
}

void TstShared::statusIndexUnknownDefaultsOnline() {
  // Unknown codes (newer peers, garbage) fall back to online (0),
  // so all statusCode/statusType/statusDesc/statusPic lookups stay in bounds.
  QCOMPARE(Helper::statusIndexFromCode(QStringLiteral("invisible-v99")), 0);
  QCOMPARE(Helper::statusIndexFromCode(QString()), 0);
}

QTEST_MAIN(TstShared)
#include "tst_shared.moc"
