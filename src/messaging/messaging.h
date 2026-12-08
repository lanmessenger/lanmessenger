// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QDateTime>
#include <QElapsedTimer>
#include <QMap>
#include <QList>
#include "core/shared.h"
#include "xmlmessage.h"

class lmcNetwork;
class lmcSettings;
class QTimer;

//	Cap on epoch-driven drop rate per peer.
inline constexpr int kEpochDropGuardMs = 2000;

//	Low bits of a message id: the in-session sequence. Upper bits carry
//	the launch epoch, so ids never repeat across restarts (peers dedup
//	by (id, user) forever). 20 bits ≈ 1M ids per launch, far beyond any
//	session, and (wallSecs << 20) stays far below qint64 for centuries.
inline constexpr int kMsgIdSeqBits = 20;

//	Future-epoch tolerance, inbound and ours.
inline constexpr qint64 kEpochFutureToleranceSecs = 120;

//  Per-peer bound only, no aggregate cap: up to 4 x 64MB pinned per peer.
inline constexpr int kMaxPendingMemoryFilesPerPeer = 4;
inline constexpr qint64 kMaxMemoryFileBytes = 64LL * 1024 * 1024;


struct PendingMsg {
  qint64 msgId;
  bool active;
  QDateTime timeStamp;
  MessageType type;
  QString userId;
  XmlMessage xmlMessage;
  int retry;

  PendingMsg(void) {}
  PendingMsg(qint64 nMsgId, bool bActive, QDateTime timeStamp, MessageType mtType, QString szUserId, XmlMessage xmlMessage, int nRetry) {
    this->msgId = nMsgId;
    this->active = bActive;
    this->timeStamp = timeStamp;
    this->type = mtType;
    this->userId = szUserId;
    this->xmlMessage = xmlMessage;
    this->retry = nRetry;
  }
};

struct ReceivedMsg {
  qint64 msgId;
  QString userId;

  ReceivedMsg(void) {}
  ReceivedMsg(qint64 nMsgId, QString szUserId) {
    this->msgId = nMsgId;
    this->userId = szUserId;
  }

  bool operator==(const ReceivedMsg& v) const {
    return ((this->msgId == v.msgId) && (this->userId.compare(v.userId) == 0));
  }
};

struct Transfer {
  QString id;
  QString userId;
  QString path;
  QString name;
  qint64 size;
  qint64 pos;
  FileMode mode;
  FileOp op;
  FileType type;
};

struct TransFile : public Transfer {
  QString folderId;
  QString relPath;
  QByteArray memoryData;
  bool hasMemory = false;

  bool isMemory() const {
    return hasMemory;
  }

  TransFile(void) {}
  TransFile(QString szId, QString szFolderId, QString szUserId, QString szPath, QString szName,
            qint64 nSize, FileMode mode, FileOp op, FileType type) {
    this->id = szId;
    this->folderId = szFolderId;
    this->userId = szUserId;
    this->path = szPath;
    this->name = szName;
    this->size = nSize;
    this->pos = 0;
    this->mode = mode;
    this->op = op;
    this->type = type;
    this->relPath = QString();
  }
};

struct TransFolder : public Transfer {
  QStringList fileList;
  QString currentFile;
  int fileIndex;
  int fileCount;
  qint64 filePos;
  QDateTime lastUpdated;

  TransFolder(void) {}
  TransFolder(QString szId, QString szUserId, QString szPath, QString szName,
              qint64 nSize, FileMode mode, FileOp op, FileType type, int nFileCount) {
    this->id = szId;
    this->userId = szUserId;
    this->path = szPath;
    this->name = szName;
    this->size = nSize;
    this->pos = 0;
    this->mode = mode;
    this->op = op;
    this->type = type;
    this->fileList.clear();
    this->currentFile = QString();
    this->fileIndex = 0;
    this->fileCount = nFileCount;
    this->filePos = 0;
  }
};

class lmcMessaging : public QObject {
  Q_OBJECT

public:
  lmcMessaging(void);
  ~lmcMessaging(void);

