// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QTextEdit>

class QMimeData;

//  Sent messages are plain text + one font/color: pasted/dropped rich input
//  is normalized to the composer style. Emoji rendering stays with EmojiHighlighter.
class ChatComposerEdit : public QTextEdit {
  Q_OBJECT

public:
  explicit ChatComposerEdit(QWidget* parent = nullptr);

protected:
  bool canInsertFromMimeData(const QMimeData* source) const override;
  void insertFromMimeData(const QMimeData* source) override;
};
