// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Integration: TCP handshake dispatch (quiet/deadline/take/fail/suspend).
// Parser unit tests cannot catch dispatch regressions: a valid-looking
// prefix must not dispatch early, garbage must drop fast, splits must wait.
// NOTE: blocking waitFor* does not pump the event loop, so same-thread
// server slots would starve; all waits here go through QSignalSpy::wait.

#include <QtTest>
#include <QTcpSocket>
#include <QTcpServer>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QTemporaryDir>

#include "core/crypto.h"
#include "core/definitions.h"
#include "messaging/xmlmessage.h"
#include "network/handshake.h"
#include "network/netstreamer.h"
#include "network/tcpnetwork.h"

class TstTcpHandshake : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void wholeFileHandshakeGetsStart();
  void splitFileHandshakeGetsStart();
  void garbageRejectedFast();
  void unknownFileRejected();
  void duplicateMemorySendDialedOnce();
  void duplicateFileSendDialedOnce();
  void memorySendDeliversBytes();
  void emptyMemorySendCompletes();
  void emptyDiskSendCompletes();
  void missingDiskFileErrors();
  void emptyReceiveCompletesOnDisconnect();
  void negativeSizeReceiveErrors();
  void negativeSizeReceiveWithDataErrors();
  void partialReceiveStillErrors();
  void retryAfterErrorAllowed();
  void duplicateHandshakeSecondDropped();
  void receiverInitReplacesDeadSocket();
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
  bool writeStartAndWait(QTcpSocket* peer, const QString& userId, const QString& fileId,
                         FileOp want);
  void forgedSizeReceiveErrors(const QString& fileId, const QString& userId,
                               const QString& target, const QByteArray& extra);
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

bool TstTcpHandshake::writeStartAndWait(QTcpSocket* peer, const QString& userId,
                                        const QString& fileId, FileOp want) {
  bool gotWant = false;
  bool gotOther = false;
  QMetaObject::Connection conn = QObject::connect(
    network, &lmcTcpNetwork::progressReceived, network, [&](QString* user, QString* progress) {
      XmlMessage msg(*progress);
      if(user != nullptr && *user == userId && msg.data(XN_FILEID) == fileId) {
        if(msg.data(XN_FILEOP) == FileOpNames[want])
          gotWant = true;
        else if(msg.data(XN_FILEOP) == FileOpNames[FO_Complete] ||
                msg.data(XN_FILEOP) == FileOpNames[FO_Error])
          gotOther = true;
      }
    });
  QSignalSpy discSpy(peer, &QTcpSocket::disconnected);
  peer->write("START");
  const bool gone = discSpy.wait(5000);
  for(int i = 0; i < 50 && !gotWant && !gotOther; i++)
    QTest::qWait(100);
  QObject::disconnect(conn);
  return gone && gotWant && !gotOther;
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

void TstTcpHandshake::duplicateMemorySendDialedOnce() {
  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("duppeer");
  QString address = QStringLiteral("127.0.0.1");
  QString fileId(32, QLatin1Char('m'));
  QString fileName = QStringLiteral("screenshot-dup.png");
  const QByteArray data("png-bytes");
  const int dupPort = server.serverPort();
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, data, FT_Normal, dupPort);
  QVERIFY(newConnSpy.wait(3000));
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, data, FT_Normal, dupPort);
  QVERIFY(!newConnSpy.wait(500));
}

void TstTcpHandshake::duplicateFileSendDialedOnce() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("disk-dup.txt"));
  QFile disk(path);
  QVERIFY(disk.open(QIODevice::WriteOnly));
  QVERIFY(disk.write("disk-bytes") > 0);
  disk.close();

  XmlMessage xml;
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  xml.addData(XN_FILEID, QString(32, QLatin1Char('p')));
  xml.addData(XN_FILEPATH, path);
  xml.addData(XN_FILENAME, QStringLiteral("disk-dup.txt"));
  xml.addData(XN_FILESIZE, QString::number(QFileInfo(path).size()));
  const QString payload = xml.toString();

  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("diskpeer");
  QString address = QStringLiteral("127.0.0.1");
  const int dupPort = server.serverPort();
  QString first = payload;
  QString second = payload;
  network->initSendFile(&receiverId, &address, &first, dupPort);
  QVERIFY(newConnSpy.wait(3000));
  network->initSendFile(&receiverId, &address, &second, dupPort);
  QVERIFY(!newConnSpy.wait(500));
}

