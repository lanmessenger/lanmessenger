// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>

#include <QDir>

#include "core/definitions.h"
#include "messaging/messaging.h"

namespace {

TransFile makeMemory(const QString& id, const QString& user, FileMode mode = FM_Send) {
  TransFile t(id, QString(), user, QDir::temp().absoluteFilePath(QStringLiteral("screenshot-1.png")),
              QStringLiteral("screenshot-1.png"), 1234, mode, FO_Request, FT_Normal);
  t.memoryData = QByteArray("png-bytes");
  t.hasMemory = true;
  return t;
}

TransFile makeDisk(const QString& id, const QString& user, FileMode mode = FM_Send) {
  return TransFile(id, QString(), user, QStringLiteral("/tmp/a.txt"), QStringLiteral("a.txt"), 1024,
                   mode, FO_Request, FT_Normal);
}

} // namespace

class TstFileMemory : public QObject {
  Q_OBJECT

private slots:
  void matchReturnsPayload();
  void wrongIdNoMatch();
  void wrongUserNoMatch();
  void diskEntryNoMatch();
  void receiveModeNoMatch();
  void emptyListNoMatch();
  void nullOutOk();
  void countOnlyMatchingMemory();
};

void TstFileMemory::matchReturnsPayload() {
  QList<TransFile> files = {makeDisk(QStringLiteral("other"), QStringLiteral("u1")),
                            makeMemory(QStringLiteral("f1"), QStringLiteral("u1"))};
  QByteArray out;
  QVERIFY(lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u1"), &out));
  QCOMPARE(out, QByteArray("png-bytes"));
}

void TstFileMemory::wrongIdNoMatch() {
  QList<TransFile> files = {makeMemory(QStringLiteral("f1"), QStringLiteral("u1"))};
  QByteArray out("untouched");
  QVERIFY(!lmcMessaging::findMemoryFileData(files, QStringLiteral("f2"), QStringLiteral("u1"), &out));
  QCOMPARE(out, QByteArray("untouched"));
}

void TstFileMemory::wrongUserNoMatch() {
  QList<TransFile> files = {makeMemory(QStringLiteral("f1"), QStringLiteral("u1"))};
  QByteArray out;
  QVERIFY(!lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u2"), &out));
  QVERIFY(out.isEmpty());
}

void TstFileMemory::diskEntryNoMatch() {
  QList<TransFile> files = {makeDisk(QStringLiteral("f1"), QStringLiteral("u1"))};
  QByteArray out;
  QVERIFY(!lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u1"), &out));
  QVERIFY(out.isEmpty());
}

void TstFileMemory::receiveModeNoMatch() {
  QList<TransFile> files = {makeMemory(QStringLiteral("f1"), QStringLiteral("u1"), FM_Receive)};
  QByteArray out;
  QVERIFY(!lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u1"), &out));
  QVERIFY(out.isEmpty());
}

void TstFileMemory::emptyListNoMatch() {
  QList<TransFile> files;
  QByteArray out;
  QVERIFY(!lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u1"), &out));
}

void TstFileMemory::nullOutOk() {
  QList<TransFile> files = {makeMemory(QStringLiteral("f1"), QStringLiteral("u1"))};
  QVERIFY(lmcMessaging::findMemoryFileData(files, QStringLiteral("f1"), QStringLiteral("u1"), nullptr));
}

void TstFileMemory::countOnlyMatchingMemory() {
  QList<TransFile> files = {makeMemory(QStringLiteral("f1"), QStringLiteral("u1")),
                            makeMemory(QStringLiteral("f2"), QStringLiteral("u1")),
                            makeMemory(QStringLiteral("f3"), QStringLiteral("u2")),
                            makeDisk(QStringLiteral("f4"), QStringLiteral("u1")),
                            makeMemory(QStringLiteral("f5"), QStringLiteral("u1"), FM_Receive)};
  QCOMPARE(lmcMessaging::countMemoryTransfers(files, QStringLiteral("u1")), 2);
  QCOMPARE(lmcMessaging::countMemoryTransfers(files, QStringLiteral("u2")), 1);
  QCOMPARE(lmcMessaging::countMemoryTransfers(files, QStringLiteral("nobody")), 0);
}

QTEST_MAIN(TstFileMemory)
#include "tst_filememory.moc"
