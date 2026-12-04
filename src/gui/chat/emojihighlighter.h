// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QSyntaxHighlighter>

class QTextDocument;

class EmojiHighlighter : public QSyntaxHighlighter {
  Q_OBJECT

public:
  explicit EmojiHighlighter(QTextDocument* document);
  //  Base family for the monochrome fallback; widget font, not defaultFont().
  void setBaseFamily(const QString& family);
  QString baseFamily() const;

protected:
  void highlightBlock(const QString& text) override;

private:
  QString baseFamily_;
};
