// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <utility>
#include "core/lmccategories.h"
#include "core/shared.h"
#include "core/crypto.h"
#include "tcpnetwork.h"
#include "netstreamer.h"
#include "handshake.h"
#include "datagram.h"
#include "messaging/xmlmessage.h"
#include "core/settings.h"

lmcTcpNetwork::lmcTcpNetwork(void) {
  sendList.clear();
  receiveList.clear();
  messageMap.clear();
  locMsgStream = NULL;
  crypto = NULL;
  isRunning = false;
  stoppingForExit = false;
  ipAddress = QHostAddress::Null;
  server = new QTcpServer(this);
  connect(server, &QTcpServer::newConnection, this, &lmcTcpNetwork::server_newConnection);
}

lmcTcpNetwork::~lmcTcpNetwork(void) {
  //	Members die before children: reap the sockets here, or a child's
  //	destroyed() would touch a dead map. failHandshake is parenthood-proof.
  QList<QTcpSocket*> pending = pendingHandshake_.keys();
  for(int index = 0; index < pending.count(); index++)
    failHandshake(pending[index]);
}

void lmcTcpNetwork::init(int nPort) {
  tcpPort = nPort;
}

void lmcTcpNetwork::start(void) {
  if(stoppingForExit) {
    qCInfo(lmcNetTcp(), "TCP start ignored, stopping for exit");
    return;
  }
  qCInfo(lmcNetTcp(), "Starting TCP server");
  isRunning = server->listen(QHostAddress::Any, tcpPort > 0 ? tcpPort : IDS_TCPPORT_LEGACY_VAL);
  if(!isRunning && tcpPort == 0 && server->serverError() == QAbstractSocket::AddressInUseError) {
    isRunning = server->listen(QHostAddress::Any, 0);
  }
  if(isRunning) {
    int actualPort = server->serverPort();
    qCInfo(lmcNetTcp(), "%s", qPrintable("TCP server listening on port " + QString::number(actualPort)));
  } else {
    qCCritical(lmcNetTcp(), "%s", qPrintable("TCP server listening failed " + server->errorString()));
  }
}

void lmcTcpNetwork::suspend(void) {
  server->close();
  //	Symmetric with remotes: drop, not just stop, so a silently closed
  //	loopback stream can not linger.
  dropConnection(&localId);
  //	Silent transport (disconnect before stop), presence by mass-remove.
  QList<QString> peerIds = messageMap.keys();
  for(int index = 0; index < peerIds.count(); index++) {
    QString peerId = peerIds[index];
    dropConnection(&peerId);
  }
  //	Undecided sockets die with the transport, not on their timers.
  QList<QTcpSocket*> pending = pendingHandshake_.keys();
  for(int index = 0; index < pending.count(); index++)
    failHandshake(pending[index]);
  isRunning = false;
}

void lmcTcpNetwork::stop(void) {
  stoppingForExit = true;
  suspend();
  for(int i = 0; i < sendList.count(); i++)
    sendList[i]->stop();
  for(int i = 0; i < receiveList.count(); i++)
    receiveList[i]->stop();
}

void lmcTcpNetwork::setLocalId(QString* lpszLocalId) {
  localId = *lpszLocalId;
}

void lmcTcpNetwork::setCrypto(lmcCrypto* pCrypto) {
  crypto = pCrypto;
}

