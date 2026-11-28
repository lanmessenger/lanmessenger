// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QHash>
#include <QIcon>
#include <QIconEngine>
#include <QMutex>
#include <QPixmap>
#include <QSize>
#include <QVersionNumber>

#include "core/iconprovider.h" // DisabledParams

struct DisabledCacheKey {
  QSize size;
  QIcon::State state = QIcon::Off;
  qreal scale = 0; // 0 = unscaled pixmap() path
  bool operator==(const DisabledCacheKey& other) const {
    return size == other.size && state == other.state && scale == other.scale;
  }
};

inline size_t qHash(const DisabledCacheKey& key, size_t seed = 0) noexcept {
  seed = qHash(key.size, seed);
  seed ^= ::qHash(static_cast<int>(key.state)) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
  seed ^= ::qHash(static_cast<qint64>(key.scale * 1024.0)) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
  return seed;
}

//  Hook size semantics changed in Qt 6.8: QIcon::pixmap(size, dpr) used to pass
//  device pixels (size*dpr) to scaledPixmap(), since 6.8 it passes logical size.
//  Detected at runtime: a binary built against older Qt still runs on newer
//  libraries within the major version.
inline bool hookPassesLogicalSize() {
  static const bool logical =
    QVersionNumber::fromString(QLatin1String(qVersion())) >= QVersionNumber(6, 8);
  return logical;
}

inline QSize hookLogicalSize(const QSize& hookSize, qreal scale) {
  if(hookPassesLogicalSize())
    return hookSize;
  const qreal s = (scale > 0) ? scale : 1.0;
  return QSize(qMax(1, qRound(hookSize.width() / s)), qMax(1, qRound(hookSize.height() / s)));
}

inline QSize hookDeviceSize(const QSize& logicalSize, qreal scale) {
  if(hookPassesLogicalSize())
    return logicalSize;
  const qreal s = (scale > 0) ? scale : 1.0;
  return QSize(qMax(1, qRound(logicalSize.width() * s)), qMax(1, qRound(logicalSize.height() * s)));
}

//  Renders QIcon::Disabled as a unified dim of the Normal pixmap (opacity fade
//  toward the background plus partial desaturation so statuses stay readable);
//  every other mode forwards to the source engine untouched.
class DimIconEngine : public QIconEngine {
public:
  DimIconEngine(const QIcon& source, const DisabledParams& params);
  //  Fresh mutex, empty pixmap cache: copies share the source, not the renders.
  DimIconEngine(const DimIconEngine& other);
  DimIconEngine& operator=(const DimIconEngine&) = delete;
  void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override;
  QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override;
  QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override;
  QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override;
  QList<QSize> availableSizes(QIcon::Mode mode = QIcon::Normal,
                              QIcon::State state = QIcon::Off) override;
  bool isNull() override;
  QString key() const override;
  QIconEngine* clone() const override;

private:
  QIcon m_source;
  DisabledParams m_params;
  mutable QMutex m_mutex;
  QHash<DisabledCacheKey, QPixmap> m_disabled;
};
