// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QImage>
#include <QTextEdit>

class QMimeData;
class EmojiHighlighter;

//  Sent messages are plain text + one font/color, so pasted/dropped rich
//  input is normalized to the composer style.
class ChatComposerEdit : public QTextEdit {
  Q_OBJECT

public:
  explicit ChatComposerEdit(QWidget* parent = nullptr);

  void setComposerBaseFont(const QFont& font);
  void setComposerPointSize(qreal pointSize);
  QString composerBaseFamily() const;

  //  Shared paste limits: composer enforces, window rechecks via these constants.
  static constexpr qint64 kMaxPastedImageBytes = 64LL * 1024 * 1024;
  static constexpr int kMaxPastedImageDim = 10000;

  //  Why a pasted/dropped image was refused; the window picks the wording.
  enum class ImagePasteRejection {
    InvalidImage,
    TooLarge,
    Disabled,
  };
  Q_ENUM(ImagePasteRejection)

  //  Cheap format check, no decode: safe for drag-enter/move probes.
  static bool hasImageMime(const QMimeData* source);
  //  Full decode; not for hot paths such as per-mouse-move probes.
  static bool hasPastedImage(const QMimeData* source);

  //  Full decode result for drop targets outside the composer (window log).
  enum class PastedImageStatus {
    NoImage,
    Ok,
    TooLarge,
  };

  struct PastedImageResult {
    PastedImageStatus status = PastedImageStatus::NoImage;
    QImage image;
  };

  static PastedImageResult pastedImageResult(const QMimeData* source);

  void setImagePasteEnabled(bool enabled);
  bool isImagePasteEnabled() const;

signals:
  void imagePasted(const QImage& image);
  void imagePasteRejected(ImagePasteRejection reason);

protected:
  bool canInsertFromMimeData(const QMimeData* source) const override;
  void insertFromMimeData(const QMimeData* source) override;

private:
  EmojiHighlighter* highlighter = nullptr;
  bool m_imagePasteEnabled = true;
};
