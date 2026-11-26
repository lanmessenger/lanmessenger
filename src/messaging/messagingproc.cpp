// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/lmccategories.h"
#include "core/stdlocation.h"
#include "core/settings.h"
#include "messaging.h"
#include "message.h"
#include "network/network.h"
#include <QDir>
#include <QHostAddress>

//	UDP source vs self-reported address: unfold mapped v4, zones must match.
//	Both sides are QHostAddress::toString() output, so zone spelling matches.
static QHostAddress normAddr(QHostAddress h) {
  bool ok = false;
  quint32 v4 = h.toIPv4Address(&ok);
  if(ok)
    h = QHostAddress(v4);
  return h;
}

static bool sameAddress(const QString& a, const QString& b) {
  if(a.compare(b) == 0)
    return true;
  QHostAddress ha(a), hb(b);
  if(!ha.isNull() && !hb.isNull()) {
    //	QHostAddress equality may ignore the zone: link-local fe80::1%eth0
    //	and fe80::1%eth1 are different interfaces, compare zones too.
    return normAddr(ha) == normAddr(hb) && ha.scopeId() == hb.scopeId();
  }
  return false;
}

//	A broadcast is to be sent
void lmcMessaging::sendBroadcast(MessageType type, XmlMessage* pMessage) {
  prepareBroadcast(type, pMessage);
}

//	A message is to be sent
void lmcMessaging::sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  QString data = QString();
  XmlMessage message;

  switch(type) {
  case MT_Group:
    data = pMessage->data(XN_GROUP);
    updateUser(type, *lpszUserId, data);
    break;
  case MT_Status:
  case MT_UserName:
  case MT_Note:
  case MT_PublicMessage:
    for(int index = 0; index < userList.count(); index++)
      prepareMessage(type, msgId, false, &userList[index].id, pMessage);
    msgId++;
    break;
  case MT_GroupMessage:
    if(lpszUserId)
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
    else {
      for(int index = 0; index < userList.count(); index++)
        prepareMessage(type, msgId, false, &userList[index].id, pMessage);
    }
    msgId++;
    break;
  case MT_Avatar:
    //	if user id is specified send to that user alone, else send to all
    if(lpszUserId) {
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
    } else {
      message = pMessage->clone();
      emit messageReceived(MT_Avatar, &localUser->id, &message);
      for(int index = 0; index < userList.count(); index++) {
        message = pMessage->clone();
        prepareMessage(type, msgId, false, &userList[index].id, &message);
      }
    }
    msgId++;
    break;
  case MT_Version:
    sendWebMessage(type, pMessage);
    break;
  default:
    prepareMessage(type, msgId, false, lpszUserId, pMessage);
    msgId++;
    break;
  }
}

void lmcMessaging::sendWebMessage(MessageType type, XmlMessage* pMessage) {
  Q_UNUSED(pMessage);

  QString szUrl;

  qCDebug(lmcMsg(), "Sending web message type %d", type);

  switch(type) {
  case MT_Version:
    szUrl = QString(IDA_DOMAIN "/version");
    pNetwork->sendWebMessage(&szUrl, NULL);
    break;
  default:
    break;
  }
}

//	A broadcast has been received
void lmcMessaging::receiveBroadcast(DatagramHeader* pHeader, QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Broadcast header parse failed");
    return;
  }
  pMsgHeader->address = pHeader->address;
  processBroadcast(pMsgHeader, pMessage);
}

//	A message has been received
void lmcMessaging::receiveMessage(DatagramHeader* pHeader, QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Message header parse failed");
    return;
  }
  pMsgHeader->address = pHeader->address;
  processMessage(pMsgHeader, pMessage);
}

//	A web message has been received
void lmcMessaging::receiveWebMessage(QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Web message header parse failed");
    return;
  }

  processWebMessage(pMsgHeader, pMessage);
}

