// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>
#include <QSysInfo>

#include "core/shared.h"
#include "network/handshake.h"

using lmcHandshake::HandshakeType;

class TstHandshake : public QObject {
  Q_OBJECT

private slots:
  void fileIdLenMatchesUuid();
  void shortUserId();
  void hashedUserId();
  void veryLongUserId();
  void msgWithLongId();
  void splitSegmentsNeedMore();
  void partialFileNeedsMore();
  void boundarySizesWait();
  void tooShortNeedsMore();
  void garbageIsInvalid();
  void oversizeIsInvalid();
  void generatedIdsFitInCap();
  void boundaryLengths();
  void nonAsciiRoundTrip();
  void buildRoundTrip();
};

void TstHandshake::fileIdLenMatchesUuid() {
  //	getUuid() format change must fail here, not as a dropped transfer.
  QCOMPARE(Helper::getUuid().size(), lmcHandshake::FileIdLen);
}

void TstHandshake::shortUserId() {
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  QString userId = QStringLiteral("BC2411FEB06Fdev");
  auto parsed = lmcHandshake::parseHandshake(lmcHandshake::buildFileHandshake(fileId, userId));
  QCOMPARE(parsed.type, HandshakeType::File);
  QCOMPARE(parsed.fileId, fileId);
  QCOMPARE(parsed.userId, userId);
}

void TstHandshake::hashedUserId() {
  //	34-char id, 70-byte header: old read(64) cut it.
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  QString userId = QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf");
  QByteArray wire = lmcHandshake::buildFileHandshake(fileId, userId);
  QVERIFY(wire.size() > 64);
  auto parsed = lmcHandshake::parseHandshake(wire);
  QCOMPARE(parsed.type, HandshakeType::File);
  QCOMPARE(parsed.fileId, fileId);
  QCOMPARE(parsed.userId, userId);
}

void TstHandshake::veryLongUserId() {
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  QString userId = QStringLiteral("BC2411FEB06FVeryLongTestUserNameForAvatarBug123");
  auto parsed = lmcHandshake::parseHandshake(lmcHandshake::buildFileHandshake(fileId, userId));
  QCOMPARE(parsed.type, HandshakeType::File);
  QCOMPARE(parsed.fileId, fileId);
  QCOMPARE(parsed.userId, userId);
}

void TstHandshake::msgWithLongId() {
  QString userId = QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf");
  auto parsed = lmcHandshake::parseHandshake(lmcHandshake::buildMsgHandshake(userId));
  QCOMPARE(parsed.type, HandshakeType::Msg);
  QVERIFY(parsed.fileId.isEmpty());
  QCOMPARE(parsed.userId, userId);
}

void TstHandshake::splitSegmentsNeedMore() {
  QByteArray wire =
    lmcHandshake::buildFileHandshake(QStringLiteral("0123456789abcdef0123456789abcdef"),
                                     QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf"));
  QCOMPARE(lmcHandshake::parseHandshake(wire.left(2)).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(wire.left(10)).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(wire.left(lmcHandshake::FileHandshakeFixedLen - 1)).type,
           HandshakeType::NeedMore);
  auto parsed = lmcHandshake::parseHandshake(wire);
  QCOMPARE(parsed.type, HandshakeType::File);
  QCOMPARE(parsed.userId, QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf"));
}

void TstHandshake::partialFileNeedsMore() {
  QByteArray partial =
    QByteArray(lmcHandshake::FileTag) + QByteArray("0123456789abcdef");
  QVERIFY(partial.size() > lmcHandshake::FileTagLen);
  QVERIFY(partial.size() < lmcHandshake::FileHandshakeFixedLen);
  QCOMPARE(lmcHandshake::parseHandshake(partial).type, HandshakeType::NeedMore);
}

void TstHandshake::boundarySizesWait() {
  //	A bare tag or a fixed part without userId may still be a split:
  //	only the deadline drops it.
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray(lmcHandshake::MsgTag)).type,
           HandshakeType::NeedMore);
  QByteArray noUserId =
    QByteArray(lmcHandshake::FileTag) + QByteArray("0123456789abcdef0123456789abcdef");
  QCOMPARE(noUserId.size(), lmcHandshake::FileHandshakeFixedLen);
  QCOMPARE(lmcHandshake::parseHandshake(noUserId).type, HandshakeType::NeedMore);
}

void TstHandshake::tooShortNeedsMore() {
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray()).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("F")).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("FI")).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("FIL")).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("M")).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("MS")).type, HandshakeType::NeedMore);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("X")).type, HandshakeType::Invalid);
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("XY")).type, HandshakeType::Invalid);
}

