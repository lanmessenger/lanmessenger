// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "gui/chat/chatcomposeredit.h"

#include <QImage>
#include <QMimeData>
#include <QPixmap>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QVariant>

#include "gui/chat/chathelper.h"
#include "gui/chat/emojihighlighter.h"

ChatComposerEdit::ChatComposerEdit(QWidget* parent)
    : QTextEdit(parent) {
  //  The .ui files set this too; keep it here for code-built widgets.
  setAcceptRichText(false);
  highlighter = new EmojiHighlighter(document());
  highlighter->setBaseFamily(font().family());
}

void ChatComposerEdit::setComposerBaseFont(const QFont& font) {
  QStringList baseFamilies;
  if(!font.family().isEmpty())
    baseFamilies.append(font.family());
  QFont baseFont = font;
  if(!baseFamilies.isEmpty())
    baseFont.setFamilies(baseFamilies);
  setFont(baseFont);
  if(baseFamilies.isEmpty())
    ChatHelper::clearFamiliesOverDocument(this);
  QTextCharFormat format;
  if(!baseFamilies.isEmpty())
    format.setFontFamilies(baseFamilies);
  if(baseFont.pointSizeF() > 0)
    format.setFontPointSize(baseFont.pointSizeF());
  ChatHelper::mergeFormatOverDocument(this, format);
  //  Empty document has no fragments to merge: carry the format for future input too.
  mergeCurrentCharFormat(format);
  if(highlighter)
    highlighter->setBaseFamily(baseFamilies.value(0));
}

void ChatComposerEdit::setComposerPointSize(qreal pointSize) {
  QFont font = this->font();
  font.setPointSizeF(pointSize);
  setFont(font);
  QTextCharFormat format;
  format.setFontPointSize(pointSize);
  ChatHelper::mergeFormatOverDocument(this, format);
  mergeCurrentCharFormat(format);
}

QString ChatComposerEdit::composerBaseFamily() const {
  if(highlighter)
    return highlighter->baseFamily();
  return QString();
}

void ChatComposerEdit::setImagePasteEnabled(bool enabled) {
  m_imagePasteEnabled = enabled;
}

bool ChatComposerEdit::isImagePasteEnabled() const {
  return m_imagePasteEnabled;
}

bool ChatComposerEdit::hasImageMime(const QMimeData* source) {
  //  Hot path: format check only, no decode.
  if(!source)
    return false;
  if(source->hasImage())
    return true;
  for(const QString& format : source->formats()) {
    if(format.startsWith(QStringLiteral("image/"), Qt::CaseInsensitive))
      return true;
  }
  return false;
}

bool ChatComposerEdit::hasPastedImage(const QMimeData* source) {
  if(!source)
    return false;
  return pastedImageResult(source).status == PastedImageStatus::Ok;
}

ChatComposerEdit::PastedImageResult ChatComposerEdit::pastedImageResult(const QMimeData* source) {
  PastedImageResult result;
  if(!source)
    return result;
  //  Qt-native payload (application/x-qt-image).
  if(source->hasImage()) {
    const QVariant data = source->imageData();
    QImage native;
    if(data.userType() == QMetaType::QImage)
      native = qvariant_cast<QImage>(data);
    else if(data.userType() == QMetaType::QPixmap) {
      const QPixmap pixmap = qvariant_cast<QPixmap>(data);
      if(!pixmap.isNull())
        native = pixmap.toImage();
    } else {
      native = qvariant_cast<QImage>(data);
    }
    if(!native.isNull()) {
      if(native.width() > ChatComposerEdit::kMaxPastedImageDim ||
         native.height() > ChatComposerEdit::kMaxPastedImageDim ||
         native.sizeInBytes() > ChatComposerEdit::kMaxPastedImageBytes) {
        result.status = PastedImageStatus::TooLarge;
        return result;
      }
      result.status = PastedImageStatus::Ok;
      result.image = native;
      return result;
    }
  }
  //  Foreign payload: no x-qt-image, hasImage() false. Raw bytes would
  //  land as text garbage, so image wins; oversize -> TooLarge.
  bool sawImageFormat = false;
  bool sawOversize = false;
  for(const QString& format : source->formats()) {
    if(!format.startsWith(QStringLiteral("image/"), Qt::CaseInsensitive))
      continue;
    sawImageFormat = true;
    const QByteArray raw = source->data(format);
    if(raw.size() > ChatComposerEdit::kMaxPastedImageBytes) {
      sawOversize = true;
      continue;
    }
    const QImage image = QImage::fromData(raw);
    if(image.isNull())
      continue;
    if(image.width() > ChatComposerEdit::kMaxPastedImageDim ||
       image.height() > ChatComposerEdit::kMaxPastedImageDim ||
       image.sizeInBytes() > ChatComposerEdit::kMaxPastedImageBytes) {
      sawOversize = true;
      continue;
    }
    result.status = PastedImageStatus::Ok;
    result.image = image;
    return result;
  }
  if(sawOversize)
    result.status = PastedImageStatus::TooLarge;
  else if(!sawImageFormat)
    result.status = PastedImageStatus::NoImage;
  return result;
}

