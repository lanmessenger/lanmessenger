// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "messaging.h"
#include <QTimer>
#include <QSysInfo>
#include "network/network.h"
#include "network/handshake.h"
#include "core/settings.h"
#include "core/stdlocation.h"
#include "core/lmccategories.h"

lmcMessaging::lmcMessaging(void) {
  monoClock.start();
  pNetwork = new lmcNetwork();
  connect(pNetwork, &lmcNetwork::broadcastReceived, this, &lmcMessaging::receiveBroadcast);
  connect(pNetwork, &lmcNetwork::messageReceived, this, &lmcMessaging::receiveMessage);
  connect(pNetwork, &lmcNetwork::webMessageReceived, this, &lmcMessaging::receiveWebMessage);
  connect(pNetwork, &lmcNetwork::newConnection, this, &lmcMessaging::newConnection);
  connect(pNetwork, &lmcNetwork::connectionLost, this, &lmcMessaging::connectionLost);
  connect(pNetwork, &lmcNetwork::progressReceived, this, &lmcMessaging::receiveProgress);
  connect(pNetwork, &lmcNetwork::connectionStateChanged, this, &lmcMessaging::network_connectionStateChanged);
  pTimer = nullptr;
  pSettings = nullptr;
  localUser = NULL;
  userList.clear();
  groupList.clear();
  userGroupMap.clear();
  receivedList.clear();
  pendingList.clear();
  fileList.clear();
  folderList.clear();
  loopback = false;
  //	Defaults before init(): timer path must not read UB.
  nTimeout = IDS_TIMEOUT_VAL * 1000;
  nMaxRetry = IDS_MAXRETRIES_VAL;
  localEpoch = 0;
}

lmcMessaging::~lmcMessaging(void) {
  delete pSettings;
}

void lmcMessaging::init(XmlMessage* pInitParams) {
  qCInfo(lmcMsg(), "Messaging initialized");

  pNetwork->init(pInitParams);

  pSettings = new lmcSettings();
  QString logonName = Helper::getLogonName();
  QString szAddress = pNetwork->physicalAddress();
  QString userId = createUserId(&szAddress, &logonName);

  pNetwork->setLocalId(&userId);

  QString userStatus = pSettings->value(IDS_STATUS, IDS_STATUS_VAL).toString();
  int sIndex = Helper::statusIndexFromCode(userStatus);
  //	if status not recognized, default to available
  if(sIndex < 0)
    userStatus = statusCode[0];
  QString userName = getUserName();

  int nAvatar = pSettings->value(IDS_AVATAR, IDS_AVATAR_VAL).toInt();
  QString userNote = pSettings->value(IDS_NOTE, IDS_NOTE_VAL).toString();
  uint userCaps = UC_File | UC_GroupMessage | UC_Folder;
  localUser = new User(userId, IDA_VERSION, pNetwork->ipAddress, userName, userStatus,
                       QString(), nAvatar, userNote, StdLocation::avatarFile(),
                       QString::number(userCaps));

  loadGroups();

  nTimeout = pSettings->value(IDS_TIMEOUT, IDS_TIMEOUT_VAL).toInt() * 1000;
  nMaxRetry = pSettings->value(IDS_MAXRETRIES, IDS_MAXRETRIES_VAL).toInt();

  //	Restart counter: peers compare it against their own stored past.
  //	Floored by wall, capped above: a poisoned future settings value
  //	would make peers ignore our Announces until the wall catches up.
  qint64 savedEpoch = pSettings->value(IDS_EPOCH, IDS_EPOCH_VAL).toLongLong();
  qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
  if(savedEpoch > nowEpoch + kEpochFutureToleranceSecs) {
    qCWarning(lmcMsg(), "Stored epoch %lld is far in the future (wall %lld), resetting",
              savedEpoch, nowEpoch);
    localEpoch = nowEpoch;
  } else {
    localEpoch = savedEpoch + 1;
    if(localEpoch < nowEpoch)
      localEpoch = nowEpoch;
  }
  pSettings->setValue(IDS_EPOCH, localEpoch);
  pSettings->sync();

  pTimer = new QTimer(this);
  connect(pTimer, &QTimer::timeout, this, &lmcMessaging::timer_timeout);
  pTimer->start(1000);

  //	Generation-scoped ids: peers dedup by (id, user) forever, so ids
  //	must not repeat across restarts. Upper bits are the launch epoch
  //	(strictly increasing, crash-safe), lower kMsgIdSeqBits the
  //	in-session sequence.
  msgId = (localEpoch << kMsgIdSeqBits);
}

