// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// /config= import covers Appearance/IconPack (the iconpacks E2E suite
// restarts the app per pack through it).
#include <QtTest>

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>

#include "core/settings.h"

class TstSettings : public QObject {
  Q_OBJECT

  QTemporaryDir m_store;
  bool m_hadXdgData = false;
  QByteArray m_oldXdgData;

private slots:
  void initTestCase();
  void cleanupTestCase();
  void iconPackImportsFromConfig();
  void iconPackMissingKeepsDefault();
};

bool writeSeed(const QString& path, const char* body) {
  QFile file(path);
  if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
    return false;
  file.write(body);
  file.close();
  return true;
}

void TstSettings::initTestCase() {
  //  Redirect the UserScope IniFormat store before any QSettings exists,
  //  so loadFromConfig never touches the real home (all legs).
  QVERIFY(m_store.isValid());
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_store.path());
  //  Group-file migration (settings.cpp <1.2.25) writes to
  //  AppLocalDataLocation, outside QSettings::setPath: point it at the
  //  temp store on Unix (ignored on Windows/macOS, CI-only there).
  //  Version stays 0.0.0 like the production seeds, so the test covers
  //  the same migration+import path the E2E relies on.
  m_hadXdgData = qEnvironmentVariableIsSet("XDG_DATA_HOME");
  m_oldXdgData = qgetenv("XDG_DATA_HOME");
  qputenv("XDG_DATA_HOME", m_store.path().toUtf8());
}

void TstSettings::cleanupTestCase() {
  if(m_hadXdgData)
    qputenv("XDG_DATA_HOME", m_oldXdgData);
  else
    qunsetenv("XDG_DATA_HOME");
}

void TstSettings::iconPackImportsFromConfig() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString src = dir.path() + QStringLiteral("/seed.ini");
  QVERIFY(writeSeed(src,
                    "[General]\nAutoShow=true\n\n[Application]\nVersion=0.0.0\n\n"
                    "[User]\nName=E2E Tester\n\n[Appearance]\nIconPack=papirus\n"));

  lmcSettings settings;
  settings.clear();
  QVERIFY(settings.loadFromConfig(src));
  QCOMPARE(settings.value(IDS_ICONPACK, IDS_ICONPACK_VAL).toString(),
           QStringLiteral("papirus"));
  QCOMPARE(settings.value(IDS_USERNAME, IDS_USERNAME_VAL).toString(),
           QStringLiteral("E2E Tester"));
}

void TstSettings::iconPackMissingKeepsDefault() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString src = dir.path() + QStringLiteral("/seed.ini");
  QVERIFY(writeSeed(src, "[General]\nAutoShow=true\n\n[Application]\nVersion=0.0.0\n\n[User]\nName=E2E Tester\n"));

  lmcSettings settings;
  settings.clear();
  QVERIFY(settings.loadFromConfig(src));
  QCOMPARE(settings.value(IDS_ICONPACK, IDS_ICONPACK_VAL).toString(),
           QStringLiteral("default"));
}

QTEST_MAIN(TstSettings)
#include "tst_settings.moc"
