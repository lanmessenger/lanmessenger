// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/lmccategories.h"
#include "core/stdlocation.h"
#include "message.h"
#include "messaging.h"
#include "network/network.h"
#include <QDirIterator>
#include <QDir>
#include <QFileInfo>
#include <utility>

namespace {

void fillFileRequest(XmlMessage* message, const QString& fileId, const QString& fileName, qint64 fileSize,
                     FileMode mode) {
  message->addData(XN_FILEID, fileId);
  message->addData(XN_MODE, FileModeNames[mode]);
  message->addData(XN_FILENAME, fileName);
  message->addData(XN_FILESIZE, QString::number(fileSize));
}

} // namespace

void lmcMessaging::receiveProgress(QString* lpszUserId, QString* lpszData) {
  XmlMessage xmlMessage(*lpszData);
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, xmlMessage.data(XN_MODE));
  int fileOp = Helper::indexOf(FileOpNames, FO_Max, xmlMessage.data(XN_FILEOP));
  int fileType = Helper::indexOf(FileTypeNames, FT_Max, xmlMessage.data(XN_FILETYPE));
  QString fileId = xmlMessage.data(XN_FILEID);

  //	determine type of message to be sent to app layer based on file type
  MessageType type;
  switch(fileType) {
  case FT_Normal:
  case FT_Folder:
    type = MT_File;
    break;
  case FT_Avatar:
    type = MT_Avatar;
    break;
  default:
    type = MT_Blank;
    break;
  }

  XmlMessage reply;

  switch(fileOp) {
  case FO_Error:
    reply.addData(XN_MODE, FileModeNames[fileMode]);
    reply.addData(XN_FILETYPE, FileTypeNames[fileType]);
    reply.addData(XN_FILEOP, FileOpNames[FO_Abort]);
    reply.addData(XN_FILEID, fileId);
    sendMessage(type, lpszUserId, &reply);

    if(updateFileTransfer((FileMode)fileMode, (FileOp)fileOp, lpszUserId, &xmlMessage))
      emit messageReceived(type, lpszUserId, &xmlMessage);
    break;
  case FO_Progress:
  case FO_Complete:
    if(updateFileTransfer((FileMode)fileMode, (FileOp)fileOp, lpszUserId, &xmlMessage))
      emit messageReceived(type, lpszUserId, &xmlMessage);
    break;
  }
}

void lmcMessaging::prepareFile(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage) {
  Q_UNUSED(type);
  Q_UNUSED(msgId);
  Q_UNUSED(retry);

  int fileOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));

  User* user = getUser(lpszUserId);
  QString szMessage;

  qCDebug(lmcFile(), "Sending file message type %d to user %s, Mode: %d", fileOp,
          qPrintable(*lpszUserId), fileMode);

  switch(fileOp) {
  case FO_Request:
    //  New file transfer request, add to file transfer list.
    addFileTransfer(FM_Send, lpszUserId, pMessage);
    break;
  case FO_Accept: {
    updateFileTransfer(FM_Receive, (FileOp)fileOp, lpszUserId, pMessage);
    int tcpPort = pNetwork->tcpServerPort();
    if(tcpPort > 0)
      pMessage->addData(XN_TCPPORT, QString::number(tcpPort));
    // pMessage now contains the generated id, file mode and other details.
    // Convert this to string now.
    szMessage = pMessage->toString();
    pNetwork->initReceiveFile(&user->id, &user->address, &szMessage);
    break;
  }
  case FO_Decline:
    updateFileTransfer(FM_Receive, (FileOp)fileOp, lpszUserId, pMessage);
    break;
  case FO_Cancel:
    updateFileTransfer((FileMode)fileMode, (FileOp)fileOp, lpszUserId, pMessage);
    szMessage = pMessage->toString();
    pNetwork->fileOperation((FileMode)fileMode, &user->id, &szMessage);
    break;
  }
}