namespace {

//  Inline objects (pasted images) decode to U+FFFC: strip them, or a lone
//  image would look like content.
QString plainTextFromHtml(const QString& html) {
  QTextDocument doc;
  doc.setHtml(html);
  QString plain = doc.toPlainText();
  plain.remove(QChar::ObjectReplacementCharacter);
  return plain;
}

//  The exact string the composer inserts for this payload, or empty when
//  there is nothing to insert. Text/plain wins (whitespace counts, as if
//  typed); html-only is recovered, but wrapper whitespace does not count;
//  inline-object placeholders never survive.
QString composerInsertText(const QMimeData* source) {
  if(!source)
    return QString();
  //  Trust text() only with text/plain present: text() may synthesize from
  //  other formats on some platforms, html-only is recovered below.
  if(source->hasText()) {
    QString text = source->text();
    text.remove(QChar::ObjectReplacementCharacter);
    if(!text.isEmpty())
      return text;
  }
  if(source->hasHtml()) {
    const QString fromHtml = plainTextFromHtml(source->html());
    if(!fromHtml.trimmed().isEmpty())
      return fromHtml;
  }
  return QString();
}

} // namespace

bool ChatComposerEdit::canInsertFromMimeData(const QMimeData* source) const {
  if(!source)
    return false;
  if(hasImageMime(source) && !m_imagePasteEnabled) {
    if(!composerInsertText(source).isEmpty())
      return true;
    return false;
  }
  //  An image paste always has a visible effect (text/file/error).
  //  Broken image/* is accepted here but rejected on insert (hot path).
  if(hasImageMime(source))
    return true;
  if(!composerInsertText(source).isEmpty())
    return true;
  if(!source->hasText() && !source->hasHtml())
    return QTextEdit::canInsertFromMimeData(source);
  return false;
}

void ChatComposerEdit::insertFromMimeData(const QMimeData* source) {
  if(!source)
    return;
  const auto insertText = [this, source] {
    const QString text = composerInsertText(source);
    if(!text.isEmpty())
      insertPlainText(text);
  };
  if(!m_imagePasteEnabled && hasImageMime(source)) {
    insertText();
    emit imagePasteRejected(ImagePasteRejection::Disabled);
    return;
  }
  //  One decode; keep the text, the window owns the file/error decision.
  const PastedImageResult result = pastedImageResult(source);
  if(result.status == PastedImageStatus::Ok) {
    insertText();
    emit imagePasted(result.image);
    return;
  }
  //  Oversize and broken image/* are both rejected; surviving text is kept.
  if(result.status == PastedImageStatus::TooLarge) {
    insertText();
    emit imagePasteRejected(ImagePasteRejection::TooLarge);
    return;
  }
  if(hasImageMime(source)) {
    insertText();
    emit imagePasteRejected(ImagePasteRejection::InvalidImage);
    return;
  }
  const QString text = composerInsertText(source);
  if(!text.isEmpty()) {
    insertPlainText(text);
    return;
  }
  if(!source->hasText() && !source->hasHtml())
    QTextEdit::insertFromMimeData(source);
  //  Wordless text/html: refuse, symmetric with can.
}
