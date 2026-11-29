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
  void systemPackThemeIcons();
  void systemPackThemeHit();
  void unknownPackFallsBackToFluent();
  void svgExistenceOrderWinsOverPng();
  void brokenSvgFallsBackToPng();
  void userWinsOverBuiltin();
  void disabledIsDimmed();
  void disabledCacheSeparatesSizeAndState();
  void disabledCoversOnAndFallbackPacks();
  void disabledKeepsAspectOnHiDpi();
  void disabledOptOutForLegacy();
  void parseDisabledParams();
  void missingFallsBack();
};

void TstIconProvider::init() {
  IconProvider::resetSearchPaths();
}

void TstIconProvider::cleanup() {
  IconProvider::resetSearchPaths();
}

void TstIconProvider::builtinResolves() {
  //  Builtin fluent set (SVG, light/dark + shared root).
  const QString sendPath = IconProvider::resolvedPath(IconId::Send);
  QVERIFY2(!sendPath.isEmpty(), "Send missing");
  QVERIFY(sendPath.endsWith(QStringLiteral("action.send.svg")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());

  QVERIFY(!IconProvider::resolvedPath(IconId::StatusOnline).isEmpty());
  QVERIFY(!IconProvider::icon(IconId::StatusOnline).isNull());

  const QString windowPath = IconProvider::resolvedPath(IconId::WindowOnline);
  QVERIFY2(!windowPath.isEmpty(), "WindowOnline missing");
  QVERIFY(windowPath.endsWith(QStringLiteral("window.online.svg")));
  QVERIFY(!IconProvider::icon(IconId::WindowOnline).isNull());
}

void TstIconProvider::packsScan() {
  const QStringList packs = IconProvider::availablePacks();
  QVERIFY(packs.contains(QStringLiteral("fluent")));
  QVERIFY(packs.contains(QStringLiteral("legacy")));
  QVERIFY(packs.contains(QStringLiteral("papirus")));
  QVERIFY(packs.contains(QStringLiteral("papirus-color")));
  //  "system" is a test-only fixture (system-pack.qrc maps docs/examples/),
  //  not shipped in src/resource.qrc.
  QVERIFY(packs.contains(QStringLiteral("system")));
  QCOMPARE(packs.first(), QStringLiteral("fluent"));
}

void TstIconProvider::packDisplayNames() {
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("fluent")), QStringLiteral("Fluent"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("legacy")), QStringLiteral("Legacy"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("papirus")), QStringLiteral("Papirus"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("papirus-color")), QStringLiteral("Papirus Color"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("system")), QStringLiteral("System theme"));
  QCOMPARE(IconProvider::displayNameFor(QStringLiteral("foo-bar_baz")), QStringLiteral("Foo bar baz"));
}