void lmcMessaging::prepareFolder(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage) {
  Q_UNUSED(type);
  Q_UNUSED(msgId);
  Q_UNUSED(retry);

  int folderOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));
  int folderMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));

  qCDebug(lmcFile(), "Sending folder message type %d to user %s, Mode: %d", folderOp,
          qPrintable(*lpszUserId), folderMode);

  switch(folderOp) {
  case FO_Request:
    //  New file transfer request, add to file transfer list.
    addFolderTransfer(FM_Send, lpszUserId, pMessage);
    break;
  case FO_Accept:
    //  Upper layers send folder id in FileId field, copy to FolderId field
    pMessage->addData(XN_FOLDERID, pMessage->data(XN_FILEID));
    updateFolderTransfer(FM_Receive, (FileOp)folderOp, lpszUserId, pMessage);
    break;
  case FO_Decline:
    pMessage->addData(XN_FOLDERID, pMessage->data(XN_FILEID));
    updateFolderTransfer(FM_Receive, (FileOp)folderOp, lpszUserId, pMessage);
    break;
  case FO_Cancel:
    pMessage->addData(XN_FOLDERID, pMessage->data(XN_FILEID));
    updateFolderTransfer((FileMode)folderMode, (FileOp)folderOp, lpszUserId, pMessage);
    break;
  }
}

bool lmcMessaging::matchFileTransfer(const TransFile& entry, FileMode mode, const QString& userId,
                                     const QString& fileId) {
  return entry.userId == userId && entry.id == fileId && entry.mode == mode;
}

bool lmcMessaging::findMemoryFileData(const QList<TransFile>& files, const QString& fileId,
                                      const QString& userId, QByteArray* outData) {
  for(const TransFile& entry : std::as_const(files)) {
    if(entry.id == fileId && entry.userId == userId && entry.mode == FM_Send && entry.isMemory()) {
      if(outData)
        *outData = entry.memoryData;
      return true;
    }
  }
  return false;
}

int lmcMessaging::countMemoryTransfers(const QList<TransFile>& files, const QString& userId) {
  int count = 0;
  for(const TransFile& entry : std::as_const(files)) {
    if(entry.userId == userId && entry.mode == FM_Send && entry.isMemory())
      count++;
  }
  return count;
}

void lmcMessaging::emitMemoryFailed(QString* userId, const QString& name, qint64 size) {
  XmlMessage failed;
  failed.addData(XN_FILENAME, name);
  if(size >= 0)
    failed.addData(XN_FILESIZE, QString::number(size));
  failed.addData(XN_MESSAGE, name);
  emit messageReceived(MT_Failed, userId, &failed);
}

void lmcMessaging::sendFileData(QString userId, const QString& fileName, const QByteArray& data) {
  if(!isConnected()) {
    qCWarning(lmcMsg(), "Not connected. Memory file not sent");
    emitMemoryFailed(&userId, fileName);
    return;
  }
  if(!localUser || localUser->id.isEmpty()) {
    qCWarning(lmcMsg(), "Local user not initialized. Memory file not sent");
    emitMemoryFailed(&userId, fileName);
    return;
  }
  if(userId.isEmpty() || fileName.isEmpty()) {
    qCWarning(lmcMsg(), "Memory file not sent: empty userId/fileName");
    emitMemoryFailed(&userId, fileName);
    return;
  }
  const QString base = QFileInfo(fileName).fileName();
  if(base.isEmpty()) {
    qCWarning(lmcMsg(), "Memory file not sent: empty base name");
    emitMemoryFailed(&userId, fileName);
    return;
  }
  if(data.size() > kMaxMemoryFileBytes) {
    qCWarning(lmcMsg(), "Memory file too large (%lld bytes) for user %s. Memory file not sent",
              static_cast<long long>(data.size()), qPrintable(userId));
    emitMemoryFailed(&userId, base, data.size());
    return;
  }

  User* receiver = getUser(&userId);
  if(!receiver) {
    qCWarning(lmcMsg(), "Recipient not found. Memory file not sent");
    emitMemoryFailed(&userId, base, data.size());
    return;
  }
  if(!isPeerReady(&userId)) {
    qCWarning(lmcMsg(), "Peer not ready. Memory file not sent to user %s", qPrintable(userId));
    emitMemoryFailed(&userId, base, data.size());
    return;
  }

  if(countMemoryTransfers(fileList, userId) >= kMaxPendingMemoryFilesPerPeer) {
    qCWarning(lmcMsg(), "Too many pending memory files for user %s. Memory file not sent",
              qPrintable(userId));
    emitMemoryFailed(&userId, base, data.size());
    return;
  }

  const QString fileId = Helper::getUuid();
  // No on-disk file: temp-dir placeholder keeps basename for UI.
  const QString filePath = QDir::temp().absoluteFilePath(base);
  TransFile transfer(fileId, QString(), userId, filePath, base, data.size(), FM_Send,
                     FO_Request, FT_Normal);
  transfer.memoryData = data;
  transfer.hasMemory = true;
  fileList.append(transfer);

  XmlMessage request;
  request.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
  request.addData(XN_FILEOP, FileOpNames[FO_Request]);
  request.addData(XN_FILEPATH, filePath);
  fillFileRequest(&request, fileId, base, data.size(), FM_Send);

  XmlMessage local = request.clone();
  emit messageReceived(MT_File, &userId, &local);

  QString szMessage = Message::addHeader(MT_File, msgId, &localUser->id, &userId, &request);
  pNetwork->sendMessage(&receiver->id, &receiver->address, &szMessage);
  qCDebug(lmcMsg(), "Memory file request %s (%lld bytes) sent to user %s", qPrintable(fileId),
          static_cast<long long>(data.size()), qPrintable(receiver->id));
  msgId++;
}

