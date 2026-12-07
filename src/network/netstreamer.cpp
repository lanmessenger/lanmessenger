// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include <QDir>
#include <QFileInfo>
#include <QDataStream>
#include <QTcpSocket>
#include <QTimer>
#include <QFile>
#include <QBuffer>
#include <utility>
#include "core/lmccategories.h"
#include "netstreamer.h"
#include "handshake.h"

const qint64 bufferSize = 65535;

/****************************************************************************
** Class: FileSender
** Description: Handles sending files.
****************************************************************************/
FileSender::FileSender(void) {
}

FileSender::FileSender(QString szId, QString szLocalId, QString szPeerId, QString szFilePath,
                       QString szFileName, qint64 nFileSize, QString szAddress, int nPort, FileType nType) {
  id = szId;
  localId = szLocalId;
  peerId = szPeerId;
  filePath = szFilePath;
  fileName = szFileName;
  fileSize = nFileSize;
  address = szAddress;
  port = nPort;
  active = false;
  finishing = false;
  mile = fileSize / 36;
  milestone = mile;
  isMemory = false;
  type = nType;
}

FileSender::FileSender(QString szId, QString szLocalId, QString szPeerId, QString szFileName,
                       QByteArray data, QString szAddress, int nPort, FileType nType) {
  id = szId;
  localId = szLocalId;
  peerId = szPeerId;
  filePath = szFileName;
  fileName = szFileName;
  memoryData = std::move(data);
  fileSize = memoryData.size();
  address = szAddress;
  port = nPort;
  active = false;
  finishing = false;
  mile = fileSize / 36;
  milestone = mile;
  isMemory = true;
  type = nType;
}

FileSender::~FileSender(void) {
  if(device) {
    delete device;
    device = nullptr;
    fileDevice = nullptr;
    memDevice = nullptr;
  }
}

void FileSender::init(void) {
  socket = new QTcpSocket(this);
  connect(socket, &QAbstractSocket::connected, this, &FileSender::connected);
  connect(socket, &QAbstractSocket::disconnected, this, &FileSender::disconnected);
  connect(socket, &QIODevice::readyRead, this, &FileSender::readyRead);
  connect(socket, &QIODevice::bytesWritten, this, &FileSender::bytesWritten);
  connect(socket, &QAbstractSocket::errorOccurred, this, &FileSender::socketError);

  QHostAddress hostAddress(address);
  socket->connectToHost(hostAddress, port);
}

void FileSender::stop(void) {
  active = false;
  finishing = false;

  if(timer)
    timer->stop();
  if(device && device->isOpen())
    device->close();
  if(socket && socket->isOpen())
    socket->close();
}

void FileSender::connected(void) {
  QByteArray data = lmcHandshake::buildFileHandshake(id, localId);
  //	send an id message and then wait for a START message
  //	from receiver, which will trigger readyRead signal
  socket->write(data);
}

void FileSender::disconnected(void) {
  if(finishing) {
    finishing = false;
    //  Graceful close hands every byte to the OS in order, but it cannot
    //  prove delivery to the peer app (that is the receiver's FO_Complete).
    //  A break during the drain must not report success.
    if(socket->error() == QAbstractSocket::UnknownSocketError) {
      emit progressUpdated(FM_Send, FO_Complete, type, &id, &peerId, &filePath);
    } else {
      QString data;
      emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
    }
    return;
  }

  if(active) {
    active = false;
    if(timer)
      timer->stop();
    QString data;
    emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
  }
}

void FileSender::socketError(QAbstractSocket::SocketError error) {
  if(active || finishing)
    return;
  qCWarning(lmcNetTcp(), "File send connection error %d for %s to user %s",
            static_cast<int>(error), qPrintable(id), qPrintable(peerId));
  QString data;
  emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
}

void FileSender::readyRead(void) {
  if(active || finishing || (device && device->isOpen()))
    return;
  sendFile();
}

void FileSender::timer_timeout(void) {
  if(!active)
    return;

  QString transferred = QString::number(device ? device->pos() : 0);
  emit progressUpdated(FM_Send, FO_Progress, type, &id, &peerId, &transferred);
}