void lmcTcpNetwork::addConnection(QString* lpszUserId, QString* lpszAddress, int nPort) {
  if(!isRunning) {
    qCWarning(lmcNetTcp(), "TCP server not running. Unable to connect");
    return;
  }

  int peerPort = nPort > 0 ? nPort : IDS_TCPPORT_LEGACY_VAL;
  qCInfo(lmcNetTcp(), "%s",
         qPrintable("Connecting to user " + *lpszUserId + " at " + *lpszAddress + ":" + QString::number(peerPort)));

  MsgStream* msgStream = new MsgStream(localId, *lpszUserId, *lpszAddress, peerPort);
  connect(msgStream, &MsgStream::connectionLost, this, &lmcTcpNetwork::msgStream_connectionLost);
  connect(msgStream, &MsgStream::messageReceived, this, &lmcTcpNetwork::receiveMessage);

  //	Its late connectionLost must not kill the new entry.
  dropConnection(lpszUserId);

  //	if connecting to own machine, this stream will be stored in local message stream, else in list
  if(lpszUserId->compare(localId) == 0)
    locMsgStream = msgStream;
  else
    messageMap.insert(*lpszUserId, msgStream);
  msgStream->init();
}

void lmcTcpNetwork::sendMessage(QString* lpszReceiverId, QString* lpszData) {
  if(!isRunning) {
    qCWarning(lmcNetTcp(), "TCP server not running. Message not sent");
    return;
  }

  MsgStream* msgStream;

  if(lpszReceiverId->compare(localId) == 0)
    msgStream = locMsgStream;
  else
    msgStream = messageMap.value(*lpszReceiverId, NULL);

  if(!msgStream) {
    qCWarning(lmcNetTcp(), "Socket not found. Message sending failed");
    return;
  }

  //	Write only on a live stream: bytes written while still connecting
  //	overtake the MSG handshake magic (the receiver keys the socket on
  //	it), so they would kill the handshake instead of being delivered.
  //	Such messages stay in pending and leave on the retry timeout.
  if(!msgStream->isConnected()) {
    qCDebug(lmcNetTcp(), "%s", qPrintable("Socket not connected. Message sending skipped for user " + *lpszReceiverId));
    return;
  }

  qCDebug(lmcNetTcp(), "%s", qPrintable("Sending TCP data stream to user " + *lpszReceiverId));
  QByteArray clearData = lpszData->toUtf8();
  QByteArray cipherData = crypto->encrypt(lpszReceiverId, clearData);
  if(cipherData.isEmpty()) {
    qCWarning(lmcNetTcp(), "Message could not be sent");
    return;
  }
  //	cipherData should now contain encrypted content
  Datagram::addHeader(DT_Message, cipherData);
  msgStream->sendMessage(cipherData);
}

//	Point-in-time: flips back via dropConnection or removeUser.
bool lmcTcpNetwork::canSendTo(QString* lpszUserId) {
  if(!isRunning)
    return false;
  if(lpszUserId->compare(localId) == 0)
    return locMsgStream != NULL && crypto && crypto->hasSession(lpszUserId);
  if(!messageMap.contains(*lpszUserId))
    return false;
  return crypto && crypto->hasSession(lpszUserId);
}

//	Without the session check: redial only when nothing is alive.
bool lmcTcpNetwork::hasConnectedStream(QString* lpszUserId) {
  if(!isRunning)
    return false;
  if(lpszUserId->compare(localId) == 0 && locMsgStream && locMsgStream->isConnected())
    return true;
  MsgStream* msgStream = messageMap.value(*lpszUserId, NULL);
  return msgStream && msgStream->isConnected();
}

//	Connecting counts as in-flight: redial must not kill it.
bool lmcTcpNetwork::hasConnectingStream(QString* lpszUserId) {
  if(!isRunning)
    return false;
  if(lpszUserId->compare(localId) == 0 && locMsgStream && locMsgStream->isConnecting())
    return true;
  MsgStream* msgStream = messageMap.value(*lpszUserId, NULL);
  return msgStream && msgStream->isConnecting();
}