  void init(XmlMessage* pInitParams);
  void start(void);
  void update(void);
  void stop(void);
  bool isConnected(void);
  bool canReceive(void);
  void setLoopback(bool on);
  bool isLoopback(void);
  User* getUser(QString* lpszUserId);
  bool isPeerReady(QString* lpszUserId);
  void sendBroadcast(MessageType type, XmlMessage* pMessage);
  void sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void sendFileData(QString userId, const QString& fileName, const QByteArray& data);
  static bool matchFileTransfer(const TransFile& entry, FileMode mode, const QString& userId,
                                const QString& fileId);
  static bool findMemoryFileData(const QList<TransFile>& files, const QString& fileId,
                                 const QString& userId, QByteArray* outData);
  static int countMemoryTransfers(const QList<TransFile>& files, const QString& userId);
  void sendWebMessage(MessageType type, XmlMessage* pMessage);
  void settingsChanged(void);
  void updateGroup(GroupOp op, QVariant value1, QVariant value2);
  void updateGroupMap(QString oldGroup, QString newGroup);
  void saveGroups(void);
  int userCount(void);

  User* localUser;
  QList<User> userList;
  QList<Group> groupList;

signals:
  void messageReceived(MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void connectionStateChanged(void);

private slots:
  void receiveBroadcast(DatagramHeader* pHeader, QString* lpszData);
  void receiveMessage(DatagramHeader* pHeader, QString* lpszData);
  void receiveWebMessage(QString* lpszData);
  void newConnection(QString* lpszUserId, QString* lpszAddress);
  void connectionLost(QString* lpszUserId);
  void receiveProgress(QString* lpszUserId, QString* lpszData);
  void network_connectionStateChanged(void);
  void timer_timeout(void);

private:
  QString createUserId(QString* lpszAddress, QString* lpszUserName);
  QString getUserName(void);
  void loadGroups(void);
  void getUserInfo(XmlMessage* pMessage);
  void sendUserData(MessageType type, QueryOp op, QString* lpszUserId, QString* lpszAddress);
  void prepareBroadcast(MessageType type, XmlMessage* pMessage);
  void prepareMessage(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage);
  void prepareFile(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage);
  void prepareFolder(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage);
  void processBroadcast(MessageHeader* pHeader, XmlMessage* pMessage);
  void processMessage(MessageHeader* pHeader, XmlMessage* pMessage);
  void processFile(MessageHeader* pHeader, XmlMessage* pMessage);
  void processFolder(MessageHeader* pHeader, XmlMessage* pMessage);
  void processWebMessage(MessageHeader* pHeader, XmlMessage* pMessage);
  bool addUser(QString szUserId, QString szVersion, QString szAddress, QString szName, QString szStatus, QString szAvatar, QString szNote, QString szCaps);
  void updateUser(MessageType type, QString szUserId, QString szUserData);
  void removeUser(QString szUserId, bool keepEpoch = false);
  bool addReceivedMsg(qint64 msgId, QString userId);
  void addPendingMsg(qint64 msgId, MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void removePendingMsg(qint64);
  void removeAllPendingMsg(QString* lpszUserId);
  void checkPendingMsg(void);
  void resendMessage(MessageType type, qint64 msgId, QString* lpszUserId, XmlMessage* pMessage);
  bool addFileTransfer(FileMode fileMode, QString* lpszUserId, XmlMessage* pMessage);
  bool updateFileTransfer(FileMode fileMode, FileOp fileOp, QString* lpszUserId, XmlMessage* pMessage);
  void emitMemoryFailed(QString* userId, const QString& name, qint64 size = -1);
  QString getFreeFileName(QString fileName);
  bool addFolderTransfer(FileMode folderMode, QString* lpszUserId, XmlMessage* pMessage);
  bool updateFolderTransfer(FileMode folderMode, FileOp folderOp, QString* lpszUserId, XmlMessage* pMessage);
  QString getFreeFolderName(QString folderName);
  QString getFolderPath(QString folderId, QString userId, FileMode mode);

  lmcNetwork* pNetwork;
  lmcSettings* pSettings;
  QTimer* pTimer;
  qint64 msgId;
  QList<ReceivedMsg> receivedList;
  QList<PendingMsg> pendingList;
  QList<TransFile> fileList;
  QList<TransFolder> folderList;
  int nTimeout;
  int nMaxRetry;
  bool loopback;
  QMap<QString, QString> userGroupMap;
  QMap<QString, int> lastTcpPort;
  QMap<QString, QString> lastAddress;
  QMap<QString, qint64> lastEpoch;
  //	Last Announce epoch per ID, Depart staleness only.
  QMap<QString, qint64> lastDepartGuard;
  qint64 localEpoch;
  QMap<QString, qint64> lastEpochDrop;
  QElapsedTimer monoClock;
};