//	Handshake procedure has been completed
void lmcMessaging::newConnection(QString* lpszUserId, QString* lpszAddress) {
  qCInfo(lmcMsg(), "Connection completed with user %s at %s", qPrintable(*lpszUserId),
         qPrintable(*lpszAddress));
  sendUserData(MT_UserData, QO_Get, lpszUserId, lpszAddress);
}

void lmcMessaging::connectionLost(QString* lpszUserId) {
  qCInfo(lmcMsg(), "Connection to user %s lost", qPrintable(*lpszUserId));
  removeUser(*lpszUserId, !isConnected());
}

void lmcMessaging::sendUserData(MessageType type, QueryOp op, QString* lpszUserId, QString* lpszAddress) {
  qCInfo(lmcMsg(), "Sending local user details to user %s at %s", qPrintable(*lpszUserId),
         qPrintable(*lpszAddress));
  XmlMessage xmlMessage;
  xmlMessage.addData(XN_USERID, localUser->id);
  xmlMessage.addData(XN_NAME, localUser->name);
  xmlMessage.addData(XN_ADDRESS, localUser->address);
  xmlMessage.addData(XN_VERSION, localUser->version);
  xmlMessage.addData(XN_STATUS, localUser->status);
  xmlMessage.addData(XN_NOTE, localUser->note);
  xmlMessage.addData(XN_USERCAPS, QString::number(localUser->caps));
  xmlMessage.addData(XN_QUERYOP, QueryOpNames[op]);
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, lpszUserId, &xmlMessage);
  pNetwork->sendMessage(lpszUserId, lpszAddress, &szMessage);
}

void lmcMessaging::prepareBroadcast(MessageType type, XmlMessage* pMessage) {
  if(!isConnected()) {
    qCWarning(lmcMsg(), "Not connected. Broadcast not sent");
    return;
  }
  if(localUser->id.isEmpty()) {
    qCWarning(lmcMsg(), "Local user not initialized. Broadcast not sent");
    return;
  }

  qCDebug(lmcMsg(), "Sending broadcast type %d", type);
  XmlMessage message;
  if(pMessage)
    message = pMessage->clone();
  if(type == MT_Announce) {
    int tcpPort = pNetwork->tcpServerPort();
    if(tcpPort > 0)
      message.addData(XN_TCPPORT, QString::number(tcpPort));
  }
  //	Generation marker on both session ends: a delayed Depart must not
  //	kill the fresh handshake. Old peers ignore the unknown field.
  if((type == MT_Announce || type == MT_Depart) && localEpoch > 0)
    message.addData(XN_EPOCH, QString::number(localEpoch));
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, NULL, &message);
  pNetwork->sendBroadcast(&szMessage);
  qCDebug(lmcMsg(), "Broadcast sending done");
}

//	This method converts a Message from ui layer to a Datagram that can be passed to network layer
void lmcMessaging::prepareMessage(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage) {
  if(!isConnected()) {
    qCWarning(lmcMsg(), "Not connected. Message not sent");
    return;
  }
  if(localUser->id.isEmpty()) {
    qCWarning(lmcMsg(), "Local user not initialized. Message not sent");
    return;
  }

  User* receiver = getUser(lpszUserId);

  switch(type) {
  case MT_Status:
    pMessage->addData(XN_STATUS, localUser->status);
    break;
  case MT_UserName:
    pMessage->addData(XN_NAME, localUser->name);
    break;
  case MT_Note:
    pMessage->addData(XN_NOTE, localUser->note);
    break;
  case MT_Ping:
    //	add message to pending list
    if(!retry)
      addPendingMsg(msgId, MT_Ping, lpszUserId, pMessage);
    break;
  case MT_Message:
    if(!receiver) {
      emit messageReceived(MT_Failed, lpszUserId, pMessage);
      break;
    }
    //	add message to pending list
    if(!retry)
      addPendingMsg(msgId, MT_Message, lpszUserId, pMessage);
    break;
  case MT_GroupMessage:
    break;
  case MT_PublicMessage:
    break;
  case MT_Broadcast:
    break;
  case MT_Acknowledge:
    break;
  case MT_Query:
    //	if its a 'get' query add message to pending list
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get] && !retry)
      addPendingMsg(msgId, MT_Query, lpszUserId, pMessage);
    else if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Result])
      getUserInfo(pMessage);
    break;
  case MT_ChatState:
    break;
  case MT_File:
  case MT_Avatar:
    prepareFile(type, msgId, retry, lpszUserId, pMessage);
    break;
  case MT_Folder:
    prepareFolder(type, msgId, retry, lpszUserId, pMessage);
    break;
  default:
    break;
  }

  if(!receiver) {
    qCWarning(lmcMsg(), "Recipient %s not found. Message not sent", qPrintable(*lpszUserId));
    return;
  }

  qCDebug(lmcMsg(), "Sending message type %d to user %s at %s", type, qPrintable(receiver->id),
          qPrintable(receiver->address));
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, lpszUserId, pMessage);
  pNetwork->sendMessage(&receiver->id, &receiver->address, &szMessage);
  qCDebug(lmcMsg(), "Message sending done");
}