void lmcTcpNetwork::initSendFile(QString* lpszReceiverId, QString* lpszAddress, QString* lpszData, int nPort) {
  XmlMessage xmlMessage(*lpszData);
  if(xmlMessage.data(XN_FILEID).isEmpty()) {
    qCWarning(lmcNetTcp(), "File send with empty id to user %s rejected",
              qPrintable(*lpszReceiverId));
    return;
  }
  // Live duplicate: in-flight sender owns it; retry after its Complete/Error.
  if(getSender(xmlMessage.data(XN_FILEID), *lpszReceiverId)) {
    qCWarning(lmcNetTcp(), "Duplicate file send for %s to user %s suppressed",
              qPrintable(xmlMessage.data(XN_FILEID)), qPrintable(*lpszReceiverId));
    return;
  }
  int type = Helper::indexOf(FileTypeNames, FT_Max, xmlMessage.data(XN_FILETYPE));

  int peerPort = nPort > 0 ? nPort : IDS_TCPPORT_LEGACY_VAL;
  qCInfo(lmcNetTcp(), "%s",
         qPrintable("Sending file " + xmlMessage.data(XN_FILEID) + " to user " + *lpszReceiverId + " at " +
                    *lpszAddress + ":" + QString::number(peerPort)));

  FileSender* sender = new FileSender(xmlMessage.data(XN_FILEID), localId, *lpszReceiverId, xmlMessage.data(XN_FILEPATH),
                                      xmlMessage.data(XN_FILENAME), xmlMessage.data(XN_FILESIZE).toLongLong(), *lpszAddress, peerPort, (FileType)type);
  armSender(sender);
}

void lmcTcpNetwork::armSender(FileSender* sender) {
  connect(sender, &FileSender::progressUpdated, this, &lmcTcpNetwork::update);
  sendList.prepend(sender);
  sender->init();
}

void lmcTcpNetwork::initSendMemoryFile(QString* lpszReceiverId, QString* lpszAddress, QString* lpszFileId,
                                       QString* lpszFileName, QByteArray fileData,
                                       FileType nType, int nPort) {
  if(lpszFileId->isEmpty()) {
    qCWarning(lmcNetTcp(), "Memory file send with empty id to user %s rejected",
              qPrintable(*lpszReceiverId));
    return;
  }
  // Live duplicate: in-flight sender owns it; retry after its Complete/Error.
  if(getSender(*lpszFileId, *lpszReceiverId)) {
    qCWarning(lmcNetTcp(), "Duplicate memory file send for %s to user %s suppressed",
              qPrintable(*lpszFileId), qPrintable(*lpszReceiverId));
    return;
  }
  if(nType == FT_Folder) {
    qCWarning(lmcNetTcp(), "Memory file send with folder type rejected for %s",
              qPrintable(*lpszFileId));
    return;
  }
  if(fileData.isEmpty()) {
    qCWarning(lmcNetTcp(), "Memory file send with empty payload rejected for %s",
              qPrintable(*lpszFileId));
    return;
  }
  int peerPort = nPort > 0 ? nPort : IDS_TCPPORT_LEGACY_VAL;
  qCInfo(lmcNetTcp(), "%s",
         qPrintable("Sending memory file " + *lpszFileId + " to user " + *lpszReceiverId + " at " +
                    *lpszAddress + ":" + QString::number(peerPort)));

  FileSender* sender =
    new FileSender(*lpszFileId, localId, *lpszReceiverId, *lpszFileName, std::move(fileData), *lpszAddress, peerPort, nType);
  armSender(sender);
}

void lmcTcpNetwork::initReceiveFile(QString* lpszSenderId, QString* lpszAddress, QString* lpszData) {
  XmlMessage xmlMessage(*lpszData);
  int type = Helper::indexOf(FileTypeNames, FT_Max, xmlMessage.data(XN_FILETYPE));

  FileReceiver* receiver = new FileReceiver(xmlMessage.data(XN_FILEID), *lpszSenderId, xmlMessage.data(XN_FILEPATH),
                                            xmlMessage.data(XN_FILENAME), xmlMessage.data(XN_FILESIZE).toLongLong(), *lpszAddress, tcpPort, (FileType)type);
  connect(receiver, &FileReceiver::progressUpdated, this, &lmcTcpNetwork::update);
  receiveList.prepend(receiver);
}

