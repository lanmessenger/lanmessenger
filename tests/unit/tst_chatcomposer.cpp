// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>

#include <QBuffer>
#include <QDropEvent>
#include <QMimeData>
#include <QPixmap>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>

#include "core/definitions.h"
#include "core/shared.h"
#include "gui/chat/broadcastwindow.h"
#include "gui/chat/chatcomposeredit.h"
#include "gui/chat/chatroomwindow.h"
#include "gui/chat/chatwindow.h"
#include "messaging/xmlmessage.h"

namespace {

class TestComposer : public ChatComposerEdit {
public:
  using ChatComposerEdit::ChatComposerEdit;
  bool can(const QMimeData* mime) const {
    return canInsertFromMimeData(mime);
  }
  void insertMime(const QMimeData* mime) {
    insertFromMimeData(mime);
  }
  void dropMime(QDropEvent* event) {
    dropEvent(event);
  }
};

ChatComposerEdit::ImagePasteRejection rejectionReason(const QSignalSpy& spy, int index = 0) {
  return qvariant_cast<ChatComposerEdit::ImagePasteRejection>(spy.at(index).at(0));
}

void dropMimeOnComposer(ChatComposerEdit& edit, const QMimeData& mime) {
  QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(edit.viewport(), &enter);
  QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(edit.viewport(), &drop);
}

User makeUser(const QString& id, const QString& name, uint caps) {
  return User(id, QStringLiteral("1.0"), QStringLiteral("127.0.0.1"), name, QStringLiteral("chat"),
              QStringLiteral("General"), 0, QString(), QString(), QString::number(caps));
}

//  A platform may synthesize text/plain from html-only content: no text/plain
//  format, but text() non-empty. Words must come from the html branch.
class SynthesizingMime : public QMimeData {
public:
  explicit SynthesizingMime(const QString& html) {
    setHtml(html);
  }
  bool hasFormat(const QString& mime) const override {
    if(mime == QLatin1String("text/plain"))
      return false;
    return QMimeData::hasFormat(mime);
  }

protected:
  QVariant retrieveData(const QString& mime, QMetaType type) const override {
    if(mime == QLatin1String("text/plain"))
      return QStringLiteral("\n\n");
    return QMimeData::retrieveData(mime, type);
  }
};

void setComposerStyle(TestComposer& edit, const QColor& color, qreal pointSize) {
  QTextCharFormat format;
  format.setForeground(color);
  format.setFontPointSize(pointSize);
  edit.setCurrentCharFormat(format);
}

struct FragmentInfo {
  QString text;
  QColor color;
  qreal pointSize = 0;
  QStringList families;
};

QVector<FragmentInfo> fragmentsOf(const QTextEdit& edit) {
  QVector<FragmentInfo> out;
  const QTextDocument* doc = edit.document();
  for(QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
    for(QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
      const QTextFragment fragment = it.fragment();
      if(!fragment.isValid() || fragment.length() <= 0)
        continue;
      const QTextCharFormat format = fragment.charFormat();
      FragmentInfo info;
      info.text = fragment.text();
      info.color = format.foreground().color();
      info.pointSize = format.fontPointSize();
      info.families = format.fontFamilies().toStringList();
      out.append(info);
    }
  }
  return out;
}

} // namespace