//	This method converts a Datagram from network layer to a Message that can be passed to ui layer
void lmcMessaging::processBroadcast(MessageHeader* pHeader, XmlMessage* pMessage) {
  //	do not process broadcasts from local user unless loopback is specified in command line
  if(!loopback && pHeader->userId.compare(localUser->id) == 0)
    return;

  qCDebug(lmcMsg(), "Processing broadcast type %d from user %s", pHeader->type,
          qPrintable(pHeader->userId));

  switch(pHeader->type) {
  case MT_Announce: {
    //	Old peers send no port (data() is null -> toInt() == 0) and we
    //	fall back to the local port, i.e. the previous behavior.
    int tcpPort = pMessage ? pMessage->data(XN_TCPPORT).toInt() : 0;
    //	Range-check the wire value: garbage must neither dial nowhere nor
    //	raise portChanged, fall back to legacy as if absent.
    bool portOk = (tcpPort == 0 || (tcpPort >= 1 && tcpPort <= 65535));
    if(!portOk) {
      qCDebug(lmcMsg(), "Ignoring out-of-range TCP port %d from user %s",
              tcpPort, qPrintable(pHeader->userId));
      tcpPort = 0;
    }
    //	Zero = old peer with no port field, dial falls back to the legacy
    //	port: track that as the effective endpoint.
    int effectivePort = tcpPort > 0 ? tcpPort : IDS_TCPPORT_LEGACY_VAL;
    //	Absent = old peer: Id tie-break as before. Present and greater than
    //	stored = this peer restarted: it wins at once. Far-future values
    //	are dropped (spoof hardening): they neither win nor poison lastEpoch.
    qint64 peerEpoch = pMessage ? pMessage->data(XN_EPOCH).toLongLong() : 0;
    qint64 nowWall = QDateTime::currentSecsSinceEpoch();
    bool epochOk = (peerEpoch > 0 && peerEpoch <= nowWall + kEpochFutureToleranceSecs);
    if(peerEpoch > 0 && !epochOk)
      qCDebug(lmcMsg(), "Ignoring far-future epoch %lld from user %s (wall %lld)",
              peerEpoch, qPrintable(pHeader->userId), nowWall);
    //	High-water mark for Depart staleness; reorder-safe by max.
    if(epochOk) {
      qint64 guard = lastDepartGuard.value(pHeader->userId, -1);
      if(peerEpoch > guard)
        lastDepartGuard.insert(pHeader->userId, peerEpoch);
    }
    User* knownUser = getUser(&pHeader->userId);
    if(!knownUser) {
      //	Stale session: a newer epoch from this ID is already known.
      qint64 staleGuard = lastDepartGuard.value(pHeader->userId, -1);
      if(epochOk && peerEpoch < staleGuard) {
        qCDebug(lmcMsg(), "Ignoring stale Announce (epoch %lld, seen %lld) from user %s",
                peerEpoch, staleGuard, qPrintable(pHeader->userId));
        break;
      }
      //	Leave a connecting handshake alone: redial only on endpoint
      //	change or when nothing is alive.
      int lastPort = lastTcpPort.value(pHeader->userId, -1);
      bool portChanged = (portOk && lastPort != -1 && lastPort != effectivePort);
      QString lastAddr = lastAddress.value(pHeader->userId, QString());
      bool addrChanged = !lastAddr.isEmpty() && !sameAddress(lastAddr, pHeader->address);
      bool needDial = addrChanged || portChanged || (!pNetwork->hasConnectedStream(&pHeader->userId) && !pNetwork->hasConnectingStream(&pHeader->userId));
      //	Repeats carry the same endpoint and epoch, so store only on dial.
      if(needDial) {
        if(portOk)
          lastTcpPort.insert(pHeader->userId, effectivePort);
        lastAddress.insert(pHeader->userId, pHeader->address);
        if(epochOk)
          lastEpoch.insert(pHeader->userId, peerEpoch);
        pNetwork->addConnection(&pHeader->userId, &pHeader->address, tcpPort);
      }
    } else {
      //	Refresh a possibly moved endpoint, else the next dial reuses it.
      bool addrChanged = !sameAddress(knownUser->address, pHeader->address);
      if(addrChanged)
        knownUser->address = pHeader->address;
      int lastPort = lastTcpPort.value(pHeader->userId, -1);
      bool portChanged = (portOk && lastPort != -1 && lastPort != effectivePort);
      if(portOk)
        lastTcpPort.insert(pHeader->userId, effectivePort);
      lastAddress.insert(pHeader->userId, pHeader->address);
      qint64 oldEpoch = lastEpoch.value(pHeader->userId, -1);
      //	First observation only stores: the incoming is already fresh.
      bool epochNew = (epochOk && oldEpoch != -1 && peerEpoch > oldEpoch);
      bool suppressed = false;
      //	Drop the half-open at once so the fresh incoming survives the
      //	Id tie-break, then redial. Floor is epoch-only; an endpoint
      //	move migrates at once.
      if(epochNew) {
        qint64 nowMs = monoClock.isValid() ? monoClock.elapsed() : 0;
        qint64 lastDrop = lastEpochDrop.value(pHeader->userId, -1);
        bool flood = (lastDrop >= 0 && nowMs - lastDrop < kEpochDropGuardMs);
        if(!pNetwork->hasConnectingStream(&pHeader->userId) && !flood) {
          QString dropId = pHeader->userId;
          pNetwork->dropConnection(&dropId);
          lastEpochDrop.insert(pHeader->userId, nowMs);
        } else {
          epochNew = false;
          suppressed = true;
        }
      }
      //	Store only forward, and only when not suppressed: a repeat of the
      //	same epoch must retry the drop.
      if(epochOk && (oldEpoch == -1 || peerEpoch > oldEpoch) && !suppressed)
        lastEpoch.insert(pHeader->userId, peerEpoch);
      bool endpointChanged = addrChanged || portChanged;
      //	Learn the endpoint always, drop a live stream only on restart:
      //	a bare move waits for the ping-timeout path with a fresh target.
      //	A connecting dial to a stale endpoint is redialed at once.
      bool needRedial = epochNew || (!pNetwork->hasConnectedStream(&pHeader->userId) &&
                                     (!pNetwork->hasConnectingStream(&pHeader->userId) || endpointChanged));
      if(needRedial)
        pNetwork->addConnection(&pHeader->userId, &pHeader->address, tcpPort);
    }
    break;
  }
  case MT_Depart: {
    //	No epoch and nothing seen (old peer): honor. No epoch but epoch
    //	seen: stale pre-upgrade leftover, ignore. Older than the last
    //	Announce: delayed from the previous session, ignore. Far-future:
    //	same spoof hardening as Announce, neither guard nor removeUser.
    qint64 departEpoch = pMessage ? pMessage->data(XN_EPOCH).toLongLong() : 0;
    qint64 guard = lastDepartGuard.value(pHeader->userId, -1);
    if(departEpoch > 0 && guard != -1 && departEpoch < guard) {
      qCDebug(lmcMsg(), "Ignoring stale Depart (epoch %lld, seen %lld) from user %s",
              departEpoch, guard, qPrintable(pHeader->userId));
      break;
    }
    if(departEpoch == 0 && guard != -1) {
      qCDebug(lmcMsg(), "Ignoring epochless Depart after epoch %lld from user %s",
              guard, qPrintable(pHeader->userId));
      break;
    }
    qint64 nowWall = QDateTime::currentSecsSinceEpoch();
    if(departEpoch > nowWall + kEpochFutureToleranceSecs) {
      qCDebug(lmcMsg(), "Ignoring far-future Depart epoch %lld from user %s (wall %lld)",
              departEpoch, qPrintable(pHeader->userId), nowWall);
      break;
    }
    removeUser(pHeader->userId);
    break;
  }
  default:
    break;
  }

  qCDebug(lmcMsg(), "Broadcast processing done");
}