void TstIconProvider::systemPackThemeIcons() {
  QVERIFY(IconProvider::themeIconNames(IconId::Send).isEmpty());

  IconProvider::setPack(QStringLiteral("system"));
  QCOMPARE(IconProvider::themeIconNames(IconId::Send), QStringList(QStringLiteral("mail-send-symbolic")));
  QCOMPARE(IconProvider::themeIconNames(IconId::OpenChat),
           QStringList(QStringLiteral("chat-symbolic")));
  QCOMPARE(IconProvider::themeIconNames(IconId::SettingsHotkey),
           QStringList(QStringLiteral("preferences-desktop-keyboard-symbolic")));

  const IconId mapped[] = {IconId::Send, IconId::Save, IconId::History, IconId::Transfer,
                           IconId::Refresh, IconId::Close, IconId::Stop, IconId::Folder, IconId::SendFile,
                           IconId::SendFolder, IconId::Font, IconId::FontColor, IconId::Smiley, IconId::Play,
                           IconId::Info, IconId::Question, IconId::Web, IconId::ShowMainWindow, IconId::Tools,
                           IconId::OpenChat, IconId::OpenPublicChat, IconId::NewPrivateChat, IconId::Broadcast,
                           IconId::AddContact, IconId::SettingsGeneral, IconId::SettingsAccount, IconId::SettingsMessage,
                           IconId::SettingsHistory, IconId::SettingsAlert, IconId::SettingsNetwork,
                           IconId::SettingsTransfer, IconId::SettingsTheme, IconId::SettingsHotkey};
  QCOMPARE(sizeof(mapped) / sizeof(mapped[0]), size_t(33));
  for(IconId id : mapped)
    QVERIFY2(!IconProvider::themeIconNames(id).isEmpty(), "unmapped action/settings id");

  const IconId bundled[] = {IconId::StatusOnline, IconId::StatusAway, IconId::StatusBusy,
                            IconId::StatusNoDisturb, IconId::StatusOffline, IconId::WindowOnline, IconId::WindowAway,
                            IconId::WindowBusy, IconId::WindowNoDisturb, IconId::WindowOffline};
  for(IconId id : bundled)
    QVERIFY2(IconProvider::themeIconNames(id).isEmpty(), "status/window must stay bundled");

  //  Headless-safe: theme hit or fluent fallback, both loadable.
  const QString sendPath = IconProvider::resolvedPath(IconId::Send);
  QVERIFY(sendPath.startsWith(QStringLiteral("theme:")) ||
          sendPath.endsWith(QStringLiteral("action.send.svg")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());
  const QString statusPath = IconProvider::resolvedPath(IconId::StatusOnline);
  QVERIFY(statusPath.endsWith(QStringLiteral("status.online.svg")));
}

namespace {

struct IconThemeGuard {
  QStringList paths = QIcon::themeSearchPaths();
  QString name = QIcon::themeName();
  ~IconThemeGuard() {
    QIcon::setThemeName(name);
    QIcon::setThemeSearchPaths(paths);
  }
};

} // namespace

void TstIconProvider::systemPackThemeHit() {
  //  Hermetic theme with a single icon; the rest must fall back.
  const IconThemeGuard guard;
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString themeRoot = dir.path() + QStringLiteral("/LmcTestTheme");
  QVERIFY(QDir().mkpath(themeRoot + QStringLiteral("/16x16/actions")));
  QFile index(themeRoot + QStringLiteral("/index.theme"));
  QVERIFY(index.open(QIODevice::WriteOnly));
  index.write("[Icon Theme]\nName=LmcTestTheme\nDirectories=16x16/actions\n\n"
              "[16x16/actions]\nSize=16\nType=Fixed\n");
  index.close();
  QFile svg(themeRoot + QStringLiteral("/16x16/actions/mail-send-symbolic.svg"));
  QVERIFY(svg.open(QIODevice::WriteOnly));
  svg.write("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" "
            "height=\"16\"><rect width=\"16\" height=\"16\" fill=\"red\"/></svg>");
  svg.close();

  QIcon::setThemeSearchPaths({dir.path()});
  QIcon::setThemeName(QStringLiteral("LmcTestTheme"));
  QVERIFY(QIcon::hasThemeIcon(QStringLiteral("mail-send-symbolic")));
  QVERIFY(!QIcon::hasThemeIcon(QStringLiteral("address-book-new-symbolic")));

  IconProvider::setPack(QStringLiteral("system"));
  QCOMPARE(IconProvider::resolvedPath(IconId::Send), QStringLiteral("theme:mail-send-symbolic"));
  QVERIFY(!IconProvider::icon(IconId::Send).pixmap(QSize(16, 16)).isNull());
  QVERIFY(IconProvider::resolvedPath(IconId::AddContact).endsWith(QStringLiteral("action.addcontact.svg")));
  QVERIFY(!IconProvider::icon(IconId::AddContact).isNull());
  QVERIFY(IconProvider::resolvedPath(IconId::StatusOnline).endsWith(QStringLiteral("status.online.svg")));
}

void TstIconProvider::unknownPackFallsBackToFluent() {
  QCOMPARE(IconProvider::searchPathsFor(QStringLiteral("fluent")), IconProvider::defaultSearchPaths());
  const QStringList paths = IconProvider::searchPathsFor(QStringLiteral("papirus"));
  QCOMPARE(paths.size(), 5);
  QVERIFY(paths.first().startsWith(QStringLiteral(":/icons/papirus/")));
  QCOMPARE(paths.at(1), QStringLiteral(":/icons/papirus"));
  QVERIFY(paths.at(2).startsWith(QStringLiteral(":/icons/fluent")));
  QCOMPARE(paths.at(3), QStringLiteral(":/icons/fluent"));
  QCOMPARE(paths.last(), QStringLiteral(":/icons/legacy"));

  //  Unknown pack falls back to fluent paths; active pack stays "fluent"
  //  (reset in init), so paths and dim params agree here.
  IconProvider::setSearchPaths(IconProvider::searchPathsFor(QStringLiteral("no-such-pack")));
  const QString sendPath = IconProvider::resolvedPath(IconId::Send);
  QVERIFY(sendPath.endsWith(QStringLiteral("action.send.svg")));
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

  QStringList paths{dir.path()};
  paths.append(IconProvider::defaultSearchPaths());
  IconProvider::setSearchPaths(paths);
  QCOMPARE(IconProvider::resolvedPath(IconId::Send), dir.filePath(QStringLiteral("action.send.png")));
  QVERIFY(!IconProvider::icon(IconId::Send).isNull());
}

namespace {

qint64 alphaSum(const QPixmap& pm) {
  const QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
  qint64 sum = 0;
  for(int y = 0; y < img.height(); ++y) {
    const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for(int x = 0; x < img.width(); ++x)
      sum += qAlpha(line[x]);
  }
  return sum;
}

} // namespace

void TstIconProvider::disabledIsDimmed() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QPixmap pm(16, 16);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  //  setSearchPaths keeps the active pack.
  IconProvider::setPack(QStringLiteral("fluent"));
  IconProvider::setSearchPaths({dir.path()});
  const QIcon icon = IconProvider::icon(IconId::Send);
  QVERIFY(!icon.isNull());
  const QPixmap normal = icon.pixmap(QSize(16, 16), QIcon::Normal);
  const QPixmap disabled = icon.pixmap(QSize(16, 16), QIcon::Disabled);
  QVERIFY(!normal.isNull());
  QVERIFY(!disabled.isNull());

  //  Disabled keeps hue, roughly halves alpha.
  const QImage normalImg = normal.toImage().convertToFormat(QImage::Format_ARGB32);
  const QImage disabledImg = disabled.toImage().convertToFormat(QImage::Format_ARGB32);
  qint64 normalAlpha = 0;
  qint64 disabledAlpha = 0;
  for(int y = 0; y < 16; ++y) {
    for(int x = 0; x < 16; ++x) {
      normalAlpha += qAlpha(normalImg.pixel(x, y));
      disabledAlpha += qAlpha(disabledImg.pixel(x, y));
    }
  }
  QVERIFY(normalAlpha > 0);
  QVERIFY(disabledAlpha > 0);
  QVERIFY(disabledAlpha < normalAlpha);
  QVERIFY(disabledAlpha * 5 > normalAlpha); // opacity floor 0.2 guard

  //  Red stays red: desaturation only pulls toward gray.
  const QRgb center = disabledImg.pixel(8, 8);
  QVERIFY(qAlpha(center) > 100 && qAlpha(center) < 160); // ~128 at opacity 0.5
  QVERIFY(qRed(center) > 150);
  QVERIFY(qRed(center) > qGreen(center) + 80);
  QVERIFY(qRed(center) > qBlue(center) + 80);
}