class TstChatComposer : public QObject {
  Q_OBJECT

private slots:
  void htmlPasteKeepsComposerFormat();
  void htmlOnlyPasteRecoversText();
  void htmlImageOnlyRefused();
  void imageEmitsFileSignal();
  void rawPngWithoutImageDataSendsFile();
  void imageWinsOverText();
  void oversizeNativeRejected();
  void oversizeForeignRejected();
  void oversizeKeepsText();
  void brokenImageFormatRejected();
  void brokenImageWithTextKeepsText();
  void pixmapImageDataEmitsFileSignal();
  void imagePasteDisabledEmitsRejected();
  void imagePasteDisabledKeepsText();
  void plainPasteReplacesSelection();
  void pasteLeavesCursorAfterInsertedText();
  void multilinePlainPasteKeepsBreaks();
  void htmlOnlyDropInsertsPlain();
  void ufffcInPlainTextStripped();
  void ufffcOnlyPlainRefused();
  void whitespaceOnlyPlainInsertsSpaces();
  void synthesizedTextWithoutFormatIgnored();
  void emojiPasteSurvivesHighlighter();
  void baseFontSyncsHighlighter();
  void pointSizeKeepsFamily();
  void allWindowsUseComposer();
  void multiUserWindowsRejectImagesSilently();
};

void TstChatComposer::htmlPasteKeepsComposerFormat() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  QMimeData mime;
  mime.setHtml(QStringLiteral("<span style=\"color:blue;font-size:32pt\">hello</span>"));
  mime.setText(QStringLiteral("hello"));
  QVERIFY(edit.can(&mime));
  edit.insertMime(&mime);

  QCOMPARE(edit.toPlainText(), QStringLiteral("hello"));
  const QVector<FragmentInfo> frags = fragmentsOf(edit);
  QCOMPARE(frags.size(), 1);
  QCOMPARE(frags.at(0).color, QColor(Qt::red));
  QCOMPARE(frags.at(0).pointSize, 14.0);
  QVERIFY(frags.at(0).families.isEmpty());
}

void TstChatComposer::htmlOnlyPasteRecoversText() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  //  No text/plain part: base QTextEdit would refuse and lose the paste.
  QMimeData mime;
  mime.setHtml(QStringLiteral("<p><span style=\"color:blue;font-size:32pt\">BLUE</span><br>line2</p>"));
  QVERIFY(!mime.hasText());
  QVERIFY(edit.can(&mime));
  edit.insertMime(&mime);

  QVERIFY(edit.toPlainText().contains(QStringLiteral("BLUE")));
  QVERIFY(edit.toPlainText().contains(QStringLiteral("line2")));
  for(const FragmentInfo& frag : fragmentsOf(edit)) {
    QCOMPARE(frag.color, QColor(Qt::red));
    QCOMPARE(frag.pointSize, 14.0);
    QVERIFY(!frag.families.join(u',').contains(QStringLiteral("Times"), Qt::CaseInsensitive));
  }
}

void TstChatComposer::htmlImageOnlyRefused() {
  //  Decodes to a lone U+FFFC: no words, nothing to insert.
  {
    TestComposer edit;
    QMimeData mime;
    mime.setHtml(QStringLiteral("<img src=\"https://example.com/x.png\">"));
    QVERIFY(!mime.hasText());
    QVERIFY(!edit.can(&mime));
    edit.insertMime(&mime);
    QVERIFY(edit.document()->isEmpty());
  }
  //  Browser wrapping around the image: newlines must not count as words.
  {
    TestComposer edit;
    QMimeData mime;
    mime.setHtml(QStringLiteral("<html><body>\n<img src=\"https://example.com/x.png\">\n</body></html>"));
    QVERIFY(!mime.hasText());
    QVERIFY(!edit.can(&mime));
    edit.insertMime(&mime);
    QVERIFY(edit.document()->isEmpty());
  }
}

void TstChatComposer::imageEmitsFileSignal() {
  TestComposer edit;

  QImage image(4, 4, QImage::Format_ARGB32);
  image.fill(Qt::green);
  QMimeData mime;
  mime.setImageData(image);
  QVERIFY(edit.can(&mime));
  QSignalSpy spy(&edit, &ChatComposerEdit::imagePasted);
  edit.insertMime(&mime);
  QVERIFY(edit.document()->isEmpty());
  QCOMPARE(spy.count(), 1);
  QVERIFY(!qvariant_cast<QImage>(spy.at(0).at(0)).isNull());
}

