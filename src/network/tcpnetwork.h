// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QHostAddress>
#include "core/definitions.h"

class QTcpSocket;
class QTcpServer;
class QTimer;
class FileSender;
class FileReceiver;
class MsgStream;
class lmcCrypto;
struct DatagramHeader;

class lmcTcpNetwork : public QObject {
  Q_OBJECT

public:
  //	Handshake reassembly: sender writes once and waits, TCP may still
  //	split it, and the wire has no length prefix, so parse on quiet.
  struct PendingHandshake {
    QByteArray buf;
    QTimer* quiet = nullptr;
    QTimer* deadline = nullptr;
  };

  lmcTcpNetwork(void);
  ~lmcTcpNetwork(void);

  void init(int nPort);
  void start(void);
  void suspend(void);
  void stop(void);
  void setLocalId(QString* lpszLocalId);
  void setCrypto(lmcCrypto* pCrypto);
  void addConnection(QString* lpszUserId, QString* lpszAddress, int nPort = 0);
  void dropConnection(QString* lpszUserId);
  void sendMessage(QString* lpszReceiverId, QString* lpszData);
  bool canSendTo(QString* lpszUserId);
  bool hasConnectedStream(QString* lpszUserId);
  bool hasConnectingStream(QString* lpszUserId);
  bool hasFileSender(QString* lpszFileId, QString* lpszUserId);
  void initSendFile(QString* lpszReceiverId, QString* lpszAddress, QString* lpszData, int nPort = 0);
  void initSendMemoryFile(QString* lpszReceiverId, QString* lpszAddress, QString* lpszFileId, QString* lpszFileName,
                          QByteArray fileData, FileType nType, int nPort = 0);
  void initReceiveFile(QString* lpszSenderId, QString* lpszAddress, QString* lpszData);
  void fileOperation(FileMode mode, QString* lpszUserId, QString* lpszData);
  void settingsChanged(void);
  void setIPAddress(const QString& szAddress);
  int serverPort(void) const;

signals:
  void newConnection(QString* lpszUserId, QString* lpszAddress);
  void connectionLost(QString* lpszUserId);
  void messageReceived(DatagramHeader* pHeader, QString* lpszData);
  void progressReceived(QString* lpszUserId, QString* lpszData);

private slots:
  void server_newConnection(void);
  void socket_readyRead(void);
  void handshake_quietTimeout(void);
  void handshake_deadlineTimeout(void);
  void socket_destroyed(QObject* socket);
  void handshake_peerGone(void);
  void msgStream_connectionLost(QString* lpszUserId);
  void update(FileMode mode, FileOp op, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData);
  void receiveMessage(QString* lpszUserId, QString* lpszAddress, QByteArray& data);

private:
  void armSender(FileSender* sender);
  void addFileSocket(QString* lpszId, QString* lpszUserId, QTcpSocket* pSocket);
  void addMsgSocket(QString* lpszUserId, QTcpSocket* pSocket);
  void dropIncoming(QString* lpszUserId);
  void sendPublicKey(QString* lpszUserId);
  void sendSessionKey(QString* lpszUserId, QByteArray& publicKey);
  FileSender* getSender(QString id, QString userId);
  FileReceiver* getReceiver(QString id, QString userId);
  void removeSender(FileSender* pSender);
  void removeReceiver(FileReceiver* pReceiver);
  QMap<QTcpSocket*, PendingHandshake>::iterator findPending(QTimer* timer);
  void takeHandshake(QTcpSocket* socket);
  void failHandshake(QTcpSocket* socket);

  QTcpServer* server;
  QList<FileSender*> sendList;
  QList<FileReceiver*> receiveList;
  QMap<QString, MsgStream*> messageMap;
  QMap<QTcpSocket*, PendingHandshake> pendingHandshake_;
  MsgStream* locMsgStream;
  bool isRunning;
  bool stoppingForExit; // terminal, no restart after stop()
  int tcpPort;
  QString localId;
  lmcCrypto* crypto;
  QHostAddress ipAddress;
};