void TstIconProvider::disabledCacheSeparatesSizeAndState() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QPixmap pm(32, 64);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  IconProvider::setPack(QStringLiteral("fluent"));
  IconProvider::setSearchPaths({dir.path()});
  const QIcon icon = IconProvider::icon(IconId::Send);
  //  Regression: (w,h|On) and (w,h+1|Off) shared one cache key (h|flag).
  //  Tall source so both requests downscale to distinct sizes.
  const QPixmap a = icon.pixmap(QSize(32, 32), QIcon::Disabled, QIcon::On);
  const QPixmap b = icon.pixmap(QSize(32, 33), QIcon::Disabled, QIcon::Off);
  QCOMPARE(a.size(), QSize(16, 32));
  QVERIFY2(b.size() != a.size(), "stale cached pixmap returned");

  //  On-state dims too.
  const QPixmap normalOn = icon.pixmap(QSize(32, 32), QIcon::Normal, QIcon::On);
  QVERIFY(!normalOn.isNull());
  QVERIFY(alphaSum(a) > 0 && alphaSum(a) < alphaSum(normalOn));
}

void TstIconProvider::disabledCoversOnAndFallbackPacks() {
  //  Real pack.json plumbing: fluent resolves an svg, unknown pack falls back
  //  to fluent; both dim uniformly by the active pack.
  IconProvider::setPack(QStringLiteral("fluent"));
  const QIcon fluent = IconProvider::icon(IconId::Send);
  QVERIFY(!fluent.pixmap(QSize(16, 16), QIcon::Normal).isNull());
  const qint64 fluentNormal = alphaSum(fluent.pixmap(QSize(16, 16), QIcon::Normal));
  const qint64 fluentDisabled = alphaSum(fluent.pixmap(QSize(16, 16), QIcon::Disabled));
  QVERIFY(fluentDisabled > 0 && fluentDisabled < fluentNormal);

  IconProvider::setPack(QStringLiteral("no-such-pack"));
  const QIcon fallback = IconProvider::icon(IconId::Send);
  const qint64 fallbackNormal = alphaSum(fallback.pixmap(QSize(16, 16), QIcon::Normal));
  const qint64 fallbackDisabled = alphaSum(fallback.pixmap(QSize(16, 16), QIcon::Disabled));
  QVERIFY(fallbackDisabled > 0 && fallbackDisabled < fallbackNormal);

  const QPixmap hiDpiNormal = fluent.pixmap(QSize(16, 16), 2.0, QIcon::Normal, QIcon::Off);
  QVERIFY(!hiDpiNormal.isNull());
  QCOMPARE(hiDpiNormal.size(), QSize(32, 32));
  QVERIFY(qFuzzyCompare(hiDpiNormal.devicePixelRatio(), 2.0));
  const QPixmap hiDpi = fluent.pixmap(QSize(16, 16), 2.0, QIcon::Disabled, QIcon::Off);
  QVERIFY(!hiDpi.isNull());
  QCOMPARE(hiDpi.size(), hiDpiNormal.size());
  QVERIFY(qFuzzyCompare(hiDpi.devicePixelRatio(), 2.0));
  QVERIFY(alphaSum(hiDpi) > 0 && alphaSum(hiDpi) < alphaSum(hiDpiNormal));
}