void TstChatComposer::rawPngWithoutImageDataSendsFile() {
  //  Foreign owner: image/png without x-qt-image, not raw bytes as text.
  TestComposer edit;

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QByteArray png;
  QBuffer buffer(&png);
  QVERIFY(buffer.open(QIODevice::WriteOnly));
  QVERIFY(image.save(&buffer, "PNG"));
  buffer.close();
  QVERIFY(!png.isEmpty());

  QMimeData mime;
  mime.setData(QStringLiteral("image/png"), png);
  QVERIFY(!mime.hasImage());
  QVERIFY(ChatComposerEdit::hasPastedImage(&mime));
  QVERIFY(edit.can(&mime));
  QSignalSpy spy(&edit, &ChatComposerEdit::imagePasted);
  edit.insertMime(&mime);
  QVERIFY(edit.document()->isEmpty());
  QVERIFY(edit.toPlainText().isEmpty());
  QCOMPARE(spy.count(), 1);
  QCOMPARE(qvariant_cast<QImage>(spy.at(0).at(0)).size(), image.size());
}

void TstChatComposer::oversizeNativeRejected() {
  TestComposer edit;

  QImage image(ChatComposerEdit::kMaxPastedImageDim + 1, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QMimeData mime;
  mime.setImageData(image);
  QVERIFY(edit.can(&mime));
  QVERIFY(!ChatComposerEdit::hasPastedImage(&mime));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
  QVERIFY(rejectionReason(rejectedSpy) == ChatComposerEdit::ImagePasteRejection::TooLarge);
  QVERIFY(edit.document()->isEmpty());
}

void TstChatComposer::oversizeForeignRejected() {
  TestComposer edit;

  QImage image(ChatComposerEdit::kMaxPastedImageDim + 1, 8, QImage::Format_ARGB32);
  image.fill(Qt::green);
  QByteArray png;
  QBuffer buffer(&png);
  QVERIFY(buffer.open(QIODevice::WriteOnly));
  QVERIFY(image.save(&buffer, "PNG"));
  buffer.close();
  QVERIFY(!png.isEmpty());
  QVERIFY(png.size() < ChatComposerEdit::kMaxPastedImageBytes);

  QMimeData mime;
  mime.setData(QStringLiteral("image/png"), png);
  QVERIFY(!mime.hasImage());
  QVERIFY(!ChatComposerEdit::hasPastedImage(&mime));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
  QVERIFY(edit.document()->isEmpty());
  QVERIFY(edit.toPlainText().isEmpty());
}

void TstChatComposer::oversizeKeepsText() {
  TestComposer edit;

  QImage image(ChatComposerEdit::kMaxPastedImageDim + 1, 4, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  QMimeData mime;
  mime.setImageData(image);
  mime.setText(QStringLiteral("caption"));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(edit.toPlainText(), QStringLiteral("caption"));
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
}

void TstChatComposer::brokenImageFormatRejected() {
  //  Cheap can() accepts broken image/*, insert rejects with feedback.
  TestComposer edit;

  QMimeData mime;
  mime.setData(QStringLiteral("image/png"), QByteArray("not-an-image"));
  QVERIFY(!mime.hasImage());
  QVERIFY(edit.can(&mime));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
  QVERIFY(rejectionReason(rejectedSpy) == ChatComposerEdit::ImagePasteRejection::InvalidImage);
  QVERIFY(edit.document()->isEmpty());
  QVERIFY(edit.toPlainText().isEmpty());
}

void TstChatComposer::brokenImageWithTextKeepsText() {
  TestComposer edit;

  QMimeData mime;
  mime.setData(QStringLiteral("image/png"), QByteArray("not-an-image"));
  mime.setText(QStringLiteral("hello"));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
  QCOMPARE(edit.toPlainText(), QStringLiteral("hello"));
}

void TstChatComposer::pixmapImageDataEmitsFileSignal() {
  TestComposer edit;

  QImage image(4, 4, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  const QPixmap pixmap = QPixmap::fromImage(image);
  QVERIFY(!pixmap.isNull());
  QMimeData mime;
  mime.setImageData(pixmap);
  QSignalSpy spy(&edit, &ChatComposerEdit::imagePasted);
  edit.insertMime(&mime);
  QVERIFY(edit.document()->isEmpty());
  QCOMPARE(spy.count(), 1);
  QVERIFY(!qvariant_cast<QImage>(spy.at(0).at(0)).isNull());
}

void TstChatComposer::imageWinsOverText() {
  TestComposer edit;

  QImage image(4, 4, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  QMimeData mime;
  mime.setImageData(image);
  mime.setText(QStringLiteral("caption"));
  QVERIFY(edit.can(&mime));
  QSignalSpy spy(&edit, &ChatComposerEdit::imagePasted);
  edit.insertMime(&mime);
  QCOMPARE(edit.toPlainText(), QStringLiteral("caption"));
  QCOMPARE(spy.count(), 1);
}

void TstChatComposer::imagePasteDisabledEmitsRejected() {
  //  Qt's paste path is not can-gated, so insert must emit rejected itself.
  TestComposer edit;
  edit.setImagePasteEnabled(false);
  QVERIFY(!edit.isImagePasteEnabled());

  QImage image(4, 4, QImage::Format_ARGB32);
  image.fill(Qt::green);
  QMimeData mime;
  mime.setImageData(image);
  QVERIFY(!edit.can(&mime));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
  QVERIFY(rejectionReason(rejectedSpy) == ChatComposerEdit::ImagePasteRejection::Disabled);
  QVERIFY(edit.document()->isEmpty());
}

void TstChatComposer::imagePasteDisabledKeepsText() {
  TestComposer edit;
  edit.setImagePasteEnabled(false);

  QImage image(4, 4, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  QMimeData mime;
  mime.setImageData(image);
  mime.setText(QStringLiteral("caption"));
  QVERIFY(edit.can(&mime));
  QSignalSpy pastedSpy(&edit, &ChatComposerEdit::imagePasted);
  QSignalSpy rejectedSpy(&edit, &ChatComposerEdit::imagePasteRejected);
  edit.insertMime(&mime);
  QCOMPARE(edit.toPlainText(), QStringLiteral("caption"));
  QCOMPARE(pastedSpy.count(), 0);
  QCOMPARE(rejectedSpy.count(), 1);
}

void TstChatComposer::plainPasteReplacesSelection() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);
  edit.setPlainText(QStringLiteral("abcdef"));

  QTextCursor cursor = edit.textCursor();
  cursor.setPosition(1);
  cursor.setPosition(4, QTextCursor::KeepAnchor);
  edit.setTextCursor(cursor);

  QMimeData mime;
  mime.setText(QStringLiteral("XY"));
  edit.insertMime(&mime);

  QCOMPARE(edit.toPlainText(), QStringLiteral("aXYef"));
  QCOMPARE(edit.textCursor().position(), 3);
}

void TstChatComposer::pasteLeavesCursorAfterInsertedText() {
  TestComposer edit;

  QMimeData mime;
  mime.setText(QStringLiteral("hello"));
  edit.insertMime(&mime);
  QCOMPARE(edit.textCursor().position(), 5);
  edit.insertPlainText(QStringLiteral("X"));
  QCOMPARE(edit.toPlainText(), QStringLiteral("helloX"));
}

void TstChatComposer::multilinePlainPasteKeepsBreaks() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  QMimeData mime;
  mime.setText(QStringLiteral("line1\nline2"));
  edit.insertMime(&mime);

  QCOMPARE(edit.toPlainText(), QStringLiteral("line1\nline2"));
  for(const FragmentInfo& frag : fragmentsOf(edit)) {
    QCOMPARE(frag.color, QColor(Qt::red));
    QCOMPARE(frag.pointSize, 14.0);
  }
}

void TstChatComposer::htmlOnlyDropInsertsPlain() {
  TestComposer edit;
  //  Picker state: the whole document carries the composer style, so the
  //  drop must take it regardless of the landing position.
  edit.setPlainText(QStringLiteral("ab"));
  QTextCursor merge(edit.document());
  merge.select(QTextCursor::Document);
  QTextCharFormat composerFormat;
  composerFormat.setForeground(Qt::red);
  composerFormat.setFontPointSize(14);
  merge.mergeCharFormat(composerFormat);

  QMimeData mime;
  mime.setHtml(QStringLiteral("<span style=\"color:blue;font-size:32pt\">dropped</span>"));
  QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  edit.dropMime(&drop);

  //  Drops go through insertFromMimeData as well.
  QVERIFY(edit.toPlainText().contains(QStringLiteral("dropped")));
  QVERIFY(edit.toPlainText().contains(QStringLiteral("ab")));
  for(const FragmentInfo& frag : fragmentsOf(edit)) {
    QCOMPARE(frag.color, QColor(Qt::red));
    QCOMPARE(frag.pointSize, 14.0);
    QVERIFY(frag.families.isEmpty());
  }
}

void TstChatComposer::ufffcInPlainTextStripped() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  QMimeData mime;
  mime.setText(QString::fromUtf8("hi\U0000FFFCbye"));
  QVERIFY(edit.can(&mime));
  edit.insertMime(&mime);

  QCOMPARE(edit.toPlainText(), QStringLiteral("hibye"));
  QVERIFY(!fragmentsOf(edit).isEmpty());
}

void TstChatComposer::ufffcOnlyPlainRefused() {
  TestComposer edit;

  QMimeData mime;
  mime.setText(QString(QChar::ObjectReplacementCharacter));
  QVERIFY(!edit.can(&mime));
  edit.insertMime(&mime);
  QVERIFY(edit.document()->isEmpty());
}

void TstChatComposer::synthesizedTextWithoutFormatIgnored() {
  TestComposer edit;

  SynthesizingMime mime(QStringLiteral("<html><body>\n<img src=\"https://example.com/x.png\">\n</body></html>"));
  QVERIFY(!mime.hasText());
  QVERIFY(!mime.text().isEmpty());
  QVERIFY(!edit.can(&mime));
  edit.insertMime(&mime);
  QVERIFY(edit.document()->isEmpty());
}

void TstChatComposer::whitespaceOnlyPlainInsertsSpaces() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  QMimeData mime;
  mime.setText(QStringLiteral("   "));
  QVERIFY(edit.can(&mime));
  edit.insertMime(&mime);
  QCOMPARE(edit.toPlainText(), QStringLiteral("   "));
}

