// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>

#include <QDir>
#include <QFile>
#include <QPixmap>
#include <QTemporaryDir>

#include "core/iconprovider.h"

class TstIconProvider : public QObject {
  Q_OBJECT

private slots:
  void init();
  void cleanup();
  void builtinResolves();
  void svgExistenceOrderWinsOverPng();
  void brokenSvgFallsBackToPng();
  void userWinsOverBuiltin();
  void missingFallsBack();
};

void TstIconProvider::init() {
  IconProvider::resetSearchPaths();
}

void TstIconProvider::cleanup() {
  IconProvider::resetSearchPaths();
}

void TstIconProvider::builtinResolves() {
  //  Builtin png/ico set.
  const QString sendPath = IconProvider::resolvedPath(QStringLiteral("action.send"));
  QVERIFY2(!sendPath.isEmpty(), "action.send missing");
  QVERIFY(sendPath.endsWith(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(QStringLiteral("action.send")).isNull());

  QVERIFY(!IconProvider::resolvedPath(QStringLiteral("status.online")).isEmpty());
  QVERIFY(!IconProvider::icon(QStringLiteral("status.online")).isNull());

  //  .ico layers intact.
  const QString windowPath = IconProvider::resolvedPath(QStringLiteral("window.online"));
  QVERIFY2(!windowPath.isEmpty(), "window.online missing");
  QVERIFY(windowPath.endsWith(QStringLiteral("window.online.ico")));
  QVERIFY(!IconProvider::icon(QStringLiteral("window.online")).isNull());
}

void TstIconProvider::svgExistenceOrderWinsOverPng() {
  //  Existence order only, no render check; fallback is covered below.
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QFile svg(dir.filePath(QStringLiteral("action.send.svg")));
  QVERIFY(svg.open(QIODevice::WriteOnly));
  svg.write("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\"></svg>");
  svg.close();
  QPixmap pm(16, 16);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  IconProvider::setSearchPaths({dir.path()});
  QCOMPARE(IconProvider::resolvedPath(QStringLiteral("action.send")),
           dir.filePath(QStringLiteral("action.send.svg")));
}

void TstIconProvider::brokenSvgFallsBackToPng() {
  //  Broken svg falls back to png, null is not cached.
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QFile svg(dir.filePath(QStringLiteral("action.send.svg")));
  QVERIFY(svg.open(QIODevice::WriteOnly));
  svg.write("not an svg");
  svg.close();
  //  resolvedPath still prefers svg by order.
  IconProvider::setSearchPaths({dir.path()});
  QCOMPARE(IconProvider::resolvedPath(QStringLiteral("action.send")),
           dir.filePath(QStringLiteral("action.send.svg")));
  QVERIFY(IconProvider::icon(QStringLiteral("action.send")).isNull());

  //  Adding png recovers without reset.
  QPixmap pm(16, 16);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));
  QVERIFY(!IconProvider::icon(QStringLiteral("action.send")).isNull());
}

void TstIconProvider::userWinsOverBuiltin() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QPixmap pm(16, 16);
  pm.fill(Qt::green);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  IconProvider::setSearchPaths({dir.path(), QStringLiteral(":/icons/default")});
  QCOMPARE(IconProvider::resolvedPath(QStringLiteral("action.send")),
           dir.filePath(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(QStringLiteral("action.send")).isNull());
}

void TstIconProvider::missingFallsBack() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  IconProvider::setSearchPaths({dir.path()});
  QVERIFY(IconProvider::resolvedPath(QStringLiteral("no.such.id")).isEmpty());
  QVERIFY(IconProvider::icon(QStringLiteral("no.such.id")).isNull());
}

QTEST_MAIN(TstIconProvider)
#include "tst_iconprovider.moc"