void TstTcpHandshake::memorySendDeliversBytes() {
  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("mempeer");
  QString address = QStringLiteral("127.0.0.1");
  QString fileId(32, QLatin1Char('n'));
  QString fileName = QStringLiteral("screenshot-live.png");
  const QByteArray payload("memory-payload-123");
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, payload, FT_Normal,
                              server.serverPort());
  QVERIFY(newConnSpy.wait(3000));

  QTcpSocket* peer = server.nextPendingConnection();
  QVERIFY(peer != nullptr);
  peer->setParent(&server);
  QSignalSpy readySpy(peer, &QIODevice::readyRead);
  QByteArray handshake;
  for(int i = 0; i < 30 && handshake.size() < lmcHandshake::FileHandshakeFixedLen; i++) {
    QVERIFY(readySpy.wait(1000));
    handshake += peer->readAll();
  }
  QVERIFY(handshake.size() >= lmcHandshake::FileHandshakeFixedLen);
  QVERIFY(handshake.startsWith(QByteArray("FILE") + fileId.toLocal8Bit()));
  QByteArray received;
  QObject::connect(peer, &QIODevice::readyRead, peer, [&]() { received += peer->readAll(); });
  QSignalSpy discSpy(peer, &QTcpSocket::disconnected);
  peer->write("START");
  QVERIFY(discSpy.wait(5000));
  received += peer->readAll();
  QCOMPARE(received, payload);
}

void TstTcpHandshake::emptyMemorySendCompletes() {
  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("zeromempeer");
  QString address = QStringLiteral("127.0.0.1");
  QString fileId(32, QLatin1Char('z'));
  QString fileName = QStringLiteral("empty.png");
  const QByteArray payload;
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, payload, FT_Normal,
                              server.serverPort());
  QVERIFY(newConnSpy.wait(3000));

  QTcpSocket* peer = server.nextPendingConnection();
  QVERIFY(peer != nullptr);
  peer->setParent(&server);
  QSignalSpy readySpy(peer, &QIODevice::readyRead);
  QByteArray handshake;
  for(int i = 0; i < 30 && handshake.size() < lmcHandshake::FileHandshakeFixedLen; i++) {
    QVERIFY(readySpy.wait(1000));
    handshake += peer->readAll();
  }
  QVERIFY(handshake.startsWith(QByteArray("FILE") + fileId.toLocal8Bit()));

  QByteArray received;
  QObject::connect(peer, &QIODevice::readyRead, peer, [&]() { received += peer->readAll(); });
  QVERIFY(writeStartAndWait(peer, receiverId, fileId, FO_Complete));
  received += peer->readAll();
  QVERIFY(received.isEmpty());
}

void TstTcpHandshake::emptyDiskSendCompletes() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("empty.txt"));
  QFile disk(path);
  QVERIFY(disk.open(QIODevice::WriteOnly));
  disk.close();
  QCOMPARE(QFileInfo(path).size(), 0);

  const QString fileId(32, QLatin1Char('y'));
  XmlMessage xml;
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  xml.addData(XN_FILEID, fileId);
  xml.addData(XN_FILEPATH, path);
  xml.addData(XN_FILENAME, QStringLiteral("empty.txt"));
  xml.addData(XN_FILESIZE, QStringLiteral("0"));
  QString payload = xml.toString();

  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("zerodiskpeer");
  QString address = QStringLiteral("127.0.0.1");
  network->initSendFile(&receiverId, &address, &payload, server.serverPort());
  QVERIFY(newConnSpy.wait(3000));

  QTcpSocket* peer = server.nextPendingConnection();
  QVERIFY(peer != nullptr);
  peer->setParent(&server);
  QSignalSpy readySpy(peer, &QIODevice::readyRead);
  QByteArray handshake;
  for(int i = 0; i < 30 && handshake.size() < lmcHandshake::FileHandshakeFixedLen; i++) {
    QVERIFY(readySpy.wait(1000));
    handshake += peer->readAll();
  }
  QVERIFY(handshake.startsWith(QByteArray("FILE") + fileId.toLocal8Bit()));

  QByteArray received;
  QObject::connect(peer, &QIODevice::readyRead, peer, [&]() { received += peer->readAll(); });
  QVERIFY(writeStartAndWait(peer, receiverId, fileId, FO_Complete));
  received += peer->readAll();
  QVERIFY(received.isEmpty());
}