void FileSender::bytesWritten(qint64 bytes) {
  Q_UNUSED(bytes);

  if(!active)
    return;

  qint64 unsentBytes = fileSize - (device ? device->pos() : fileSize);

  if(unsentBytes <= 0) {
    active = false;
    finishing = true;
    if(device)
      device->close();
    socket->disconnectFromHost();
    return;
  }

  qint64 bytesToSend = (bufferSize < unsentBytes) ? bufferSize : unsentBytes;
  qint64 bytesRead = device->read(buffer.data(), bytesToSend);
  if(bytesRead <= 0) {
    active = false;
    if(timer)
      timer->stop();
    if(device)
      device->close();
    socket->close();
    QString data;
    emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
    return;
  }
  socket->write(buffer.constData(), bytesRead);
}

void FileSender::sendFile(void) {
  if(active || finishing || (device && device->isOpen()))
    return;
  if(timer) {
    timer->stop();
    timer->deleteLater();
    timer = nullptr;
  }
  if(device) {
    device->deleteLater();
    device = nullptr;
    fileDevice = nullptr;
    memDevice = nullptr;
  }
  if(fileSize == 0) {
    if(socket->state() != QAbstractSocket::ConnectedState) {
      QString data;
      emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
      return;
    }
    if(!isMemory && !QFile::exists(filePath)) {
      socket->close();
      QString data;
      emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
      return;
    }
    finishing = true;
    socket->disconnectFromHost();
    return;
  }
  if(isMemory) {
    memDevice = new QBuffer(&memoryData, this);
    device = memDevice;
  } else {
    fileDevice = new QFile(filePath, this);
    device = fileDevice;
  }

  if(device->open(QIODevice::ReadOnly)) {
    buffer.resize(bufferSize);
    active = true;

    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &FileSender::timer_timeout);
    timer->start(PROGRESS_TIMEOUT);

    qint64 unsentBytes = fileSize - device->pos();
    qint64 bytesToSend = (bufferSize < unsentBytes) ? bufferSize : unsentBytes;
    qint64 bytesRead = device->read(buffer.data(), bytesToSend);
    if(bytesRead <= 0) {
      active = false;
      if(timer)
        timer->stop();
      device->close();
      socket->close();
      QString data;
      emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
      return;
    }
    socket->write(buffer.constData(), bytesRead);
  } else {
    socket->close();
    QString data;
    emit progressUpdated(FM_Send, FO_Error, type, &id, &peerId, &data);
    device->deleteLater();
    device = nullptr;
    fileDevice = nullptr;
    memDevice = nullptr;
  }
}


/****************************************************************************
** Class: FileReceiver
** Description: Handles receiving files.
****************************************************************************/
FileReceiver::FileReceiver(void) {
}

FileReceiver::FileReceiver(QString szId, QString szPeerId, QString szFilePath, QString szFileName,
                           qint64 nFileSize, QString szAddress, int nPort, FileType nType) {
  id = szId;
  peerId = szPeerId;
  filePath = szFilePath;
  fileName = szFileName;
  fileSize = nFileSize;
  address = szAddress;
  port = nPort;
  active = false;
  mile = fileSize / 36;
  milestone = mile;
  type = nType;
  lastPosition = 0;
  numTimeOuts = 0;
}

FileReceiver::~FileReceiver(void) {
}

void FileReceiver::init(QTcpSocket* socket) {
  if(this->socket && (active || this->socket->state() == QAbstractSocket::ConnectedState)) {
    qCWarning(lmcNetTcp(), "Duplicate file receive for %s from user %s suppressed",
              qPrintable(id), qPrintable(peerId));
    socket->abort();
    socket->deleteLater();
    return;
  }
  if(this->socket) {
    disconnect(this->socket, nullptr, this, nullptr);
    this->socket->deleteLater();
    this->socket = nullptr;
  }
  if(fileSize < 0) {
    qCWarning(lmcNetTcp(), "File receive with negative size for %s from user %s rejected",
              qPrintable(id), qPrintable(peerId));
    socket->abort();
    socket->deleteLater();
    QString data;
    emit progressUpdated(FM_Receive, FO_Error, type, &id, &peerId, &data);
    return;
  }
  this->socket = socket;
  //	Same as MsgStream::init: server-owned socket dies with the receiver.
  socket->setParent(this);
  connect(socket, &QAbstractSocket::disconnected, this, &FileReceiver::disconnected);
  connect(this->socket, &QIODevice::readyRead, this, &FileReceiver::readyRead);

  receiveFile();
  //	now send a START message to sender
  socket->write("START");
}