void lmcMessaging::start(void) {
  qCInfo(lmcMsg(), "Messaging started");
  pNetwork->start();

  //	Announce alone: the epoch migrates new peers, the dial clause heals
  //	the rest; a Depart here could only kill our own handshake on reorder.
  sendBroadcast(MT_Announce, NULL);
}

void lmcMessaging::update(void) {
  qCDebug(lmcMsg(), "Refreshing contacts list...");
  sendBroadcast(MT_Announce, NULL);

  for(int index = 0; index < userList.count(); index++)
    sendMessage(MT_Ping, &userList[index].id, NULL);
}

void lmcMessaging::stop(void) {
  if(pTimer)
    pTimer->stop();
  sendBroadcast(MT_Depart, NULL);
  pNetwork->stop();

  pSettings->setValue(IDS_STATUS, localUser->status);
  pSettings->setValue(IDS_AVATAR, localUser->avatar);

  saveGroups();

  qCInfo(lmcMsg(), "Messaging stopped");
}

bool lmcMessaging::isConnected(void) {
  return pNetwork->isConnected;
}

bool lmcMessaging::canReceive(void) {
  return pNetwork->canReceive;
}

void lmcMessaging::setLoopback(bool on) {
  loopback = on;
}

bool lmcMessaging::isLoopback(void) {
  return loopback;
}

User* lmcMessaging::getUser(QString* id) {
  for(int index = 0; index < userList.count(); index++)
    if(userList[index].id.compare(*id) == 0)
      return &userList[index];

  return NULL;
}

//	A visible contact alone is not send-ready (first send on a fresh
//	connection can vanish silently); the message plane must be up too.
bool lmcMessaging::isPeerReady(QString* id) {
  if(!getUser(id))
    return false;
  return pNetwork->canSendTo(id);
}

void lmcMessaging::settingsChanged(void) {
  nTimeout = pSettings->value(IDS_TIMEOUT, IDS_TIMEOUT_VAL).toInt() * 1000;
  nMaxRetry = pSettings->value(IDS_MAXRETRIES, IDS_MAXRETRIES_VAL).toInt();
  pNetwork->settingsChanged();

  QString userName = getUserName();
  if(localUser->name.compare(userName) != 0) {
    localUser->name = userName;
    XmlMessage xmlMessage;
    xmlMessage.addData(XN_NAME, userName);
    sendMessage(MT_UserName, NULL, &xmlMessage);
  }
}

void lmcMessaging::updateGroup(GroupOp op, QVariant value1, QVariant value2) {
  switch(op) {
  case GO_New:
    groupList.append(Group(value1.toString(), value2.toString()));
    break;
  case GO_Rename:
    for(int index = 0; index < groupList.count(); index++) {
      if(groupList[index].id.compare(value1.toString()) == 0) {
        groupList[index].name = value2.toString();
        break;
      }
    }
    break;
  case GO_Move:
    for(int index = 0; index < groupList.count(); index++) {
      if(groupList[index].id.compare(value1.toString()) == 0) {
        groupList.move(index, value2.toInt());
        break;
      }
    }
    break;
  case GO_Delete:
    for(int index = 0; index < groupList.count(); index++) {
      if(groupList[index].id.compare(value1.toString()) == 0) {
        groupList.removeAt(index);
        break;
      }
    }
    break;
  default:
    break;
  }

  saveGroups();
}

void lmcMessaging::updateGroupMap(QString oldGroup, QString newGroup) {
  QMap<QString, QString>::const_iterator index = userGroupMap.constBegin();
  while(index != userGroupMap.constEnd()) {
    if(((QString)index.value()).compare(oldGroup) == 0)
      userGroupMap.insert(index.key(), newGroup);
    ++index;
  }
}

//	save groups and group mapping
void lmcMessaging::saveGroups(void) {
  QSettings groupSettings(StdLocation::groupFile(), QSettings::IniFormat);
  groupSettings.beginWriteArray(IDS_GROUPHDR);
  for(int index = 0; index < groupList.count(); index++) {
    groupSettings.setArrayIndex(index);
    groupSettings.setValue(IDS_GROUP, groupList[index].id);
    groupSettings.setValue(IDS_GROUPNAME, groupList[index].name);
  }
  groupSettings.endArray();

  groupSettings.beginWriteArray(IDS_GROUPMAPHDR);
  QMapIterator<QString, QString> i(userGroupMap);
  int count = 0;
  while(i.hasNext()) {
    groupSettings.setArrayIndex(count);
    i.next();
    groupSettings.setValue(IDS_USER, i.key());
    groupSettings.setValue(IDS_GROUP, i.value());
    count++;
  }
  groupSettings.endArray();

  groupSettings.sync();

  // make sure the correct version is set in the preferences file
  // so the group settings will not be wrongly migrated next time
  // application starts
  pSettings->setValue(IDS_VERSION, IDA_VERSION);
}