void TstTcpHandshake::missingDiskFileErrors() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("gone.txt"));
  QVERIFY(!QFile::exists(path));

  const QString fileId(32, QLatin1Char('u'));
  XmlMessage xml;
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  xml.addData(XN_FILEID, fileId);
  xml.addData(XN_FILEPATH, path);
  xml.addData(XN_FILENAME, QStringLiteral("gone.txt"));
  xml.addData(XN_FILESIZE, QStringLiteral("0"));
  QString payload = xml.toString();

  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);

  QString receiverId = QStringLiteral("gonepeer");
  QString address = QStringLiteral("127.0.0.1");
  network->initSendFile(&receiverId, &address, &payload, server.serverPort());
  QVERIFY(newConnSpy.wait(3000));

  QTcpSocket* peer = server.nextPendingConnection();
  QVERIFY(peer != nullptr);
  peer->setParent(&server);
  QSignalSpy readySpy(peer, &QIODevice::readyRead);
  QByteArray handshake;
  for(int i = 0; i < 30 && handshake.size() < lmcHandshake::FileHandshakeFixedLen; i++) {
    QVERIFY(readySpy.wait(1000));
    handshake += peer->readAll();
  }
  QVERIFY(handshake.startsWith(QByteArray("FILE") + fileId.toLocal8Bit()));

  QByteArray received;
  QObject::connect(peer, &QIODevice::readyRead, peer, [&]() { received += peer->readAll(); });
  QVERIFY(writeStartAndWait(peer, receiverId, fileId, FO_Error));
  received += peer->readAll();
  QVERIFY(received.isEmpty());
}

void TstTcpHandshake::emptyReceiveCompletesOnDisconnect() {
  const QString fileId(32, QLatin1Char('q'));
  const QString userId = QStringLiteral("zerorcvuser");
  const QString target = tmpDir.filePath(QStringLiteral("rcv-empty.bin"));
  XmlMessage xml;
  xml.addData(XN_FILEID, fileId);
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  xml.addData(XN_FILEPATH, target);
  xml.addData(XN_FILENAME, QStringLiteral("empty.bin"));
  xml.addData(XN_FILESIZE, QStringLiteral("0"));
  QString data = xml.toString();
  QString senderId = userId;
  QString address = QStringLiteral("127.0.0.1");
  network->initReceiveFile(&senderId, &address, &data);

  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));

  bool completed = false;
  bool errored = false;
  QMetaObject::Connection conn = QObject::connect(
    network, &lmcTcpNetwork::progressReceived, network, [&](QString* user, QString* progress) {
      XmlMessage msg(*progress);
      if(user != nullptr && *user == userId && msg.data(XN_FILEID) == fileId) {
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Complete])
          completed = true;
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Error])
          errored = true;
      }
    });
  client->disconnectFromHost();
  for(int i = 0; i < 50 && !completed && !errored; i++)
    QTest::qWait(100);
  QObject::disconnect(conn);
  QVERIFY(completed);
  QVERIFY(!errored);
  QCOMPARE(QFileInfo(target).size(), 0);
}

void TstTcpHandshake::negativeSizeReceiveErrors() {
  forgedSizeReceiveErrors(QString(32, QLatin1Char('v')), QStringLiteral("negsizercvuser"),
                          tmpDir.filePath(QStringLiteral("rcv-neg.bin")), QByteArray());
}

void TstTcpHandshake::negativeSizeReceiveWithDataErrors() {
  forgedSizeReceiveErrors(QString(32, QLatin1Char('x')), QStringLiteral("negdatauser"),
                          tmpDir.filePath(QStringLiteral("rcv-negdata.bin")), QByteArray(16, 'q'));
}

void TstTcpHandshake::forgedSizeReceiveErrors(const QString& fileId, const QString& userId,
                                              const QString& target, const QByteArray& extra) {
  XmlMessage xml;
  xml.addData(XN_FILEID, fileId);
  xml.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  xml.addData(XN_FILEPATH, target);
  xml.addData(XN_FILENAME, QStringLiteral("neg.bin"));
  xml.addData(XN_FILESIZE, QStringLiteral("-1"));
  QString data = xml.toString();
  QString senderId = userId;
  QString address = QStringLiteral("127.0.0.1");
  network->initReceiveFile(&senderId, &address, &data);

  QTcpSocket* client = nullptr;
  connectClient(client);

  bool completed = false;
  bool errored = false;
  QMetaObject::Connection conn = QObject::connect(
    network, &lmcTcpNetwork::progressReceived, network, [&](QString* user, QString* progress) {
      XmlMessage msg(*progress);
      if(user != nullptr && *user == userId && msg.data(XN_FILEID) == fileId) {
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Complete])
          completed = true;
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Error])
          errored = true;
      }
    });
  QSignalSpy dropSpy(client, &QAbstractSocket::disconnected);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  if(!extra.isEmpty()) {
    //  Past the quiet window: the server must dispatch the handshake first,
    //  not glue this onto the userId tail.
    QTest::qWait(lmcHandshake::HandshakeQuietMs + 300);
    client->write(extra);
  }
  if(client->state() != QAbstractSocket::UnconnectedState)
    QVERIFY(dropSpy.wait(3000));
  QVERIFY(client->readAll().isEmpty());
  for(int i = 0; i < 50 && !completed && !errored; i++)
    QTest::qWait(100);
  QObject::disconnect(conn);
  QVERIFY(errored);
  QVERIFY(!completed);
}