void lmcTcpNetwork::fileOperation(FileMode mode, QString* lpszUserId, QString* lpszData) {
  Q_UNUSED(lpszUserId);

  XmlMessage xmlMessage(*lpszData);

  int fileOp = Helper::indexOf(FileOpNames, FO_Max, xmlMessage.data(XN_FILEOP));
  QString id = xmlMessage.data(XN_FILEID);

  if(mode == FM_Send) {
    FileSender* sender = getSender(id, *lpszUserId);
    if(!sender)
      return;

    switch(fileOp) {
    case FO_Cancel:
    case FO_Abort:
      sender->stop();
      removeSender(sender);
      break;
    }
  } else {
    FileReceiver* receiver = getReceiver(id, *lpszUserId);
    if(!receiver)
      return;

    switch(fileOp) {
    case FO_Cancel:
    case FO_Abort:
      receiver->stop();
      removeReceiver(receiver);
      break;
    }
  }
}

void lmcTcpNetwork::settingsChanged(void) {
}

void lmcTcpNetwork::setIPAddress(const QString& szAddress) {
  ipAddress = QHostAddress(szAddress);
}

int lmcTcpNetwork::serverPort(void) const {
  if(!isRunning)
    return 0;
  int actualPort = server->serverPort();
  return actualPort > 0 ? actualPort : tcpPort;
}

void lmcTcpNetwork::server_newConnection(void) {
  qCInfo(lmcNetTcp(), "New connection received");
  QTcpSocket* socket = server->nextPendingConnection();
  if(!socket)
    return;
  PendingHandshake pending;
  pending.quiet = new QTimer(this);
  pending.quiet->setSingleShot(true);
  pending.quiet->setInterval(lmcHandshake::HandshakeQuietMs);
  connect(pending.quiet, &QTimer::timeout, this, &lmcTcpNetwork::handshake_quietTimeout);
  pending.deadline = new QTimer(this);
  pending.deadline->setSingleShot(true);
  pending.deadline->setInterval(lmcHandshake::HandshakeTimeoutMs);
  connect(pending.deadline, &QTimer::timeout, this, &lmcTcpNetwork::handshake_deadlineTimeout);
  pending.deadline->start();
  pendingHandshake_.insert(socket, pending);
  connect(socket, &QIODevice::readyRead, this, &lmcTcpNetwork::socket_readyRead);
  connect(socket, &QAbstractSocket::disconnected, this, &lmcTcpNetwork::handshake_peerGone);
  connect(socket, &QAbstractSocket::errorOccurred, this, &lmcTcpNetwork::handshake_peerGone);
  connect(socket, &QObject::destroyed, this, &lmcTcpNetwork::socket_destroyed);
}

void lmcTcpNetwork::socket_readyRead(void) {
  QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
  auto it = pendingHandshake_.find(socket);
  if(it == pendingHandshake_.end())
    return;
  //	No pushback of the tail: both senders emit the handshake and wait
  //	for a reply, so nothing legitimate follows it in the same flight.
  it.value().buf += socket->readAll();
  if(it.value().buf.size() > lmcHandshake::MaxHandshakeLen) {
    failHandshake(socket);
    return;
  }
  if(!it.value().buf.isEmpty() && it.value().buf[0] != 'M' && it.value().buf[0] != 'F') {
    //	First byte is immutable: this can never grow into a handshake.
    failHandshake(socket);
    return;
  }
  it.value().quiet->start();
}

void lmcTcpNetwork::handshake_quietTimeout(void) {
  auto it = findPending(qobject_cast<QTimer*>(sender()));
  if(it == pendingHandshake_.end())
    return;
  lmcHandshake::Handshake handshake = lmcHandshake::parseHandshake(it.value().buf);
  if(handshake.type == lmcHandshake::HandshakeType::NeedMore)
    return;
  QTcpSocket* socket = it.key();
  takeHandshake(socket);
  if(handshake.type == lmcHandshake::HandshakeType::Msg) {
    addMsgSocket(&handshake.userId, socket);
  } else if(handshake.type == lmcHandshake::HandshakeType::File) {
    addFileSocket(&handshake.fileId, &handshake.userId, socket);
  } else {
    //	Stale id or garbage: take ownership, do not leak.
    socket->abort();
    socket->deleteLater();
  }
}