void lmcMessaging::processFile(MessageHeader* pHeader, XmlMessage* pMessage) {
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));
  int fileOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));
  QString szMessage;

  //  Reverse file mode to match local mode. ie, message from sender with mode Send
  //  will be translated to Receive at receiver side.
  fileMode = fileMode == FM_Send ? FM_Receive : FM_Send;
  pMessage->removeData(XN_MODE);
  pMessage->addData(XN_MODE, FileModeNames[fileMode]);

  qCDebug(lmcFile(), "Processing file message type %d from user %s, Mode: %d", fileOp,
          qPrintable(pHeader->userId), fileMode);

  switch(fileOp) {
  case FO_Request:
    if(addFileTransfer(FM_Receive, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case FO_Accept: {
    QString acceptId = pMessage->data(XN_FILEID);
    QString acceptUser = pHeader->userId;
    if(pNetwork->hasFileSender(&acceptId, &acceptUser)) {
      qCWarning(lmcFile(), "Duplicate FO_Accept for file %s from %s ignored",
                qPrintable(acceptId), qPrintable(acceptUser));
      break;
    }
    //  updateFileTransfer returns "should emit", false by design for
    //  avatar/folder: check existence separately, else their Accepts look unknown.
    bool known = false;
    for(const TransFile& entry : std::as_const(fileList)) {
      if(matchFileTransfer(entry, FM_Send, pHeader->userId, acceptId)) {
        known = true;
        break;
      }
    }
    if(!known) {
      qCWarning(lmcFile(), "FO_Accept for unknown file %s from %s ignored",
                qPrintable(pMessage->data(XN_FILEID)), qPrintable(pHeader->userId));
      break;
    }
    if(updateFileTransfer(FM_Send, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    szMessage = pMessage->toString();
    //  Dial the receiver's advertised port. Old peers send none
    //  (data() is null -> toInt() == 0) and we fall back to the local
    //  port, i.e. the previous behavior.
    {
      QByteArray memory;
      const bool isMemory = findMemoryFileData(fileList, acceptId, pHeader->userId, &memory);
      const int peerPort = pMessage->data(XN_TCPPORT).toInt();
      if(isMemory) {
        //  Memory transfers are always plain files; never trust the wire type.
        QString fileId = acceptId;
        QString fileName = pMessage->data(XN_FILENAME);
        pNetwork->initSendMemoryFile(&pHeader->userId, &pHeader->address, &fileId, &fileName,
                                     std::move(memory), FT_Normal, peerPort);
      } else {
        pNetwork->initSendFile(&pHeader->userId, &pHeader->address, &szMessage, peerPort);
      }
    }
    break;
  }
  case FO_Decline:
    if(updateFileTransfer(FM_Send, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case FO_Cancel:
  case FO_Abort:
    if(updateFileTransfer((FileMode)fileMode, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    szMessage = pMessage->toString();
    pNetwork->fileOperation((FileMode)fileMode, &pHeader->userId, &szMessage);
    break;
  default:
    break;
  }
}

void lmcMessaging::processFolder(MessageHeader* pHeader, XmlMessage* pMessage) {
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));
  int fileOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));

  //  Reverse file mode to match local mode. ie, message from sender with mode Send
  //  will be translated to Receive at receiver side.
  fileMode = fileMode == FM_Send ? FM_Receive : FM_Send;
  pMessage->removeData(XN_MODE);
  pMessage->addData(XN_MODE, FileModeNames[fileMode]);

  qCDebug(lmcFile(), "Processing folder message type %d from user %s, Mode: %d", fileOp,
          qPrintable(pHeader->userId), fileMode);

  switch(fileOp) {
  case FO_Request:
    if(addFolderTransfer(FM_Receive, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case FO_Accept:
    if(updateFolderTransfer(FM_Send, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case FO_Decline:
    if(updateFolderTransfer(FM_Send, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case FO_Cancel:
  case FO_Abort:
    if(updateFolderTransfer((FileMode)fileMode, (FileOp)fileOp, &pHeader->userId, pMessage))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  default:
    break;
  }
}

bool lmcMessaging::addFileTransfer(FileMode fileMode, QString* lpszUserId, XmlMessage* pMessage) {
  int fileType = Helper::indexOf(FileTypeNames, FT_Max, pMessage->data(XN_FILETYPE));

  QString fileId, folderId;
  QFileInfo fileInfo;
  XmlMessage xmlMessage;

  bool emitMsg = true;
  switch(fileMode) {
  case FM_Send:
    fileId = Helper::getUuid();
    fileInfo.setFile(pMessage->data(XN_FILEPATH));
    fileList.append(TransFile(fileId, QString(), *lpszUserId, fileInfo.filePath(),
                              fileInfo.fileName(), fileInfo.size(), fileMode, FO_Request, (FileType)fileType));
    qCDebug(lmcFile(), "Queued file request %s to user %s (type=%d, mode=%d)",
            qPrintable(fileId), qPrintable(*lpszUserId), fileType, static_cast<int>(fileMode));
    fillFileRequest(pMessage, fileId, fileInfo.fileName(), fileInfo.size(), fileMode);
    xmlMessage = pMessage->clone();
    switch(fileType) {
    case FT_Normal:
      emit messageReceived(MT_File, lpszUserId, &xmlMessage);
      break;
    case FT_Folder:
      folderId = pMessage->data(XN_FOLDERID);
      fileList.last().folderId = folderId;
      pMessage->addData(XN_RELPATH,
                        QDir(getFolderPath(folderId, *lpszUserId, FM_Send)).relativeFilePath(fileInfo.filePath()));
      updateFolderTransfer(FM_Send, FO_Init, lpszUserId, pMessage);
      break;
    default:
      break;
    }
    break;
  case FM_Receive:
    fileList.append(TransFile(pMessage->data(XN_FILEID), QString(), *lpszUserId, QString(),
                              pMessage->data(XN_FILENAME), pMessage->data(XN_FILESIZE).toLongLong(),
                              fileMode, FO_Request, (FileType)fileType));
    switch(fileType) {
    case FT_Avatar:
      xmlMessage.addData(XN_MODE, FileModeNames[FM_Receive]);
      xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Avatar]);
      xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Accept]);
      xmlMessage.addData(XN_FILEID, pMessage->data(XN_FILEID));
      xmlMessage.addData(XN_FILESIZE, pMessage->data(XN_FILESIZE));
      sendMessage(MT_Avatar, lpszUserId, &xmlMessage);
      emitMsg = false; // Suppress emitting message to upper layers
      break;
    case FT_Folder:
      fileList.last().folderId = pMessage->data(XN_FOLDERID);
      fileList.last().relPath = pMessage->data(XN_RELPATH);
      xmlMessage.addData(XN_MODE, FileModeNames[FM_Receive]);
      xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Folder]);
      xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Accept]);
      xmlMessage.addData(XN_FILEID, pMessage->data(XN_FILEID));
      xmlMessage.addData(XN_FILESIZE, pMessage->data(XN_FILESIZE));
      sendMessage(MT_File, lpszUserId, &xmlMessage);
      emitMsg = false; // Suppress emitting message to upper layers
      break;
    default:
      break;
    }
    break;
  default:
    break;
  }

  return emitMsg;
}

bool lmcMessaging::updateFileTransfer(FileMode fileMode, FileOp fileOp, QString* lpszUserId, XmlMessage* pMessage) {
  QString fileId = pMessage->data(XN_FILEID);
  int fileType = Helper::indexOf(FileTypeNames, FT_Max, pMessage->data(XN_FILETYPE));

  bool emitMsg = false;
  for(int index = 0; index < fileList.count(); index++) {
    TransFile transFile = fileList.at(index);
    if(matchFileTransfer(transFile, fileMode, *lpszUserId, fileId)) {
      QString filePath, fileName, folderId;
      QDir cacheDir;
      XmlMessage xmlMessage;
      emitMsg = true;
      switch(fileOp) {
      case FO_Accept:
        if(fileMode == FM_Send) {
          fileName = fileList[index].name;
          filePath = fileList[index].path;
          pMessage->removeData(XN_FILEPATH);
          pMessage->addData(XN_FILEPATH, filePath);
          pMessage->removeData(XN_FILENAME);
          pMessage->addData(XN_FILENAME, fileName);
          pMessage->removeData(XN_FILESIZE);
          pMessage->addData(XN_FILESIZE, QString::number(fileList[index].size));
          switch(fileType) {
          case FT_Avatar:
          case FT_Folder:
            emitMsg = false;
            break;
          default:
            break;
          }
        } else {
          switch(fileType) {
          case FT_Normal:
            //  set valid free file name and correct path
            fileName = getFreeFileName(transFile.name);
            filePath = QDir(StdLocation::fileStorageDir()).absoluteFilePath(fileName);
            fileList[index].name = fileName;
            fileList[index].path = filePath;
            pMessage->removeData(XN_FILEPATH);
            pMessage->addData(XN_FILEPATH, filePath);
            pMessage->removeData(XN_FILENAME);
            pMessage->addData(XN_FILENAME, fileName);
            xmlMessage = pMessage->clone();
            emit messageReceived(MT_File, lpszUserId, &xmlMessage);
            break;
          case FT_Avatar:
            cacheDir = QDir(StdLocation::cacheDir());
            fileName = "avt_" + *lpszUserId + "_part.png";
            filePath = cacheDir.absoluteFilePath(fileName);
            fileList[index].name = fileName;
            fileList[index].path = filePath;
            pMessage->addData(XN_FILEPATH, filePath);
            pMessage->addData(XN_FILENAME, fileName);
            emitMsg = false;
            break;
          case FT_Folder:
            folderId = transFile.folderId;
            fileName = transFile.relPath;
            filePath = QDir(getFolderPath(folderId, *lpszUserId, FM_Receive)).absoluteFilePath(fileName);
            fileList[index].path = filePath;
            pMessage->removeData(XN_FILEPATH);
            pMessage->addData(XN_FILEPATH, filePath);
            break;
          default:
            break;
          }
        }
        break;
      case FO_Decline:
        switch(fileType) {
        case FT_Avatar:
          emitMsg = false;
        default:
          break;
        }
        fileList.removeAt(index);
        break;
      case FO_Cancel:
        fileList[index].op = fileOp;
        switch(fileType) {
        case FT_Normal:
          xmlMessage = pMessage->clone();
          emit messageReceived(MT_File, lpszUserId, &xmlMessage);
          break;
        case FT_Avatar:
        case FT_Folder:
          emitMsg = false;
        default:
          break;
        }
        fileList.removeAt(index);
        break;
      case FO_Complete:
        fileList[index].op = fileOp;
        if(fileMode == FM_Send) {
          switch(fileType) {
          case FT_Avatar:
            emitMsg = false;
          case FT_Folder:
            pMessage->addData(XN_FOLDERID, transFile.folderId);
            updateFolderTransfer(FM_Send, FO_Next, lpszUserId, pMessage);
            emitMsg = false;
            break;
          default:
            break;
          }
        } else {
          switch(fileType) {
          case FT_Avatar:
            cacheDir = QDir(StdLocation::cacheDir());
            fileName = "avt_" + *lpszUserId + ".png";
            filePath = cacheDir.absoluteFilePath(fileName);
            QFile::remove(filePath);
            QFile::rename(fileList[index].path, filePath);
            fileList[index].path = filePath;
            updateUser(MT_Avatar, *lpszUserId, filePath);
            pMessage->removeData(XN_FILEPATH);
            pMessage->addData(XN_FILEPATH, filePath);
            break;
          case FT_Folder:
            pMessage->addData(XN_FOLDERID, transFile.folderId);
            updateFolderTransfer(FM_Receive, FO_Next, lpszUserId, pMessage);
            emitMsg = false;
            break;
          default:
            break;
          }
        }
        fileList.removeAt(index);
        break;
      case FO_Error:
      case FO_Abort:
        switch(fileType) {
        case FT_Avatar:
          emitMsg = false;
        case FT_Folder:
          pMessage->addData(XN_FOLDERID, transFile.folderId);
          updateFolderTransfer((FileMode)fileMode, (FileOp)fileOp, lpszUserId, pMessage);
          emitMsg = false;
          break;
        default:
          break;
        }
        if(fileMode == FM_Send) {
          //  The file transfer cannot be removed from the list in this case
          //  because when receiver cancels, the sender gets an error first
          //  and then the cancel message.
          //  Memory drops at once: Error already closed the row, late Cancel is a no-op;
          //  payload must not pin RAM or block the cap.
          if(fileList[index].isMemory())
            fileList.removeAt(index);
        } else
          fileList.removeAt(index);
        break;
      case FO_Progress:
        fileList[index].pos = pMessage->data(XN_FILESIZE).toLongLong();
        switch(fileType) {
        case FT_Avatar:
          emitMsg = false;
          break;
        case FT_Folder:
          pMessage->addData(XN_FOLDERID, transFile.folderId);
          updateFolderTransfer((FileMode)fileMode, (FileOp)fileOp, lpszUserId, pMessage);
          emitMsg = false;
          break;
        default:
          break;
        }
        break;
      default:
        break;
      }
      break;
    }
  }

  return emitMsg;
}

QString lmcMessaging::getFreeFileName(QString fileName) {
  QString freeFileName = fileName;

  QString fileDir = StdLocation::fileStorageDir();
  QDir dir(fileDir);
  QString filePath = dir.absoluteFilePath(fileName);
  QString baseName = fileName.mid(0, fileName.lastIndexOf("."));
  QString ext = fileName.mid(fileName.lastIndexOf("."));

  int fileCount = 0;
  while(QFile::exists(filePath)) {
    fileCount++;
    freeFileName = baseName + " [" + QString::number(fileCount) + "]" + ext;
    filePath = dir.absoluteFilePath(freeFileName);
  }

  return freeFileName;
}

bool lmcMessaging::addFolderTransfer(FileMode folderMode, QString* lpszUserId, XmlMessage* pMessage) {
  int folderType = Helper::indexOf(FileTypeNames, FT_Max, pMessage->data(XN_FILETYPE));

  QString folderId;
  QFileInfo fileInfo;
  XmlMessage xmlMessage;

  bool emitMsg = true;
  QDirIterator iterator(QDir(pMessage->data(XN_FILEPATH)), QDirIterator::Subdirectories);
  switch(folderMode) {
  case FM_Send:
    folderId = Helper::getUuid();
    fileInfo.setFile(pMessage->data(XN_FILEPATH));
    folderList.append(TransFolder(folderId, *lpszUserId, fileInfo.filePath(),
                                  fileInfo.fileName(), 0, folderMode, FO_Request, (FileType)folderType, 0));
    //  fetch list of files to be sent
    while(iterator.hasNext()) {
      iterator.next();
      if(iterator.fileInfo().isFile()) {
        folderList.last().fileList.append(iterator.filePath());
        folderList.last().size += iterator.fileInfo().size();
        folderList.last().fileCount++;
      }
    }
    pMessage->addData(XN_FOLDERID, folderId);
    pMessage->addData(XN_FILEID, folderId); //  Assign the folder id to FileId field for uniformity
    pMessage->addData(XN_MODE, FileModeNames[folderMode]);
    pMessage->addData(XN_FILENAME, fileInfo.fileName());
    pMessage->addData(XN_FILESIZE, QString::number(folderList.last().size));
    pMessage->addData(XN_FILECOUNT, QString::number(folderList.last().fileCount));
    xmlMessage = pMessage->clone();
    emit messageReceived(MT_Folder, lpszUserId, &xmlMessage);
    break;
  case FM_Receive:
    folderList.append(TransFolder(pMessage->data(XN_FOLDERID), *lpszUserId, QString(),
                                  pMessage->data(XN_FILENAME), pMessage->data(XN_FILESIZE).toLongLong(),
                                  folderMode, FO_Request, (FileType)folderType, pMessage->data(XN_FILECOUNT).toInt()));
    break;
  default:
    break;
  }

  return emitMsg;
}

bool lmcMessaging::updateFolderTransfer(FileMode folderMode, FileOp folderOp, QString* lpszUserId, XmlMessage* pMessage) {
  QString folderId = pMessage->data(XN_FOLDERID);

  bool emitMsg = false;
  for(int index = 0; index < folderList.count(); index++) {
    TransFolder transFolder = folderList.at(index);
    if(transFolder.userId == *lpszUserId && transFolder.id == folderId && transFolder.mode == folderMode) {
      emitMsg = true;
      QString folderName, folderPath;
      int fileIndex;
      XmlMessage xmlMessage;
      switch(folderOp) {
      case FO_Accept:
        if(folderMode == FM_Send) {
          //  Send the first file in the list
          if(!folderList[index].fileList.isEmpty()) {
            xmlMessage.addData(XN_FOLDERID, folderList[index].id);
            xmlMessage.addData(XN_MODE, FileModeNames[FM_Send]);
            xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Folder]);
            xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
            xmlMessage.addData(XN_FILEPATH, folderList[index].fileList.first());
            sendMessage(MT_File, lpszUserId, &xmlMessage);
          }
          folderName = folderList[index].name;
          folderPath = folderList[index].path;
          pMessage->removeData(XN_FILEPATH);
          pMessage->addData(XN_FILEPATH, folderPath);
          pMessage->removeData(XN_FILENAME);
          pMessage->addData(XN_FILENAME, folderName);
        } else {
          //  set valid free folder name and correct path
          folderName = getFreeFolderName(transFolder.name);
          folderPath = StdLocation::fileStorageDir() + "/" + folderName;
          folderList[index].name = folderName;
          folderList[index].path = folderPath;
          folderList[index].currentFile = pMessage->data(XN_FILEID);
          pMessage->removeData(XN_FILEPATH);
          pMessage->addData(XN_FILEPATH, folderPath);
          pMessage->removeData(XN_FILENAME);
          pMessage->addData(XN_FILENAME, folderName);
          QDir().mkpath(folderPath);
          xmlMessage = pMessage->clone();
          emit messageReceived(MT_Folder, lpszUserId, &xmlMessage);
        }
        folderList[index].lastUpdated = QDateTime::currentDateTime();
        break;
      case FO_Decline:
        folderList.removeAt(index);
        break;
      case FO_Cancel:
        xmlMessage = pMessage->clone();
        xmlMessage.addData(XN_FILEID, transFolder.currentFile);
        emit messageReceived(MT_File, lpszUserId, &xmlMessage);
        sendMessage(MT_File, lpszUserId, &xmlMessage);
        folderList.removeAt(index);
        break;
      case FO_Complete: //  This will never be executed
        folderList.removeAt(index);
        break;
      case FO_Error:
      case FO_Abort:
        pMessage->removeData(XN_FILEID);
        pMessage->addData(XN_FILEID, pMessage->data(XN_FOLDERID));
        emit messageReceived(MT_Folder, lpszUserId, pMessage);
        if(folderMode == FM_Send) {
          //  Cannot be removed, same reason as file transfer
        } else
          folderList.removeAt(index);
        break;
      case FO_Progress:
        pMessage->removeData(XN_FILEID);
        pMessage->addData(XN_FILEID, pMessage->data(XN_FOLDERID));
        folderList[index].filePos = pMessage->data(XN_FILESIZE).toLongLong();
        pMessage->removeData(XN_FILESIZE);
        pMessage->addData(XN_FILESIZE, QString::number(folderList[index].pos + folderList[index].filePos));
        emit messageReceived(MT_Folder, lpszUserId, pMessage);
        folderList[index].lastUpdated = QDateTime::currentDateTime();
        break;
      case FO_Init:
        folderList[index].currentFile = pMessage->data(XN_FILEID);
        break;
      case FO_Next:
        fileIndex = ++folderList[index].fileIndex;
        pMessage->removeData(XN_FILEID);
        pMessage->addData(XN_FILEID, pMessage->data(XN_FOLDERID));
        if(fileIndex < folderList[index].fileCount) {
          if(folderMode == FM_Send) {
            xmlMessage.addData(XN_FOLDERID, folderList[index].id);
            xmlMessage.addData(XN_MODE, FileModeNames[FM_Send]);
            xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Folder]);
            xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
            xmlMessage.addData(XN_FILEPATH, folderList[index].fileList.at(fileIndex));
            sendMessage(MT_File, lpszUserId, &xmlMessage);
          }
          folderList[index].pos += QFileInfo(pMessage->data(XN_FILEPATH)).size();
          //  If the files are small, the progress timer will not have time to trigger since
          //  the file transfer will be completed within its timeout period. In such cases
          //  we manually emit a progress message if a progress update has not been sent for
          //  more than 1 second (the timeout period).
          if(folderList[index].lastUpdated.msecsTo(QDateTime::currentDateTime()) > PROGRESS_TIMEOUT) {
            pMessage->removeData(XN_FILEOP);
            pMessage->addData(XN_FILEOP, FileOpNames[FO_Progress]);
            pMessage->removeData(XN_FILESIZE);
            pMessage->addData(XN_FILESIZE, QString::number(folderList[index].pos));
            emit messageReceived(MT_Folder, lpszUserId, pMessage);
            folderList[index].lastUpdated = QDateTime::currentDateTime();
          }
        } else {
          pMessage->removeData(XN_FILEPATH);
          pMessage->addData(XN_FILEPATH, folderList[index].path);
          folderList[index].op = FO_Complete;
          emit messageReceived(MT_Folder, lpszUserId, pMessage);
          folderList.removeAt(index);
        }
        break;
      default:
        break;
      }
      break;
    }
  }

  return emitMsg;
}

QString lmcMessaging::getFreeFolderName(QString folderName) {
  QString freeFolderName = folderName;

  QString fileDir = StdLocation::fileStorageDir();
  QDir dir(fileDir + "/" + folderName);

  int fileCount = 0;
  while(dir.exists()) {
    fileCount++;
    freeFolderName = folderName + " [" + QString::number(fileCount) + "]";
    dir.setPath(fileDir + "/" + freeFolderName);
  }

  return freeFolderName;
}

QString lmcMessaging::getFolderPath(QString folderId, QString userId, FileMode mode) {
  for(int index = 0; index < folderList.count(); index++) {
    if(folderList[index].id == folderId && folderList[index].userId == userId && folderList[index].mode == mode)
      return folderList[index].path;
  }

  return QString();
}
