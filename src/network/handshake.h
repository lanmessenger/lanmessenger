// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

//	TCP socket handshake ("MSG"+userId, "FILE"+fileId+userId).
//	Sender emits it as a single write and waits for a reply, so the
//	receiver reassembles by quiet period: no length prefix on the wire.
//	Bytes are the sender's local encoding: cross-locale peers with
//	non-ASCII logons are outside the protocol's guarantees.
namespace lmcHandshake {
inline constexpr char MsgTag[] = "MSG";
inline constexpr char FileTag[] = "FILE";
inline constexpr int MsgTagLen = 3;
inline constexpr int FileTagLen = 4;
inline constexpr int FileIdLen = 32; // getUuid() without braces/dashes
inline constexpr int FileHandshakeFixedLen = FileTagLen + FileIdLen;
inline constexpr int MinTagLen = MsgTagLen;  // bytes to identify the tag
inline constexpr int MaxHandshakeLen = 2048; // base + 256-char logon in any locale, with margin
inline constexpr int HandshakeQuietMs = 100; // reassemble window for split TCP segments
//	Quiet is a heuristic, not a guarantee: a pause longer than the window
//	mid-handshake still yields a truncated userId. Fine on LAN; a length
//	prefix would fix it for good.
inline constexpr int HandshakeTimeoutMs = 5000; // drop half-open handshakes

enum class HandshakeType {
  NeedMore,
  Msg,
  File,
  Invalid
};

struct Handshake {
  HandshakeType type = HandshakeType::Invalid;
  QString fileId;
  QString userId;
};

inline Handshake parseHandshake(const QByteArray& buffer) {
  if(buffer.size() < MinTagLen) {
    //	First byte decides: only a tag prefix may grow into a handshake.
    if(QByteArray(FileTag).startsWith(buffer) || QByteArray(MsgTag).startsWith(buffer))
      return {HandshakeType::NeedMore, {}, {}};
    return {HandshakeType::Invalid, {}, {}};
  }
  if(buffer.size() > MaxHandshakeLen)
    return {HandshakeType::Invalid, {}, {}};
  if(buffer.startsWith(FileTag)) {
    //	Fixed part without userId may still be a split: only the deadline drops it.
    if(buffer.size() <= FileHandshakeFixedLen)
      return {HandshakeType::NeedMore, {}, {}};
    return {HandshakeType::File, QString::fromLocal8Bit(buffer.mid(FileTagLen, FileIdLen)),
            QString::fromLocal8Bit(buffer.mid(FileHandshakeFixedLen))};
  }
  if(buffer.startsWith(MsgTag)) {
    //	Bare tag may still be a split: only the deadline drops it.
    if(buffer.size() <= MsgTagLen)
      return {HandshakeType::NeedMore, {}, {}};
    return {HandshakeType::Msg, {}, QString::fromLocal8Bit(buffer.mid(MsgTagLen))};
  }
  //	Strict tag prefix ("FIL"): first segment of a split write, wait.
  if(QByteArray(FileTag).startsWith(buffer) || QByteArray(MsgTag).startsWith(buffer))
    return {HandshakeType::NeedMore, {}, {}};
  return {HandshakeType::Invalid, {}, {}};
}

inline QByteArray buildMsgHandshake(const QString& localId) {
  QByteArray data = localId.toLocal8Bit();
  data.prepend(MsgTag);
  return data;
}

inline QByteArray buildFileHandshake(const QString& fileId, const QString& localId) {
  Q_ASSERT(fileId.toLocal8Bit().size() == FileIdLen); // parser slices bytes, not chars
  QByteArray data = fileId.toLocal8Bit();
  data.append(localId.toLocal8Bit());
  data.prepend(FileTag);
  return data;
}

inline QString makeUserId(const QString& baseId, const QString& logonName) {
  QString userId = baseId;
  userId.append(logonName);
  userId.remove(QLatin1Char(':'));
  return userId;
}
} // namespace lmcHandshake