void lmcTcpNetwork::handshake_deadlineTimeout(void) {
  auto it = findPending(qobject_cast<QTimer*>(sender()));
  if(it != pendingHandshake_.end())
    failHandshake(it.key());
}

void lmcTcpNetwork::socket_destroyed(QObject* socket) {
  takeHandshake(qobject_cast<QTcpSocket*>(socket));
}

void lmcTcpNetwork::handshake_peerGone(void) {
  QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
  if(socket)
    failHandshake(socket);
}

QMap<QTcpSocket*, lmcTcpNetwork::PendingHandshake>::iterator lmcTcpNetwork::findPending(QTimer* timer) {
  for(auto it = pendingHandshake_.begin(); it != pendingHandshake_.end(); ++it) {
    if(it.value().quiet == timer || it.value().deadline == timer)
      return it;
  }
  return pendingHandshake_.end();
}

void lmcTcpNetwork::takeHandshake(QTcpSocket* socket) {
  auto it = pendingHandshake_.find(socket);
  if(it == pendingHandshake_.end())
    return;
  it.value().quiet->stop();
  it.value().quiet->deleteLater();
  it.value().deadline->stop();
  it.value().deadline->deleteLater();
  pendingHandshake_.erase(it);
  //	All network-owned hooks: after handoff the socket belongs to the
  //	stream, and a leftover peerGone would abort a live transfer.
  disconnect(socket, &QIODevice::readyRead, this, &lmcTcpNetwork::socket_readyRead);
  disconnect(socket, &QAbstractSocket::disconnected, this, &lmcTcpNetwork::handshake_peerGone);
  disconnect(socket, &QAbstractSocket::errorOccurred, this, &lmcTcpNetwork::handshake_peerGone);
  disconnect(socket, &QObject::destroyed, this, &lmcTcpNetwork::socket_destroyed);
}

void lmcTcpNetwork::failHandshake(QTcpSocket* socket) {
  //	Defensive: a legitimate socket may already be handed off or reaped.
  if(pendingHandshake_.find(socket) == pendingHandshake_.end())
    return;
  takeHandshake(socket);
  socket->abort();
  socket->deleteLater();
}

void lmcTcpNetwork::msgStream_connectionLost(QString* lpszUserId) {
  if(stoppingForExit)
    return;
  emit connectionLost(lpszUserId);
  //	Messaging dropped the user above: release the dead stream at once.
  dropConnection(lpszUserId);
}

void lmcTcpNetwork::update(FileMode mode, FileOp op, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData) {
  XmlMessage xmlMessage;
  xmlMessage.addHeader(XN_FROM, *lpszUserId);
  xmlMessage.addHeader(XN_TO, localId);
  xmlMessage.addData(XN_MODE, FileModeNames[mode]);
  xmlMessage.addData(XN_FILETYPE, FileTypeNames[type]);
  xmlMessage.addData(XN_FILEOP, FileOpNames[op]);
  xmlMessage.addData(XN_FILEID, *lpszId);

  switch(op) {
  case FO_Complete:
  case FO_Error:
    xmlMessage.addData(XN_FILEPATH, *lpszData);
    if(mode == FM_Send)
      removeSender(static_cast<FileSender*>(sender()));
    else
      removeReceiver(static_cast<FileReceiver*>(sender()));
    break;
  case FO_Progress:
    xmlMessage.addData(XN_FILESIZE, *lpszData);
    break;
  default:
    break;
  }

  QString szMessage = xmlMessage.toString();
  emit progressReceived(lpszUserId, &szMessage);
}

