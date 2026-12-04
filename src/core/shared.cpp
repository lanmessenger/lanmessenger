// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "shared.h"
#ifdef Q_OS_WIN
#include <Windows.h>
#include <lmcons.h>
#else
#include <stdlib.h>
#endif
#include <QStringList>
#include <QFile>
#include <QStringConverter>
#include <QApplication>
#include <QPalette>

int Helper::indexOf(const QString array[], int size, const QString& value) {
  for(int index = 0; index < size; index++) {
    if(value == array[index])
      return index;
  }

  return -1;
}

int Helper::statusIndexFromCode(QString status) {
  for(int index = 0; index < ST_COUNT; index++)
    if(statusCode[index].compare(status) == 0)
      return index;
  return -1;
}

QString Helper::formatSize(qint64 size) {
  qint64 gb = 1073741824;
  qint64 mb = 1048576;
  qint64 kb = 1024;

  if(size > gb)
    return QString("%1 GB").arg((double)size / gb, 0, 'f', 2);
  else if(size > mb)
    return QString("%1 MB").arg((double)size / mb, 0, 'f', 2);
  else if(size > kb)
    return QString("%1 KB").arg((double)size / kb, 0, 'f', 2);
  else
    return QString("%1 bytes").arg(size);
}

QString Helper::getUuid(void) {
  QString Uuid = QUuid::createUuid().toString();
  Uuid = Uuid.remove("{").remove("}").remove("-");
  return Uuid;
}

QString Helper::getLogonName(void) {
  // Test hook for the mock stand (tools/lmm): per-process identity on
  // platforms where the logon name cannot be overridden per process
  // (Windows GetUserName reads the token, not the environment, so all
  // workers would share one userId). Unset in production, no behavior change.
  const QString forced = QString::fromLocal8Bit(qgetenv("LMC_LOGON_NAME"));
  if(!forced.isEmpty())
    return forced;
#if defined Q_OS_WIN //	if platform is Windows
  TCHAR szUserName[UNLEN + 1];
  DWORD nSize = sizeof(szUserName);
  GetUserName(szUserName, &nSize);
  return QString::fromStdWString(szUserName);
#else // this code should work for MAC and Linux
  char* szUserName;
  szUserName = getenv("USER");
  if(szUserName)
    return QString::fromLatin1(szUserName);
#endif

  return QString();
}

QString Helper::getHostName(void) {
  return QHostInfo::localHostName();
}

QString Helper::getOSName(void) {
#if defined Q_OS_WIN
  return "Windows";
#elif defined Q_OS_MAC
  return "Mac OS X";
#elif defined Q_OS_LINUX
  return "Linux/X11";
#else
  return "Unknown";
#endif
}

QString Helper::escapeDelimiter(QString* lpszData) {
  return lpszData->replace(DELIMITER, DELIMITER_ESC, Qt::CaseSensitive);
}

QString Helper::unescapeDelimiter(QString* lpszData) {
  return lpszData->replace(DELIMITER_ESC, DELIMITER, Qt::CaseSensitive);
}

//	Returns:
//	<0 if version 1 is older
//	>0 if version 1 is newer
//	0 if both versions are same
int Helper::compareVersions(const QString& version1, const QString& version2) {
  QStringList v1 = version1.split(".", Qt::SkipEmptyParts);
  QStringList v2 = version2.split(".", Qt::SkipEmptyParts);

  //	Compare component-wise; missing trailing parts count as 0, so
  //	1.2 == 1.2.0 and 1.2.3.4 > 1.2.3. Tolerates short/empty/garbage
  //	(e.g. a captive portal answering instead of the version endpoint).
  const int count = qMax(v1.size(), v2.size());
  while(v1.size() < count)
    v1.append(QStringLiteral("0"));
  while(v2.size() < count)
    v2.append(QStringLiteral("0"));

  for(int index = 0; index < count; index++) {
    int comp = v1[index].toInt() - v2[index].toInt();
    if(comp != 0)
      return comp;
  }

  return 0;
}

QString Helper::boolToString(bool value) {
  return value ? LMC_TRUE : LMC_FALSE;
}

bool Helper::stringToBool(const QString& value) {
  return value.compare(LMC_TRUE) == 0 ? true : false;
}

//	Function that copies content of source to destination
//	Destination file will be overwritten
//	Supports only small files
bool Helper::copyFile(const QString& source, const QString& destination) {
  QFile srcFile(source);
  if(!srcFile.open(QIODevice::ReadOnly))
    return false;

  QByteArray data = srcFile.readAll();
  srcFile.close();

  QFile destFile(destination);
  if(!destFile.open(QIODevice::WriteOnly))
    return false;

  destFile.write(data);
  destFile.close();

  return true;
}

void Helper::setUtf8Stream(QTextStream& stream) {
  stream.setEncoding(QStringConverter::Utf8);
}

bool Helper::systemIsDark(void) {
  //  No app (headless tools/tests): light.
  return qApp != nullptr && qApp->palette().window().color().lightness() < 128;
}