void TstTcpHandshake::partialReceiveStillErrors() {
  const QString fileId(32, QLatin1Char('w'));
  const QString userId = QStringLiteral("partialrcvuser");
  registerReceiver(network, fileId, userId);

  QTcpSocket* client = nullptr;
  connectClient(client);
  QSignalSpy readySpy(client, &QIODevice::readyRead);
  client->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(readySpy.wait(3000));
  QCOMPARE(client->readAll(), QByteArray("START"));

  bool completed = false;
  bool errored = false;
  QMetaObject::Connection conn = QObject::connect(
    network, &lmcTcpNetwork::progressReceived, network, [&](QString* user, QString* progress) {
      XmlMessage msg(*progress);
      if(user != nullptr && *user == userId && msg.data(XN_FILEID) == fileId) {
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Complete])
          completed = true;
        if(msg.data(XN_FILEOP) == FileOpNames[FO_Error])
          errored = true;
      }
    });
  client->write(QByteArray(10, 'x'));
  QTest::qWait(200);
  client->disconnectFromHost();
  for(int i = 0; i < 50 && !completed && !errored; i++)
    QTest::qWait(100);
  QObject::disconnect(conn);
  QVERIFY(errored);
  QVERIFY(!completed);
  QVERIFY(!QFile::exists(tmpDir.filePath(QStringLiteral("rcv_avatar.png"))));
}

void TstTcpHandshake::retryAfterErrorAllowed() {
  QTcpServer placeholder(this);
  QVERIFY(placeholder.listen(QHostAddress::LocalHost));
  const int closedPort = placeholder.serverPort();
  placeholder.close();

  QString receiverId = QStringLiteral("retrypeer");
  QString address = QStringLiteral("127.0.0.1");
  QString fileId(32, QLatin1Char('r'));
  QString fileName = QStringLiteral("screenshot-retry.png");
  const QByteArray data("retry-bytes");
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, data, FT_Normal, closedPort);
  bool failed = false;
  QMetaObject::Connection conn = QObject::connect(
    network, &lmcTcpNetwork::progressReceived, network, [&](QString* user, QString* progress) {
      XmlMessage msg(*progress);
      if(user != nullptr && *user == receiverId && msg.data(XN_FILEID) == fileId &&
         msg.data(XN_FILEOP) == FileOpNames[FO_Error])
        failed = true;
    });
  for(int i = 0; i < 50 && !failed; i++)
    QTest::qWait(100);
  QObject::disconnect(conn);
  QVERIFY(failed);

  QTcpServer server(this);
  QVERIFY(server.listen(QHostAddress::LocalHost));
  QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);
  network->initSendMemoryFile(&receiverId, &address, &fileId, &fileName, data, FT_Normal,
                              server.serverPort());
  QVERIFY(newConnSpy.wait(3000));
}

void TstTcpHandshake::duplicateHandshakeSecondDropped() {
  QString fileId(32, QLatin1Char('s'));
  QString userId = QStringLiteral("dupdropuser");
  registerReceiver(network, fileId, userId);

  QTcpSocket* first = nullptr;
  connectClient(first);
  QSignalSpy startSpy(first, &QIODevice::readyRead);
  first->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(startSpy.wait(3000));
  QCOMPARE(first->readAll(), QByteArray("START"));

  QTcpSocket* second = nullptr;
  connectClient(second);
  QSignalSpy dropSpy(second, &QAbstractSocket::disconnected);
  second->write(lmcHandshake::buildFileHandshake(fileId, userId));
  QVERIFY(dropSpy.wait(3000));
  QVERIFY(first->state() == QAbstractSocket::ConnectedState);
  first->disconnectFromHost();
}

void TstTcpHandshake::receiverInitReplacesDeadSocket() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  FileReceiver receiver(QString(32, QLatin1Char('t')), QStringLiteral("deaduser"),
                        dir.filePath(QStringLiteral("rcv.bin")), QStringLiteral("rcv.bin"), 10,
                        QStringLiteral("127.0.0.1"), 1, FT_Normal);
  QTcpSocket* oldSocket = new QTcpSocket(this);
  receiver.init(oldSocket);
  receiver.stop();
  QPointer<QTcpSocket> weakOld = oldSocket;

  QTcpSocket* newSocket = new QTcpSocket(this);
  QPointer<QTcpSocket> weakNew = newSocket;
  receiver.init(newSocket);
  QVERIFY(!weakNew.isNull());
  QTest::qWait(100);
  QVERIFY(weakOld.isNull());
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