void lmcTcpNetwork::receiveMessage(QString* lpszUserId, QString* lpszAddress, QByteArray& datagram) {
  DatagramHeader* pHeader = NULL;
  if(!Datagram::getHeader(datagram, &pHeader))
    return;

  pHeader->userId = *lpszUserId;
  pHeader->address = *lpszAddress;
  QByteArray cipherData = Datagram::getData(datagram);
  QByteArray clearData;
  QString szMessage;

  qCDebug(lmcNetTcp(), "%s",
          qPrintable("TCP stream type " + QString::number(pHeader->type) +
                     " received from user " + *lpszUserId + " at " + *lpszAddress));

  switch(pHeader->type) {
  case DT_PublicKey:
    //	send a session key back
    sendSessionKey(lpszUserId, cipherData);
    break;
  case DT_Handshake:
    // decrypt aes key and iv with private key
    crypto->retreiveAES(&pHeader->userId, cipherData);
    emit newConnection(&pHeader->userId, &pHeader->address);
    break;
  case DT_Message:
    // decrypt message with aes
    clearData = crypto->decrypt(&pHeader->userId, cipherData);
    if(clearData.isEmpty()) {
      qCWarning(lmcNetTcp(), "Message could not be retrieved");
      break;
    }
    szMessage = QString::fromUtf8(clearData.data(), clearData.length());
    emit messageReceived(pHeader, &szMessage);
    break;
  default:
    break;
  }
}

void lmcTcpNetwork::addFileSocket(QString* lpszId, QString* lpszUserId, QTcpSocket* pSocket) {
  FileReceiver* receiver = getReceiver(*lpszId, *lpszUserId);
  if(receiver) {
    receiver->init(pSocket);
    return;
  }
  //	Stale request: take ownership, do not leak.
  pSocket->abort();
  pSocket->deleteLater();
}

void lmcTcpNetwork::addMsgSocket(QString* lpszUserId, QTcpSocket* pSocket) {
  qCInfo(lmcNetTcp(), "%s", qPrintable("Accepted connection from user " + *lpszUserId));
  //	Simultaneous dial: smaller Id keeps its outgoing, larger takes incoming.
  if(lpszUserId->compare(localId) != 0) {
    MsgStream* existing = messageMap.value(*lpszUserId, NULL);
    if(existing && (existing->isConnected() || existing->isConnecting())) {
      if(localId.compare(*lpszUserId) < 0) {
        qCInfo(lmcNetTcp(), "%s", qPrintable("Keeping outgoing connection to user " + *lpszUserId));
        pSocket->abort();
        pSocket->deleteLater();
        return;
      }
    }
  }
  QString address = pSocket->peerAddress().toString();
  dropIncoming(lpszUserId);
  MsgStream* msgStream = new MsgStream(localId, *lpszUserId, address, tcpPort);
  connect(msgStream, &MsgStream::connectionLost, this, &lmcTcpNetwork::msgStream_connectionLost);
  connect(msgStream, &MsgStream::messageReceived, this, &lmcTcpNetwork::receiveMessage);
  messageMap.insert(*lpszUserId, msgStream);
  msgStream->init(pSocket);

  sendPublicKey(lpszUserId);
}

//	Disconnect first so the stale stream can not kill the replacement.
void lmcTcpNetwork::dropConnection(QString* lpszUserId) {
  if(lpszUserId->compare(localId) == 0) {
    if(locMsgStream) {
      disconnect(locMsgStream, nullptr, this, nullptr);
      locMsgStream->stop();
      locMsgStream->deleteLater();
      locMsgStream = NULL;
    }
    //	Loopback incoming lives in the map too: fall through, not return.
  }
  MsgStream* oldStream = messageMap.take(*lpszUserId);
  //	A fresh socket must not inherit canSendTo() from the dead one.
  if(crypto)
    crypto->removeSession(lpszUserId);
  if(oldStream) {
    qCInfo(lmcNetTcp(), "%s", qPrintable("Dropping previous connection to user " + *lpszUserId));
    disconnect(oldStream, nullptr, this, nullptr);
    oldStream->stop();
    oldStream->deleteLater();
  }
}

