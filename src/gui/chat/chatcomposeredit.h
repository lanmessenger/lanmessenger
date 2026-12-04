// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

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

protected:
  bool canInsertFromMimeData(const QMimeData* source) const override;
  void insertFromMimeData(const QMimeData* source) override;

private:
  EmojiHighlighter* highlighter = nullptr;
};