int lmcMessaging::userCount(void) {
  return userList.count();
}

void lmcMessaging::network_connectionStateChanged(void) {
  if(localUser && isConnected()) {
    localUser->address = pNetwork->ipAddress;
    if(localUser->id.isEmpty()) {
      QString logonName = Helper::getLogonName();
      QString szAddress = pNetwork->physicalAddress();
      QString userId = createUserId(&szAddress, &logonName);
      localUser->id = userId;
      pNetwork->setLocalId(&userId);
    }
    //	Re-announce at once: peers dropped us on the disconnect.
    sendBroadcast(MT_Announce, NULL);
  } else if(localUser) {
    //	Interface down, transport already dropped: same path as peer death.
    while(!userList.isEmpty())
      removeUser(userList.first().id, true);
  }
  emit connectionStateChanged();
}

void lmcMessaging::timer_timeout(void) {
  //	check if any pending message has timed out
  checkPendingMsg();
}

QString lmcMessaging::createUserId(QString* lpszAddress, QString* lpszUserName) {
  //	Sticky fallback: a once-generated persisted id wins over adapters.
  if(pSettings) {
    QString baseId = pSettings->value(IDS_USERID, IDS_USERID_VAL).toString();
    if(!baseId.isEmpty())
      return lmcHandshake::makeUserId(baseId, *lpszUserName);
  }

  if(!lpszAddress->isEmpty())
    return lmcHandshake::makeUserId(*lpszAddress, *lpszUserName);

  //	No MAC (e.g. EasyTier on Windows): fall back to machineUniqueId()+login.
  QByteArray machineId = QSysInfo::machineUniqueId();
  if(!machineId.isEmpty())
    return lmcHandshake::makeUserId(QString::fromLatin1(machineId), *lpszUserName);

  //	Last resort: persisted random id, stable across restarts.
  if(pSettings) {
    QString baseId = Helper::getUuid();
    pSettings->setValue(IDS_USERID, baseId);
    pSettings->sync();
    return lmcHandshake::makeUserId(baseId, *lpszUserName);
  }

  return QString();
}

QString lmcMessaging::getUserName(void) {
  QString userName = pSettings->value(IDS_USERNAME, IDS_USERNAME_VAL).toString();
  if(userName.isEmpty())
    userName = Helper::getLogonName();
  return userName;
}

void lmcMessaging::loadGroups(void) {
  bool defaultFound = false;

  QSettings groupSettings(StdLocation::groupFile(), QSettings::IniFormat);
  int size = groupSettings.beginReadArray(IDS_GROUPHDR);
  for(int index = 0; index < size; index++) {
    groupSettings.setArrayIndex(index);
    QString groupId = groupSettings.value(IDS_GROUP).toString();
    QString group = groupSettings.value(IDS_GROUPNAME).toString();
    groupList.append(Group(groupId, group));
    // check if the default group is present in the group list
    if(groupId.compare(GRP_DEFAULT_ID) == 0)
      defaultFound = true;
  }
  groupSettings.endArray();

  if(groupList.count() == 0 || !defaultFound)
    groupList.append(Group(GRP_DEFAULT_ID, GRP_DEFAULT));

  size = groupSettings.beginReadArray(IDS_GROUPMAPHDR);
  for(int index = 0; index < size; index++) {
    groupSettings.setArrayIndex(index);
    QString user = groupSettings.value(IDS_USER).toString();
    QString group = groupSettings.value(IDS_GROUP).toString();
    userGroupMap.insert(user, group);
  }
  groupSettings.endArray();
}

void lmcMessaging::getUserInfo(XmlMessage* pMessage) {
  QString firstName = pSettings->value(IDS_USERFIRSTNAME, IDS_USERFIRSTNAME_VAL).toString();
  QString lastName = pSettings->value(IDS_USERLASTNAME, IDS_USERLASTNAME_VAL).toString();
  QString about = pSettings->value(IDS_USERABOUT, IDS_USERABOUT_VAL).toString();
  firstName = firstName.isEmpty() ? "N/A" : firstName;
  lastName = lastName.isEmpty() ? "N/A" : lastName;
  about = about.isEmpty() ? "N/A" : about;

  pMessage->addData(XN_USERID, localUser->id);
  pMessage->addData(XN_NAME, localUser->name);
  pMessage->addData(XN_ADDRESS, localUser->address);
  pMessage->addData(XN_VERSION, localUser->version);
  pMessage->addData(XN_STATUS, localUser->status);
  pMessage->addData(XN_NOTE, localUser->note);
  pMessage->addData(XN_LOGON, Helper::getLogonName());
  pMessage->addData(XN_HOST, Helper::getHostName());
  pMessage->addData(XN_OS, Helper::getOSName());
  pMessage->addData(XN_FIRSTNAME, firstName);
  pMessage->addData(XN_LASTNAME, lastName);
  pMessage->addData(XN_ABOUT, about);
}

