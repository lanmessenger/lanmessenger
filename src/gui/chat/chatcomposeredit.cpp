// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "gui/chat/chatcomposeredit.h"

#include <QMimeData>
#include <QTextDocument>

ChatComposerEdit::ChatComposerEdit(QWidget* parent)
    : QTextEdit(parent) {
  //  The .ui files set this too; keep it here for code-built widgets.
  setAcceptRichText(false);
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
  if(!composerInsertText(source).isEmpty())
    return true;
  if(!source->hasText() && !source->hasHtml())
    return QTextEdit::canInsertFromMimeData(source);
  return false;
}

void ChatComposerEdit::insertFromMimeData(const QMimeData* source) {
  if(!source)
    return;
  const QString text = composerInsertText(source);
  if(!text.isEmpty()) {
    insertPlainText(text);
    return;
  }
  if(!source->hasText() && !source->hasHtml())
    QTextEdit::insertFromMimeData(source);
  //  Wordless text/html: refuse, symmetric with can.
}