void TstChatComposer::emojiPasteSurvivesHighlighter() {
  TestComposer edit;
  setComposerStyle(edit, Qt::red, 14);

  QMimeData mime;
  mime.setText(QString::fromUtf8("hi \U0001F600 bye"));
  edit.insertMime(&mime);

  QCOMPARE(edit.toPlainText(), QString::fromUtf8("hi \U0001F600 bye"));
}

void TstChatComposer::baseFontSyncsHighlighter() {
  TestComposer edit;
  QFont font;
  font.setFamily(QStringLiteral("DejaVu Sans"));
  font.setPointSize(12);
  edit.setComposerBaseFont(font);

  QCOMPARE(edit.font().family(), QStringLiteral("DejaVu Sans"));
  QCOMPARE(edit.composerBaseFamily(), QStringLiteral("DejaVu Sans"));
  //  Empty document: future typing must carry the family.
  QVERIFY(edit.currentCharFormat().fontFamilies().toStringList().contains(QStringLiteral("DejaVu Sans")));

  //  Non-empty document: existing content must carry the family.
  edit.setPlainText(QStringLiteral("ab"));
  edit.setComposerBaseFont(font);
  const QVector<FragmentInfo> frags = fragmentsOf(edit);
  QVERIFY(!frags.isEmpty());
  for(const FragmentInfo& frag : frags) {
    QVERIFY(frag.families.contains(QStringLiteral("DejaVu Sans")));
  }
}