void TstIconProvider::disabledKeepsAspectOnHiDpi() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QPixmap pm(32, 64);
  pm.fill(Qt::red);
  QVERIFY(pm.save(dir.filePath(QStringLiteral("action.send.png")), "PNG"));

  IconProvider::setPack(QStringLiteral("fluent"));
  IconProvider::setSearchPaths({dir.path()});
  const QIcon icon = IconProvider::icon(IconId::Send);
  //  Non-square source: Normal aspect-fits, Disabled must share the size.
  const QPixmap normal = icon.pixmap(QSize(32, 32), 2.0, QIcon::Normal, QIcon::Off);
  const QPixmap disabled = icon.pixmap(QSize(32, 32), 2.0, QIcon::Disabled, QIcon::Off);
  QVERIFY(!normal.isNull() && !disabled.isNull());
  QCOMPARE(disabled.size(), normal.size());
  QCOMPARE(disabled.height(), disabled.width() * 2);
  QVERIFY(qFuzzyCompare(disabled.devicePixelRatio(), 2.0));
  QVERIFY(alphaSum(disabled) > 0 && alphaSum(disabled) < alphaSum(normal));
}

void TstIconProvider::disabledOptOutForLegacy() {
  //  Disabled equals Normal when dimming is off.
  QVERIFY(!IconProvider::parseDisabledValue(QJsonValue(false)).enabled);
  QVERIFY(IconProvider::parseDisabledValue(QJsonValue(true)).enabled);
  QVERIFY(IconProvider::parseDisabledValue(QJsonValue()).enabled);

  IconProvider::setPack(QStringLiteral("legacy"));
  const QIcon icon = IconProvider::icon(IconId::Send);
  QVERIFY(!icon.isNull());
  const QPixmap normal = icon.pixmap(QSize(16, 16), QIcon::Normal);
  const QPixmap disabled = icon.pixmap(QSize(16, 16), QIcon::Disabled);
  QVERIFY(!normal.isNull() && !disabled.isNull());
  QCOMPARE(alphaSum(disabled), alphaSum(normal));
}

void TstIconProvider::parseDisabledParams() {
  const DisabledParams defaults = IconProvider::parseDisabledParams(QJsonObject());
  QVERIFY(qAbs(defaults.opacity - 0.5) < 1e-12);
  QVERIFY(qAbs(defaults.desaturation - 0.4) < 1e-12);

  QJsonObject overrides;
  overrides.insert(QStringLiteral("opacity"), 0.7);
  overrides.insert(QStringLiteral("desaturation"), 0.1);
  const DisabledParams custom = IconProvider::parseDisabledParams(overrides);
  QVERIFY(qAbs(custom.opacity - 0.7) < 1e-12);
  QVERIFY(qAbs(custom.desaturation - 0.1) < 1e-12);

  //  Partial object keeps the other default.
  QJsonObject partial;
  partial.insert(QStringLiteral("opacity"), 0.3);
  const DisabledParams mixed = IconProvider::parseDisabledParams(partial);
  QVERIFY(qAbs(mixed.opacity - 0.3) < 1e-12);
  QVERIFY(qAbs(mixed.desaturation - 0.4) < 1e-12);

  //  Out-of-range values clamp.
  QJsonObject clamped;
  clamped.insert(QStringLiteral("opacity"), 5.0);
  clamped.insert(QStringLiteral("desaturation"), -1.0);
  const DisabledParams limited = IconProvider::parseDisabledParams(clamped);
  QVERIFY(qAbs(limited.opacity - 1.0) < 1e-12);
  QVERIFY(qAbs(limited.desaturation - 0.0) < 1e-12);

  QJsonObject floored;
  floored.insert(QStringLiteral("opacity"), -2.0);
  QVERIFY(qAbs(IconProvider::parseDisabledParams(floored).opacity - 0.05) < 1e-12);

  QJsonObject off;
  off.insert(QStringLiteral("enabled"), false);
  off.insert(QStringLiteral("opacity"), 0.7);
  const DisabledParams disabled = IconProvider::parseDisabledParams(off);
  QVERIFY(!disabled.enabled);
  QVERIFY(qAbs(disabled.opacity - 0.7) < 1e-12);
  QVERIFY(!IconProvider::parseDisabledValue(QJsonValue(off)).enabled);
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