bool lmcMessaging::addUser(QString szUserId, QString szVersion, QString szAddress, QString szName, QString szStatus,
                           QString szAvatar, QString szNote, QString szCaps) {
  for(int index = 0; index < userList.count(); index++)
    if(userList[index].id.compare(szUserId) == 0)
      return false;

  qCInfo(lmcMsg(), "Adding new user: %s, %s, %s", qPrintable(szUserId), qPrintable(szVersion),
         qPrintable(szAddress));

  if(!userGroupMap.contains(szUserId) || !groupList.contains(Group(userGroupMap.value(szUserId))))
    userGroupMap.insert(szUserId, GRP_DEFAULT_ID);

  int nAvatar = szAvatar.isNull() ? -1 : szAvatar.toInt();

  userList.append(User(szUserId, szVersion, szAddress, szName, szStatus, userGroupMap[szUserId],
                       nAvatar, szNote, QString(), szCaps));
  if(!szStatus.isNull()) {
    XmlMessage xmlMessage;
    xmlMessage.addHeader(XN_FROM, szUserId);
    xmlMessage.addData(XN_STATUS, szStatus);
    //	send a status message to app layer, this is different from announce message
    emit messageReceived(MT_Status, &szUserId, &xmlMessage);
    int statusIndex = Helper::statusIndexFromCode(szStatus);
    if(statusType[statusIndex] == StatusTypeOffline) // offline status
      return false;                                  //	no need to send a new user message to app layer
  }

  emit messageReceived(MT_Announce, &szUserId, NULL);
  return true;
}

void lmcMessaging::updateUser(MessageType type, QString szUserId, QString szUserData) {
  User* pUser = getUser(&szUserId);
  if(!pUser)
    return;

  XmlMessage updateMsg;
  switch(type) {
  case MT_Status:
    if(pUser->status.compare(szUserData) != 0) {
      QString oldStatus = pUser->status;
      pUser->status = szUserData;

      int statusIndex = Helper::statusIndexFromCode(oldStatus);
      if(statusType[statusIndex] == StatusTypeOffline) // old status is offline
        emit messageReceived(MT_Announce, &szUserId, NULL);

      updateMsg.addData(XN_STATUS, pUser->status);
      emit messageReceived(MT_Status, &szUserId, &updateMsg);

      statusIndex = Helper::statusIndexFromCode(pUser->status);
      if(statusType[statusIndex] == StatusTypeOffline) { // new status is offline
        // Send a dummy xml message. A non null xml message implies that the
        // user is only in offline status, and not actually offline.
        XmlMessage xmlMessage;
        emit messageReceived(MT_Depart, &szUserId, &xmlMessage);
      }
    }
    break;
  case MT_UserName:
    if(pUser->name.compare(szUserData) != 0) {
      pUser->name = szUserData;
      updateMsg.addData(XN_NAME, pUser->name);
      emit messageReceived(MT_UserName, &szUserId, &updateMsg);
    }
    break;
  case MT_Note:
    if(pUser->note.compare(szUserData) != 0) {
      pUser->note = szUserData;
      updateMsg.addData(XN_NOTE, pUser->note);
      emit messageReceived(MT_Note, &szUserId, &updateMsg);
    }
    break;
  case MT_Group:
    pUser->group = szUserData;
    userGroupMap.insert(pUser->id, pUser->group);
    saveGroups();
    break;
  case MT_Avatar:
    pUser->avatarPath = szUserData;
    break;
  default:
    break;
  }
}