void TstChatComposer::pointSizeKeepsFamily() {
  TestComposer edit;
  QFont font;
  font.setFamily(QStringLiteral("DejaVu Sans"));
  font.setPointSize(10);
  edit.setComposerBaseFont(font);
  edit.setComposerPointSize(14.0);

  QCOMPARE(edit.font().family(), QStringLiteral("DejaVu Sans"));
  QCOMPARE(edit.composerBaseFamily(), QStringLiteral("DejaVu Sans"));
  QCOMPARE(edit.font().pointSizeF(), 14.0);
  QCOMPARE(edit.currentCharFormat().fontPointSize(), 14.0);

  edit.setPlainText(QStringLiteral("ab"));
  edit.setComposerBaseFont(font);
  edit.setComposerPointSize(14.0);
  const QVector<FragmentInfo> frags = fragmentsOf(edit);
  QVERIFY(!frags.isEmpty());
  for(const FragmentInfo& frag : frags) {
    QCOMPARE(frag.pointSize, 14.0);
    QVERIFY(frag.families.contains(QStringLiteral("DejaVu Sans")));
  }
}

void TstChatComposer::allWindowsUseComposer() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("peer"), QStringLiteral("Peer"), UC_File | UC_Folder);

  lmcChatWindow chat;
  chat.init(&local, &remote, true);
  ChatComposerEdit* chatComposer = chat.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(chatComposer != nullptr);
  QVERIFY(!chatComposer->acceptRichText());

  lmcChatRoomWindow room;
  room.init(&local, true);
  ChatComposerEdit* roomComposer = room.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(roomComposer != nullptr);
  QVERIFY(!roomComposer->acceptRichText());

  lmcBroadcastWindow broadcast;
  broadcast.init(true);
  ChatComposerEdit* broadcastComposer =
    broadcast.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(broadcastComposer != nullptr);
  QVERIFY(!broadcastComposer->acceptRichText());

  QCOMPARE(chatComposer->composerBaseFamily(), chatComposer->font().family());
  QCOMPARE(roomComposer->composerBaseFamily(), roomComposer->font().family());
  QCOMPARE(broadcastComposer->composerBaseFamily(), broadcastComposer->font().family());
}

