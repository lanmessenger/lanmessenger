// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Integration: TCP handshake dispatch (quiet/deadline/take/fail/suspend).
// Parser unit tests cannot catch dispatch regressions: a valid-looking
// prefix must not dispatch early, garbage must drop fast, splits must wait.
// NOTE: blocking waitFor* does not pump the event loop, so same-thread
// server slots would starve; all waits here go through QSignalSpy::wait.

#include <QtTest>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "core/crypto.h"
#include "core/definitions.h"
#include "messaging/xmlmessage.h"
#include "network/handshake.h"
#include "network/tcpnetwork.h"

class TstTcpHandshake : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void wholeFileHandshakeGetsStart();
  void splitFileHandshakeGetsStart();
  void garbageRejectedFast();
  void unknownFileRejected();
  void msgHandshakeGetsReply();
  void peerAbortThenHealthy();
  void silentPeerHitsDeadline();
  void invalidThenHealthy();
  void splitAtExactBoundaryWaitsPastQuiet();
  void teardownWithLiveHandoffDoesNotCrash();
  void cleanupTestCase();

private:
  void connectClient(QTcpSocket*& client);
  void connectClientTo(QTcpSocket*& client, int targetPort);
  void registerReceiver(lmcTcpNetwork* net, const QString& fileId, const QString& userId);
  bool waitDisconnected(QTcpSocket* client, int timeout);

  lmcTcpNetwork* network = nullptr;
  lmcCrypto* crypto = nullptr;
  QTemporaryDir tmpDir;
  int port = 0;
};

void TstTcpHandshake::initTestCase() {
  network = new lmcTcpNetwork;
  crypto = new lmcCrypto;
  crypto->generateRSA();
  network->setCrypto(crypto);
  network->init(0);
  network->start();
  port = network->serverPort();
  QVERIFY(port != 0);
}

void TstTcpHandshake::connectClient(QTcpSocket*& client) {
  connectClientTo(client, port);
}

void TstTcpHandshake::connectClientTo(QTcpSocket*& client, int targetPort) {
  client = new QTcpSocket(this);
  QSignalSpy connectedSpy(client, &QAbstractSocket::connected);
  client->connectToHost(QHostAddress::LocalHost, targetPort);
  QVERIFY(connectedSpy.wait(3000));
}

void TstTcpHandshake::registerReceiver(lmcTcpNetwork* net, const QString& fileId,
                                       const QString& userId) {
  XmlMessage xml;
  xml.addData(XN_FILEID, fileId);
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Avatar]);
  xml.addData(XN_FILEPATH, tmpDir.filePath(QStringLiteral("rcv_avatar.png")));
  xml.addData(XN_FILENAME, QStringLiteral("avatar.png"));
  xml.addData(XN_FILESIZE, QStringLiteral("12345"));
  QString data = xml.toString();
  QString senderId = userId;
  QString address = QStringLiteral("127.0.0.1");
  net->initReceiveFile(&senderId, &address, &data);
}

bool TstTcpHandshake::waitDisconnected(QTcpSocket* client, int timeout) {
  QSignalSpy disconnectedSpy(client, &QAbstractSocket::disconnected);
  if(client->state() == QAbstractSocket::UnconnectedState)
    return true;
  return disconnectedSpy.wait(timeout);
}

void TstTcpHandshake::wholeFileHandshakeGetsStart() {
  QString fileId(32, QLatin1Char('a'));
  QString userId = QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf");
  registerReceiver(network, fileId, userId);
  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));
  client->disconnectFromHost();
}

void TstTcpHandshake::splitFileHandshakeGetsStart() {
  //	36 + rest: the old code dispatched the truncated prefix and dropped.
  QString fileId(32, QLatin1Char('b'));
  QString userId = QStringLiteral("BC2411FEB06FVeryLongTestUserNameForAvatarBug123");
  registerReceiver(network, fileId, userId);
  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  QByteArray wire = lmcHandshake::buildFileHandshake(fileId, userId);
  client->write(wire.left(lmcHandshake::FileHandshakeFixedLen));
  QTest::qWait(30);
  client->write(wire.mid(lmcHandshake::FileHandshakeFixedLen));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));
  client->disconnectFromHost();
}

void TstTcpHandshake::garbageRejectedFast() {
  QTcpSocket* client = nullptr;
  connectClient(client);
  client->write(QByteArray("XXX"));
  QVERIFY(waitDisconnected(client, 3000));
}

void TstTcpHandshake::unknownFileRejected() {
  QTcpSocket* client = nullptr;
  connectClient(client);
  client->write(
    lmcHandshake::buildFileHandshake(QString(32, QLatin1Char('c')), QStringLiteral("nosuchuser")));
  QVERIFY(waitDisconnected(client, 3000));
}

