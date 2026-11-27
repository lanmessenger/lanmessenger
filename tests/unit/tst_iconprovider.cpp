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
  void packsScan();
  void packDisplayNames();
  void unknownPackFallsBackToDefault();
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
  const QString sendPath = IconProvider::resolvedPath(IconId::Send);
  QVERIFY2(!sendPath.isEmpty(), "Send missing");
  QVERIFY(sendPath.endsWith(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());

  QVERIFY(!IconProvider::resolvedPath(IconId::StatusOnline).isEmpty());
  QVERIFY(!IconProvider::icon(IconId::StatusOnline).isNull());

  //  .ico layers intact.
  const QString windowPath = IconProvider::resolvedPath(IconId::WindowOnline);
  QVERIFY2(!windowPath.isEmpty(), "WindowOnline missing");
  QVERIFY(windowPath.endsWith(QStringLiteral("window.online.ico")));
  QVERIFY(!IconProvider::icon(IconId::WindowOnline).isNull());
}

void TstIconProvider::packsScan() {
  const QStringList packs = IconProvider::availablePacks();
  QVERIFY(packs.contains(QStringLiteral("default")));
  QVERIFY(packs.contains(QStringLiteral("papirus")));
  QVERIFY(packs.contains(QStringLiteral("papirus-color")));
  QCOMPARE(packs.first(), QStringLiteral("default"));
}

void TstIconProvider::packDisplayNames() {
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("default")), QStringLiteral("Default"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("papirus")), QStringLiteral("Papirus"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("papirus-color")), QStringLiteral("Papirus Color"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("foo-bar_baz")), QStringLiteral("Foo bar baz"));
}

void TstIconProvider::unknownPackFallsBackToDefault() {
  QCOMPARE(IconProvider::searchPathsFor(QStringLiteral("default")), IconProvider::defaultSearchPaths());
  const QStringList paths = IconProvider::searchPathsFor(QStringLiteral("papirus"));
  QCOMPARE(paths.size(), 3);
  QVERIFY(paths.first().startsWith(QStringLiteral(":/icons/papirus/")));
  QCOMPARE(paths.at(1), QStringLiteral(":/icons/papirus"));
  QCOMPARE(paths.last(), QStringLiteral(":/icons/default"));

  IconProvider::setSearchPaths(IconProvider::searchPathsFor(QStringLiteral("no-such-pack")));
  const QString sendPath = IconProvider::resolvedPath(IconId::Send);
  QVERIFY(sendPath.endsWith(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());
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
  QCOMPARE(IconProvider::resolvedPath(IconId::Send), dir.filePath(QStringLiteral("action.send.svg")));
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
  QCOMPARE(IconProvider::resolvedPath(IconId::Send), dir.filePath(QStringLiteral("action.send.svg")));
  QVERIFY(IconProvider::icon(IconId::Send).isNull());

  //  Adding png recovers without reset.
  QPixmap pm(16, 16);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());
}

void TstIconProvider::userWinsOverBuiltin() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QPixmap pm(16, 16);
  pm.fill(Qt::green);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  IconProvider::setSearchPaths({dir.path(), QStringLiteral(":/icons/default")});
  QCOMPARE(IconProvider::resolvedPath(IconId::Send), dir.filePath(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());
}

void TstIconProvider::missingFallsBack() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  IconProvider::setSearchPaths({dir.path()});
  QVERIFY(IconProvider::resolvedPath(IconId::Send).isEmpty());
  QVERIFY(IconProvider::icon(IconId::Send).isNull());

  //  Invalid value covers the idToString default branch.
  const IconId invalid = static_cast<IconId>(999);
  QVERIFY(IconProvider::resolvedPath(invalid).isEmpty());
  QVERIFY(IconProvider::icon(invalid).isNull());
}

QTEST_MAIN(TstIconProvider)
#include "tst_iconprovider.moc"