void TstChatComposer::multiUserWindowsRejectImagesSilently() {
  //  Broadcast/group windows disable image paste and listen to nothing:
  //  a dropped image inserts nothing, accompanying text still lands.
  //  The silence itself is the decision tracked in
  //  todo/chat-image-paste-hint-multiuser.md.
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);

  lmcChatRoomWindow room;
  room.init(&local, true);
  lmcBroadcastWindow broadcast;
  broadcast.init(true);

  const QList<ChatComposerEdit*> composers = {
    room.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage")),
    broadcast.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage")),
  };
  for(ChatComposerEdit* composer : composers) {
    QVERIFY(composer != nullptr);
    QVERIFY(!composer->isImagePasteEnabled());

    QImage image(4, 4, QImage::Format_ARGB32);
    image.fill(Qt::red);
    QMimeData imageOnly;
    imageOnly.setImageData(image);
    dropMimeOnComposer(*composer, imageOnly);
    QVERIFY(composer->document()->isEmpty());

    QMimeData imageWithText;
    imageWithText.setImageData(image);
    imageWithText.setText(QStringLiteral("caption"));
    dropMimeOnComposer(*composer, imageWithText);
    QCOMPARE(composer->toPlainText(), QStringLiteral("caption"));
  }
}

QTEST_MAIN(TstChatComposer)
#include "tst_chatcomposer.moc"