void FileReceiver::stop(void) {
  bool deleteFile = false;

  active = false;

  if(timer)
    timer->stop();
  if(file && file->isOpen()) {
    deleteFile = (file->pos() < fileSize);
    file->close();
  }
  if(socket && socket->isOpen())
    socket->close();

  if(deleteFile)
    QFile::remove(filePath);
}

void FileReceiver::disconnected(void) {
  if(!active || !file)
    return;
  active = false;
  if(timer)
    timer->stop();
  if(fileSize >= 0 && file->pos() >= fileSize) {
    if(file->isOpen())
      file->close();
    emit progressUpdated(FM_Receive, FO_Complete, type, &id, &peerId, &filePath);
    return;
  }
  QString data;
  if(file->isOpen())
    file->close();
  QFile::remove(filePath);
  emit progressUpdated(FM_Receive, FO_Error, type, &id, &peerId, &data);
}

void FileReceiver::readyRead(void) {
  if(!active)
    return;

  //	Drain everything available: several chunks may arrive between event
  //	loop turns, but Qt emits readyRead only once for them. Reading a
  //	single chunk per signal leaves the tail buffered with no new signal
  //	to wake us, stalling the transfer short of fileSize.
  while(socket->bytesAvailable() > 0) {
    qint64 bytesReceived = socket->read(buffer.data(), bufferSize);
    if(bytesReceived <= 0)
      break;
    if(file->write(buffer.constData(), bytesReceived) < 0) {
      active = false;
      file->close();
      QFile::remove(filePath); // as in stop(): no partial file left
      socket->close();
      QString data;
      emit progressUpdated(FM_Receive, FO_Error, type, &id, &peerId, &data);
      return;
    }

    qint64 unreceivedBytes = fileSize - file->pos();
    if(unreceivedBytes <= 0) {
      active = false;
      file->close();
      socket->close();
      emit progressUpdated(FM_Receive, FO_Complete, type, &id, &peerId, &filePath);
      return;
    }
  }

  //	if(file->pos() > milestone) {
  //		QString transferred = QString::number(file->pos());
  //		emit progressUpdated(FM_Receive, FO_Progress, type, &id, &peerId, &transferred);
  //		milestone += mile;
  //	}
}

void FileReceiver::timer_timeout(void) {
  if(!active)
    return;

  if(lastPosition < file->pos()) {
    lastPosition = file->pos();
    numTimeOuts = 0;
  } else {
    numTimeOuts++;
    if(numTimeOuts > 20) {
      QString data;
      emit progressUpdated(FM_Receive, FO_Error, type, &id, &peerId, &data);
      stop();
      return;
    }
  }

  QString transferred = QString::number(file->pos());
  emit progressUpdated(FM_Receive, FO_Progress, type, &id, &peerId, &transferred);
}

void FileReceiver::receiveFile(void) {
  QDir dir = QFileInfo(filePath).dir();
  if(!dir.exists())
    dir.mkpath(dir.absolutePath());

  if(file) {
    if(file->isOpen())
      file->close();
    file->deleteLater();
    file = nullptr;
  }
  file = new QFile(filePath, this);

  if(file->open(QIODevice::WriteOnly)) {
    buffer.resize(bufferSize);
    active = true;

    if(timer) {
      timer->stop();
      timer->deleteLater();
      timer = nullptr;
    }
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &FileReceiver::timer_timeout);
    timer->start(PROGRESS_TIMEOUT);
  } else {
    socket->close();
    emit progressUpdated(FM_Receive, FO_Error, type, &id, &peerId, &filePath);
  }
}


/****************************************************************************
** Class: MsgStream
** Description: Handles transmission and reception of TCP streaming messages.
****************************************************************************/
MsgStream::MsgStream(void) {
  socket = NULL;
  reading = false;
}

MsgStream::MsgStream(QString szLocalId, QString szPeerId, QString szPeerAddress, int nPort) {
  localId = szLocalId;
  peerId = szPeerId;
  peerAddress = szPeerAddress;
  port = nPort;
  socket = NULL;
  reading = false;
  outDataLen = 0;
  inDataLen = 0;
}

MsgStream::~MsgStream(void) {
}

