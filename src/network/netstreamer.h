// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QAbstractSocket>
#include <QIODevice>
#include "core/definitions.h"

class QTcpSocket;
class QTimer;
class QFile;
class QBuffer;

/****************************************************************************
** Class: FileSender
** Description: Handles sending files.
****************************************************************************/
class FileSender : public QObject {
  Q_OBJECT

public:
  FileSender(void);
  FileSender(QString szId, QString szLocalId, QString szPeerId, QString szFilePath, QString szFileName, qint64 nFileSize,
             QString szAddress, int nPort, FileType nType);
  // Memory source: filePath carries the bare fileName, not a disk path.
  FileSender(QString szId, QString szLocalId, QString szPeerId, QString szFileName, QByteArray data,
             QString szAddress, int nPort, FileType nType);
  ~FileSender(void);

  void init(void);
  void stop(void);

  QString id;
  QString peerId;
  FileType type = FT_Normal;

signals:
  void progressUpdated(FileMode mode, FileOp fileOp, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData);

private slots:
  void connected(void);
  void disconnected(void);
  void readyRead(void);
  void bytesWritten(qint64 bytes);
  void timer_timeout(void);
  void socketError(QAbstractSocket::SocketError error);

private:
  void sendFile(void);

  QString localId;
  QString filePath;
  QString fileName;
  qint64 fileSize = 0;
  QString address;
  int port = 0;
  QTcpSocket* socket = nullptr;
  QIODevice* device = nullptr;
  QFile* fileDevice = nullptr;
  QBuffer* memDevice = nullptr;
  QByteArray memoryData;
  bool isMemory = false;
  QByteArray buffer;
  bool active = false;
  bool finishing = false;
  qint64 milestone = 0;
  qint64 mile = 0;
  QTimer* timer = nullptr;
};

/****************************************************************************
** Class: FileReceiver
** Description: Handles receiving files.
****************************************************************************/
class FileReceiver : public QObject {
  Q_OBJECT

public:
  FileReceiver(void);
  FileReceiver(QString szId, QString szPeerId, QString szFilePath, QString szFileName, qint64 nFileSize,
               QString szAddress, int nPort, FileType nType);
  ~FileReceiver(void);

  void init(QTcpSocket* socket);
  void stop(void);

  QString id;
  QString peerId;
  FileType type = FT_Normal;

signals:
  void progressUpdated(FileMode mode, FileOp fileOp, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData);

private slots:
  void disconnected(void);
  void readyRead(void);
  void timer_timeout(void);

private:
  void receiveFile(void);

  QString filePath;
  QString fileName;
  qint64 fileSize = 0;
  QString address;
  int port = 0;
  qint64 sentBytes = 0;
  QTcpSocket* socket = nullptr;
  QFile* file = nullptr;
  QByteArray buffer;
  bool active = false;
  qint64 milestone = 0;
  qint64 mile = 0;
  QTimer* timer = nullptr;
  int numTimeOuts = 0;
  qint64 lastPosition = 0;
};

/****************************************************************************
** Class: MsgStream
** Description: Handles transmission and reception of TCP streaming messages.
****************************************************************************/
class MsgStream : public QObject {
  Q_OBJECT

public:
  MsgStream(void);
  MsgStream(QString szLocalId, QString szPeerId, QString szPeerAddress, int nPort);
  ~MsgStream(void);

  void init(void);
  void init(QTcpSocket* socket);
  void stop(void);
  void sendMessage(QByteArray& data);
  bool isConnected(void) const;
  bool isConnecting(void) const;

signals:
  void connectionLost(QString* lpszUserId);
  void messageReceived(QString* lpszUserId, QString* lpszAddress, QByteArray& data);

private slots:
  void connected(void);
  void disconnected(void);
  void socketError(QAbstractSocket::SocketError);
  void readyRead(void);
  void bytesWritten(qint64 bytes);

private:
  QTcpSocket* socket;
  int port;
  QString localId;
  QString peerId;
  QString peerAddress;
  QByteArray outData;
  QByteArray inData;
  quint32 outDataLen;
  quint32 inDataLen;
  bool reading;
};