void TstHandshake::garbageIsInvalid() {
  QCOMPARE(lmcHandshake::parseHandshake(QByteArray("XXXXuser")).type, HandshakeType::Invalid);
}

void TstHandshake::oversizeIsInvalid() {
  //	Over the cap must not force a huge allocation.
  QByteArray big(lmcHandshake::MaxHandshakeLen + 1, 'x');
  big.replace(0, lmcHandshake::FileTagLen, lmcHandshake::FileTag);
  QCOMPARE(lmcHandshake::parseHandshake(big).type, HandshakeType::Invalid);
}

void TstHandshake::generatedIdsFitInCap() {
  //	Real makeUserId with every base source and the longest login:
  //	its output must never read back as Invalid.
  QStringList logons = {QString(256, QLatin1Char('x')), QString(256, QChar(0x0436))};
  QStringList bases = {QStringLiteral("BC:24:11:FE:B0:6F"), Helper::getUuid(),
                       QString(64, QLatin1Char('a'))};
  QByteArray machineId = QSysInfo::machineUniqueId();
  if(!machineId.isEmpty())
    bases << QString::fromLatin1(machineId);
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  for(const QString& base : bases) {
    for(const QString& logon : logons) {
      QString userId = lmcHandshake::makeUserId(base, logon);
      QByteArray wire = lmcHandshake::buildFileHandshake(fileId, userId);
      QVERIFY2(wire.size() <= lmcHandshake::MaxHandshakeLen, qPrintable(base));
      auto parsed = lmcHandshake::parseHandshake(wire);
      QCOMPARE(parsed.type, HandshakeType::File);
      //	Wire is local8Bit: exact match only under UTF-8 locale (see nonAsciiRoundTrip).
      QString expected = QString::fromLocal8Bit(userId.toLocal8Bit());
      QCOMPARE(parsed.userId, expected);
    }
  }
  QString localId = lmcHandshake::makeUserId(Helper::getUuid(), Helper::getLogonName());
  QVERIFY(lmcHandshake::buildMsgHandshake(localId).size() <= lmcHandshake::MaxHandshakeLen);
  QCOMPARE(lmcHandshake::parseHandshake(lmcHandshake::buildMsgHandshake(localId)).type,
           HandshakeType::Msg);
}

void TstHandshake::boundaryLengths() {
  //	Cap is bytes on the wire: full cap parses, one more does not.
  constexpr int maxUserIdBytes = lmcHandshake::MaxHandshakeLen - lmcHandshake::FileHandshakeFixedLen;
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  QString atCap(maxUserIdBytes, QLatin1Char('u'));
  QByteArray wire = lmcHandshake::buildFileHandshake(fileId, atCap);
  QCOMPARE(wire.size(), lmcHandshake::MaxHandshakeLen);
  auto parsed = lmcHandshake::parseHandshake(wire);
  QCOMPARE(parsed.type, HandshakeType::File);
  QCOMPARE(parsed.userId, atCap);
  QString overCap(maxUserIdBytes + 1, QLatin1Char('u'));
  QCOMPARE(lmcHandshake::parseHandshake(lmcHandshake::buildFileHandshake(fileId, overCap)).type,
           HandshakeType::Invalid);
}
void TstHandshake::nonAsciiRoundTrip() {
  QString fileId = QStringLiteral("0123456789abcdef0123456789abcdef");
  QString userId = QString::fromUtf8("BC2411FEB06F-\u0432\u0444");
  //	Parser contract is the local encoding round-trip, not the locale itself.
  QString expected = QString::fromLocal8Bit(userId.toLocal8Bit());
  auto file = lmcHandshake::parseHandshake(lmcHandshake::buildFileHandshake(fileId, userId));
  QCOMPARE(file.type, HandshakeType::File);
  QCOMPARE(file.userId, expected);
  auto msg = lmcHandshake::parseHandshake(lmcHandshake::buildMsgHandshake(userId));
  QCOMPARE(msg.type, HandshakeType::Msg);
  QCOMPARE(msg.userId, expected);
}
void TstHandshake::buildRoundTrip() {
  QString fileId = QStringLiteral("abcdef0123456789abcdef0123456789");
  QString userId = QStringLiteral("7A464854C203vf");
  auto file = lmcHandshake::parseHandshake(lmcHandshake::buildFileHandshake(fileId, userId));
  QCOMPARE(file.type, HandshakeType::File);
  QCOMPARE(file.fileId, fileId);
  QCOMPARE(file.userId, userId);
  auto msg = lmcHandshake::parseHandshake(lmcHandshake::buildMsgHandshake(userId));
  QCOMPARE(msg.type, HandshakeType::Msg);
  QCOMPARE(msg.userId, userId);
}

QTEST_MAIN(TstHandshake)
#include "tst_handshake.moc"