void MsgStream::init(void) {
  socket = new QTcpSocket(this);
  connect(socket, &QAbstractSocket::connected, this, &MsgStream::connected);
  connect(socket, &QAbstractSocket::disconnected, this, &MsgStream::disconnected);
  connect(socket, &QAbstractSocket::errorOccurred, this, &MsgStream::socketError);
  connect(socket, &QIODevice::readyRead, this, &MsgStream::readyRead);
  connect(socket, &QIODevice::bytesWritten, this, &MsgStream::bytesWritten);

  QHostAddress hostAddress(peerAddress);
  socket->connectToHost(hostAddress, port);
}

void MsgStream::init(QTcpSocket* socket) {
  this->socket = socket;
  //	Reparent: server-owned accepted sockets must die with the stream,
  //	or every incoming reconnect leaks a QObject until process exit.
  socket->setParent(this);
  connect(socket, &QAbstractSocket::disconnected, this, &MsgStream::disconnected);
  connect(socket, &QAbstractSocket::errorOccurred, this, &MsgStream::socketError);
  connect(this->socket, &QIODevice::readyRead, this, &MsgStream::readyRead);
  connect(socket, &QIODevice::bytesWritten, this, &MsgStream::bytesWritten);
}

void MsgStream::stop(void) {
  //	Graceful FIN: the peer keeps bytes already delivered but not yet
  //	read. abort() would RST them away and drop the tail of a burst.
  if(socket && socket->isOpen())
    socket->close();
}

bool MsgStream::isConnected(void) const {
  return socket && socket->state() == QAbstractSocket::ConnectedState;
}

bool MsgStream::isConnecting(void) const {
  return socket && (socket->state() == QAbstractSocket::ConnectingState ||
                    socket->state() == QAbstractSocket::HostLookupState);
}

void MsgStream::sendMessage(QByteArray& data) {
  qint32 dataLen = sizeof(quint32) + data.length();
  outDataLen += dataLen;
  outData.resize(dataLen);

  QDataStream stream(&outData, QIODevice::WriteOnly);
  stream.setVersion(QDataStream::Qt_5_15);
  stream << (quint32)data.length();
  stream.writeRawData(data.data(), data.length());

  qint64 numBytesWritten = socket->write(outData);
  if(numBytesWritten < 0)
    qCCritical(lmcNet(), "Socket write failed");
}

void MsgStream::connected(void) {
  outData = lmcHandshake::buildMsgHandshake(localId);
  outDataLen = outData.length();

  //	send an id message and then wait for public key message
  //	from receiver, which will trigger readyRead signal
  qint64 numBytesWritten = socket->write(outData);
  if(numBytesWritten < 0)
    qCCritical(lmcNet(), "Socket write failed");
}

void MsgStream::disconnected(void) {
  emit connectionLost(&peerId);
}

//	Failed dials never emit disconnected, only errorOccurred.
void MsgStream::socketError(QAbstractSocket::SocketError) {
  if(socket && socket->state() != QAbstractSocket::UnconnectedState)
    return;
  emit connectionLost(&peerId);
}

void MsgStream::readyRead(void) {
  qint64 available = socket->bytesAvailable();
  while(available > 0) {
    if(!reading) {
      reading = true;
      QByteArray len = socket->read(4);
      QDataStream stream(len);
      stream.setVersion(QDataStream::Qt_5_15);
      stream >> inDataLen;
      inData.clear();
      QByteArray data = socket->read(inDataLen);
      inData.append(data);
      inDataLen -= data.length();
      available -= (sizeof(quint32) + data.length());
      if(inDataLen == 0) {
        reading = false;
        emit messageReceived(&peerId, &peerAddress, inData);
      }
    } else {
      QByteArray data = socket->read(inDataLen);
      inData.append(data);
      inDataLen -= data.length();
      available -= data.length();
      if(inDataLen == 0) {
        reading = false;
        emit messageReceived(&peerId, &peerAddress, inData);
      }
    }
  }
}

void MsgStream::bytesWritten(qint64 bytes) {
  outDataLen -= bytes;
  if(outDataLen == 0)
    return;

  if(outDataLen > 0)
    qCWarning(lmcNet(), "Socket write operation not completed");
  if(outDataLen < 0)
    qCWarning(lmcNet(), "Socket write overrun");

  //	TODO: handle situation when entire message is not written to stream in one write operation
  //	The following code is not functional currently, hence commented out.
  /*outData = outData.mid(outDataLen);
	socket->write(outData);*/
}