void lmcMessaging::removeUser(QString szUserId, bool keepEpoch) {
  //	Unconditional and idempotent: a Depart in the handshake window must
  //	not leave the connecting stream behind; ghosts never reach the UI.
  QString dropId = szUserId;
  pNetwork->dropConnection(&dropId);
  for(int index = fileList.count() - 1; index >= 0; index--) {
    const TransFile& entry = fileList.at(index);
    if(entry.userId != szUserId || entry.mode != FM_Send || !entry.isMemory())
      continue;
    QString entryId = entry.id;
    QString entryUser = entry.userId;
    //  Always close the UI row: pre-Accept there is no TransferWindow row yet
    //  (created on Accept) and the emit is a harmless no-op there.
    XmlMessage abort;
    abort.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
    abort.addData(XN_FILEOP, FileOpNames[FO_Abort]);
    abort.addData(XN_FILEID, entryId);
    abort.addData(XN_MODE, FileModeNames[FM_Send]);
    if(updateFileTransfer(FM_Send, FO_Abort, &entryUser, &abort))
      emit messageReceived(MT_File, &entryUser, &abort);
    QString szAbort = abort.toString();
    pNetwork->fileOperation(FM_Send, &entryUser, &szAbort);
  }
  lastTcpPort.remove(szUserId);
  lastAddress.remove(szUserId);
  //	Throttle is per stream generation: always reset. Guard is permanent
  //	high-water; epoch reseeds on dial.
  lastEpochDrop.remove(szUserId);
  if(!keepEpoch) {
    lastEpoch.remove(szUserId);
  }
  for(int index = 0; index < userList.count(); index++)
    if(userList.value(index).id.compare(szUserId) == 0) {
      XmlMessage statusMsg;
      statusMsg.addData(XN_STATUS, statusCode[ST_COUNT - 1]);
      emit messageReceived(MT_Status, &szUserId, &statusMsg);
      emit messageReceived(MT_Depart, &szUserId, NULL);
      userList.removeAt(index);
      return;
    }
}

bool lmcMessaging::addReceivedMsg(qint64 msgId, QString userId) {
  ReceivedMsg received(msgId, userId);

  if(receivedList.contains(received))
    return false;

  receivedList.append(received);
  return true;
}

void lmcMessaging::addPendingMsg(qint64 msgId, MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  XmlMessage xmlMessage;
  if(pMessage)
    xmlMessage = pMessage->clone();
  pendingList.append(PendingMsg(msgId, true, QDateTime::currentDateTime(), type, *lpszUserId, xmlMessage, 0));
}

void lmcMessaging::removePendingMsg(qint64 msgId) {
  for(int index = 0; index < pendingList.count(); index++) {
    if(pendingList[index].msgId == msgId) {
      pendingList[index].active = false;
      pendingList.removeAt(index);
      return;
    }
  }
}

void lmcMessaging::removeAllPendingMsg(QString* lpszUserId) {
  for(int index = 0; index < pendingList.count(); index++) {
    if(pendingList[index].userId.compare(*lpszUserId) == 0) {
      pendingList.removeAt(index);
      index--;
    }
  }
}

void lmcMessaging::checkPendingMsg(void) {
  for(int index = 0; index < pendingList.count(); index++) {
    //	check if message has timed out
    if(pendingList[index].active && pendingList[index].timeStamp.msecsTo(QDateTime::currentDateTime()) > nTimeout) {
      if(pendingList[index].retry < nMaxRetry) {
        //	send the message once more
        pendingList[index].retry++;
        pendingList[index].timeStamp = QDateTime::currentDateTime();
        resendMessage(pendingList[index].type, pendingList[index].msgId, &pendingList[index].userId, &pendingList[index].xmlMessage);
      } else {
        //	max retries exceeded. mark message as failed.
        switch(pendingList[index].type) {
        case MT_Message:
          emit messageReceived(MT_Failed, &pendingList[index].userId, &pendingList[index].xmlMessage);
          break;
        case MT_Ping: {
          //	removeUser emits Status + Depart itself; emitting here too
          //	would double the offline signal. Drop our own ping entries
          //	first: removeUser does not touch pending, and the tail below
          //	is skipped by continue — otherwise the same timed-out entry
          //	trips the branch again after the rescan (infinite loop).
          //	MT_Message entries stay: they run to MT_Failed on their own
          //	timeout (resendMessage no-ops once the user is gone).
          QString userId = pendingList[index].userId;
          for(int j = pendingList.count() - 1; j >= 0; j--) {
            if(pendingList[j].type == MT_Ping && pendingList[j].userId.compare(userId) == 0) {
              pendingList[j].active = false;
              pendingList.removeAt(j);
            }
          }
          removeUser(userId, !isConnected());
          index = -1; //	for loop increments to 0, list changed
          continue;
        }
        default:
          break;
        }
        pendingList[index].active = false;
        pendingList.removeAt(index);
        index--; //	since next item will have this index now
      }
    }
  }
}

void lmcMessaging::resendMessage(MessageType type, qint64 msgId, QString* lpszUserId, XmlMessage* pMessage) {
  if(lpszUserId && !getUser(lpszUserId))
    return;

  prepareMessage(type, msgId, true, lpszUserId, pMessage);
}
