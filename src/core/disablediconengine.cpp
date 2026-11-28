// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "core/disablediconengine.h"

#include <QImage>
#include <QMutexLocker>
#include <QPainter>

namespace {

QPixmap makeDisabledPixmap(const QPixmap& base, const DisabledParams& params) {
  if(base.isNull())
    return base;
  QImage img = base.toImage().convertToFormat(QImage::Format_ARGB32);
  const double d = params.desaturation;
  const double o = params.opacity;
  const int h = img.height();
  const int w = img.width();
  for(int y = 0; y < h; ++y) {
    QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
    for(int x = 0; x < w; ++x) {
      const QRgb px = line[x];
      const int a = qAlpha(px);
      if(a == 0)
        continue;
      const int r = qRed(px);
      const int g = qGreen(px);
      const int b = qBlue(px);
      const int gray = qGray(r, g, b);
      line[x] = qRgba(qRound(r + (gray - r) * d), qRound(g + (gray - g) * d),
                      qRound(b + (gray - b) * d), qRound(a * o));
    }
  }
  QPixmap out = QPixmap::fromImage(img);
  out.setDevicePixelRatio(base.devicePixelRatio());
  return out;
}

} // namespace

DimIconEngine::DimIconEngine(const QIcon& source, const DisabledParams& params)
    : m_source(source), m_params(params) {}

DimIconEngine::DimIconEngine(const DimIconEngine& other)
    : m_source(other.m_source), m_params(other.m_params) {}

void DimIconEngine::paint(QPainter* painter, const QRect& rect, QIcon::Mode mode,
                          QIcon::State state) {
  qreal scale = 1.0;
  if(painter->device() != nullptr)
    scale = painter->device()->devicePixelRatioF();
  if(!(scale > 0))
    scale = 1.0;
  painter->drawPixmap(rect, scaledPixmap(hookDeviceSize(rect.size(), scale), mode, state, scale));
}

QPixmap DimIconEngine::pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) {
  if(mode != QIcon::Disabled)
    return m_source.pixmap(size, mode, state);
  //  QIcon calls engine->pixmap() only in the normal-dpi branch (ambient DPR <= 1;
  //  DPR-aware requests go through scaledPixmap()), so {size, state} is complete.
  const DisabledCacheKey key{size, state, 0};
  {
    QMutexLocker locker(&m_mutex);
    auto it = m_disabled.constFind(key);
    if(it != m_disabled.constEnd())
      return it.value();
  }
  const QPixmap disabled = makeDisabledPixmap(m_source.pixmap(size, QIcon::Normal, state), m_params);
  QMutexLocker locker(&m_mutex);
  m_disabled.insert(key, disabled);
  return disabled;
}

QPixmap DimIconEngine::scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state,
                                    qreal scale) {
  //  Hook size semantics changed in Qt 6.8: QIcon::pixmap(size, dpr) used to pass
  //  device pixels (size*dpr), since 6.8 it passes logical size (see QIcon::pixmap docs).
  const qreal s = (scale > 0) ? scale : 1.0;
  const QSize logical = hookLogicalSize(size, s);
  if(mode != QIcon::Disabled)
    return m_source.pixmap(logical, s, mode, state);
  const DisabledCacheKey key{size, state, s};
  {
    QMutexLocker locker(&m_mutex);
    auto it = m_disabled.constFind(key);
    if(it != m_disabled.constEnd())
      return it.value();
  }
  const QPixmap base = m_source.pixmap(logical, s, QIcon::Normal, state);
  //  No forced resize: the source preserves aspect (like QPixmapIconEngine),
  //  and Normal/Disabled must share the exact same size. QIcon tolerates
  //  aspect-fitted sizes when deriving dpr.
  QPixmap disabled = makeDisabledPixmap(base, m_params);
  QMutexLocker locker(&m_mutex);
  m_disabled.insert(key, disabled);
  return disabled;
}

QSize DimIconEngine::actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) {
  if(mode != QIcon::Disabled)
    return m_source.actualSize(size, mode, state);
  return m_source.actualSize(size, QIcon::Normal, state);
}

QList<QSize> DimIconEngine::availableSizes(QIcon::Mode mode, QIcon::State state) {
  if(mode != QIcon::Disabled)
    return m_source.availableSizes(mode, state);
  return m_source.availableSizes(QIcon::Normal, state);
}

bool DimIconEngine::isNull() {
  return m_source.isNull();
}

QString DimIconEngine::key() const {
  return QStringLiteral("LmcDim:o%1:d%2")
    .arg(m_params.opacity, 0, 'f', 3)
    .arg(m_params.desaturation, 0, 'f', 3);
}

QIconEngine* DimIconEngine::clone() const {
  return new DimIconEngine(*this);
}