//	Loopback incoming lives in the map, the outgoing in locMsgStream:
//	keep the session while the outgoing is alive.
void lmcTcpNetwork::dropIncoming(QString* lpszUserId) {
  MsgStream* oldStream = messageMap.take(*lpszUserId);
  bool outgoingDead = lpszUserId->compare(localId) != 0 || locMsgStream == NULL ||
                      (!locMsgStream->isConnected() && !locMsgStream->isConnecting());
  if(crypto && outgoingDead)
    crypto->removeSession(lpszUserId);
  if(oldStream) {
    qCInfo(lmcNetTcp(), "%s", qPrintable("Dropping previous incoming connection from user " + *lpszUserId));
    disconnect(oldStream, nullptr, this, nullptr);
    oldStream->stop();
    oldStream->deleteLater();
  }
}

//	Once a new incoming connection is established, the server sends a public key to client
void lmcTcpNetwork::sendPublicKey(QString* lpszUserId) {
  qCInfo(lmcNetTcp(), "%s", qPrintable("Sending public key to user " + *lpszUserId));
  MsgStream* msgStream = messageMap.value(*lpszUserId);
  if(msgStream) {
    QByteArray publicKey = crypto->publicKey;
    QString sh = DatagramTypeNames[DT_PublicKey];
    Datagram::addHeader(DT_PublicKey, publicKey);
    msgStream->sendMessage(publicKey);
  }
}

//	Once the public key from server is received, the client sends a session key which is
//	encrypted with the public key of the server
void lmcTcpNetwork::sendSessionKey(QString* lpszUserId, QByteArray& publicKey) {
  MsgStream* msgStream;

  if(lpszUserId->compare(localId) == 0)
    msgStream = locMsgStream;
  else
    msgStream = messageMap.value(*lpszUserId);

  if(msgStream) {
    qCInfo(lmcNetTcp(), "%s", qPrintable("Sending session key to user " + *lpszUserId));
    QByteArray sessionKey = crypto->generateAES(lpszUserId, publicKey);
    Datagram::addHeader(DT_Handshake, sessionKey);
    msgStream->sendMessage(sessionKey);
  }
}

FileSender* lmcTcpNetwork::getSender(QString id, QString userId) {
  for(int index = 0; index < sendList.count(); index++)
    if(sendList[index]->id.compare(id) == 0 && sendList[index]->peerId.compare(userId) == 0)
      return sendList[index];

  return NULL;
}

bool lmcTcpNetwork::hasFileSender(QString* lpszFileId, QString* lpszUserId) {
  return getSender(*lpszFileId, *lpszUserId) != NULL;
}

FileReceiver* lmcTcpNetwork::getReceiver(QString id, QString userId) {
  for(int index = 0; index < receiveList.count(); index++)
    if(receiveList[index]->id.compare(id) == 0 && receiveList[index]->peerId.compare(userId) == 0)
      return receiveList[index];

  return NULL;
}

void lmcTcpNetwork::removeSender(FileSender* pSender) {
  int index = sendList.indexOf(pSender);
  if(index < 0) {
    qCWarning(lmcNetTcp(), "Removing unknown file sender %s", qPrintable(pSender->id));
    return;
  }
  FileSender* sender = sendList.takeAt(index);
  sender->deleteLater(); // deleting later is generally safer
}

void lmcTcpNetwork::removeReceiver(FileReceiver* pReceiver) {
  int index = receiveList.indexOf(pReceiver);
  if(index < 0) {
    qCWarning(lmcNetTcp(), "Removing unknown file receiver %s", qPrintable(pReceiver->id));
    return;
  }
  FileReceiver* receiver = receiveList.takeAt(index);
  receiver->deleteLater(); // deleting later is generally safer
}