void TstTcpHandshake::msgHandshakeGetsReply() {
  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildMsgHandshake(QStringLiteral("TESTUSER123")));
  QVERIFY(readySpy.wait(3000));
  QVERIFY(!client->readAll().isEmpty());
  client->disconnectFromHost();
}

void TstTcpHandshake::peerAbortThenHealthy() {
  QTcpSocket* gone = nullptr;
  connectClient(gone);
  gone->write(QByteArray("FIL"));
  gone->abort();
  QTest::qWait(300);
  QString fileId(32, QLatin1Char('d'));
  QString userId = QStringLiteral("7A464854C203vf");
  registerReceiver(network, fileId, userId);
  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));
  client->disconnectFromHost();
}

void TstTcpHandshake::silentPeerHitsDeadline() {
  QTcpSocket* client = nullptr;
  connectClient(client);
  QVERIFY(waitDisconnected(client, lmcHandshake::HandshakeTimeoutMs + 2000));
}

void TstTcpHandshake::invalidThenHealthy() {
  QTcpSocket* bad = nullptr;
  connectClient(bad);
  bad->write(QByteArray("XXX"));
  QVERIFY(waitDisconnected(bad, 3000));
  QString fileId(32, QLatin1Char('e'));
  QString userId = QStringLiteral("7A464854C203vf");
  registerReceiver(network, fileId, userId);
  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));
  client->disconnectFromHost();
}

void TstTcpHandshake::splitAtExactBoundaryWaitsPastQuiet() {
  //	36 bytes then a pause past quiet: the first quiet must wait, not drop.
  QString fileId(32, QLatin1Char('g'));
  QString userId = QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf");
  registerReceiver(network, fileId, userId);
  QTcpSocket* file = nullptr;
  connectClient(file);
  QSignalSpy fileReady(file, &QIODevice::readyRead);
  QByteArray wire = lmcHandshake::buildFileHandshake(fileId, userId);
  file->write(wire.left(lmcHandshake::FileHandshakeFixedLen));
  QTest::qWait(lmcHandshake::HandshakeQuietMs + 150);
  QCOMPARE(file->state(), QAbstractSocket::ConnectedState);
  file->write(wire.mid(lmcHandshake::FileHandshakeFixedLen));
  QVERIFY(fileReady.wait(3000));
  QCOMPARE(file->readAll(), QByteArray("START"));
  file->disconnectFromHost();
  QTcpSocket* msg = nullptr;
  connectClient(msg);
  QSignalSpy msgReady(msg, &QIODevice::readyRead);
  QByteArray msgWire = lmcHandshake::buildMsgHandshake(QStringLiteral("BOUNDARYUSER"));
  msg->write(msgWire.left(lmcHandshake::MsgTagLen));
  QTest::qWait(lmcHandshake::HandshakeQuietMs + 150);
  QCOMPARE(msg->state(), QAbstractSocket::ConnectedState);
  msg->write(msgWire.mid(lmcHandshake::MsgTagLen));
  QVERIFY(msgReady.wait(3000));
  QVERIFY(!msg->readAll().isEmpty());
  msg->disconnectFromHost();
}

void TstTcpHandshake::teardownWithLiveHandoffDoesNotCrash() {
  lmcTcpNetwork* net = new lmcTcpNetwork;
  net->setCrypto(crypto);
  net->init(0);
  net->start();
  int livePort = net->serverPort();
  QVERIFY(livePort != 0);
  QTcpSocket* msg = nullptr;
  connectClientTo(msg, livePort);
  QSignalSpy msgReady(msg, &QIODevice::readyRead);
  msg->write(lmcHandshake::buildMsgHandshake(QStringLiteral("LIVEUSER")));
  QVERIFY(msgReady.wait(3000));
  QVERIFY(!msg->readAll().isEmpty());
  QString fileId(32, QLatin1Char('f'));
  registerReceiver(net, fileId, QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf"));
  QTcpSocket* file = nullptr;
  connectClientTo(file, livePort);
  QSignalSpy fileReady(file, &QIODevice::readyRead);
  file->write(lmcHandshake::buildFileHandshake(
    fileId, QStringLiteral("2f2f342dde284c918f4dc8ebf8f369f5vf")));
  QVERIFY(fileReady.wait(3000));
  QCOMPARE(file->readAll(), QByteArray("START"));
  QTcpSocket* pending = nullptr;
  connectClientTo(pending, livePort);
  delete net;
  msg->abort();
  file->abort();
  pending->abort();
  QTest::qWait(300);
}

void TstTcpHandshake::cleanupTestCase() {
  network->stop();
  delete network;
  network = nullptr;
  delete crypto;
  crypto = nullptr;
}

QTEST_MAIN(TstTcpHandshake)
#include "tst_tcphandshake.moc"