void lmcMessaging::processMessage(MessageHeader* pHeader, XmlMessage* pMessage) {
  QString msgId;
  QString data = QString();
  XmlMessage reply;

  qCDebug(lmcMsg(), "Processing message type %d from user %s", pHeader->type,
          qPrintable(pHeader->userId));

  switch(pHeader->type) {
  case MT_UserData:
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get])
      sendUserData(pHeader->type, QO_Result, &pHeader->userId, &pHeader->address);
    //	add the user only after sending back user data, this way both parties will have added each other
    addUser(pMessage->data(XN_USERID), pMessage->data(XN_VERSION), pMessage->data(XN_ADDRESS),
            pMessage->data(XN_NAME), pMessage->data(XN_STATUS), QString(), pMessage->data(XN_NOTE),
            pMessage->data(XN_USERCAPS));
    break;
  case MT_Broadcast:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Status:
    data = pMessage->data(XN_STATUS);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_UserName:
    data = pMessage->data(XN_NAME);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_Note:
    data = pMessage->data(XN_NOTE);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_Message:
    //	add message to received message list
    if(addReceivedMsg(pHeader->id, pHeader->userId)) {
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    }
    //	send an acknowledgement
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_GroupMessage:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_PublicMessage:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Ping:
    //	send an acknowledgement
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_Query:
    //	send a reply cum acknowledgement if its a 'get' query
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get]) {
      msgId = QString::number(pHeader->id);
      reply.addData(XN_MESSAGEID, msgId);
      reply.addData(XN_QUERYOP, QueryOpNames[QO_Result]);
      sendMessage(pHeader->type, &pHeader->userId, &reply);
    } else if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Result]) {
      msgId = pMessage->data(XN_MESSAGEID);
      removePendingMsg(msgId.toLongLong());
      //  Add the path to the user's avatar image stored locally
      data = "avt_" + pHeader->userId + ".png";
      data = QDir(StdLocation::cacheDir()).absoluteFilePath(data);
      pMessage->addData(XN_AVATAR, data);
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    }
    break;
  case MT_ChatState:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Acknowledge:
    //	remove message from pending list
    msgId = pMessage->data(XN_MESSAGEID);
    removePendingMsg(msgId.toLongLong());
    break;
  case MT_File:
  case MT_Avatar:
    processFile(pHeader, pMessage);
    break;
  case MT_Folder:
    processFolder(pHeader, pMessage);
    break;
  default:
    break;
  }

  qCDebug(lmcMsg(), "Message processing done");
}

void lmcMessaging::processWebMessage(MessageHeader* pHeader, XmlMessage* pMessage) {
  qCDebug(lmcMsg(), "Processing web message type %d", pHeader->type);

  switch(pHeader->type) {
  case MT_Version:
    emit messageReceived(pHeader->type, NULL, pMessage);
    break;
  case MT_WebFailed:
    emit messageReceived(pHeader->type, NULL, pMessage);
    break;
  default:
    break;
  }
}
