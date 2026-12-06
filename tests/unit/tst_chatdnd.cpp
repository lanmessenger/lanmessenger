// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QtTest>

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QImage>
#include <QMimeData>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextEdit>

#include "core/definitions.h"
#include "core/shared.h"
#include "gui/chat/chatcomposeredit.h"
#include "gui/chat/chatmessageview.h"
#include "gui/chat/chatwindow.h"
#include "messaging/xmlmessage.h"

namespace {

User makeUser(const QString& id, const QString& name, uint caps) {
  return User(id, QStringLiteral("1.0"), QStringLiteral("127.0.0.1"), name, QStringLiteral("chat"),
              QStringLiteral("General"), 0, QString(), QString(), QString::number(caps));
}

QString writeTempFile(QTemporaryDir& dir, const QString& name) {
  QString path = dir.path() + QLatin1Char('/') + name;
  QFile f(path);
  if(!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
    return QString();
  f.write("dnd");
  f.close();
  return path;
}

struct Sent {
  QVector<int> types;
  QStringList paths;
};

void dropOnWindow(lmcChatWindow& window, const QMimeData& mime) {
  QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&window, &enter);
  QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&window, &drop);
}

void dropOnInput(lmcChatWindow& window, const QMimeData& mime, bool* enterAccepted = nullptr,
                 bool* dropAccepted = nullptr) {
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);
  QWidget* viewport = input->viewport();
  QVERIFY(viewport != nullptr);
  QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(viewport, &enter);
  if(enterAccepted)
    *enterAccepted = enter.isAccepted();
  QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(viewport, &drop);
  if(dropAccepted)
    *dropAccepted = drop.isAccepted();
}

} // namespace

class TestChatWindow : public lmcChatWindow {
public:
  bool confirmResult = true;
  bool disconnectOnConfirm = false;
  int confirmCount = 0;
  QStringList imageErrors;

protected:
  bool confirmImageSend(const QString&, const QImage&, qint64) override {
    confirmCount++;
    if(disconnectOnConfirm)
      connectionStateChanged(false);
    return confirmResult;
  }

  void showImageError(const QString& reason) override {
    imageErrors.append(reason);
  }
};

class TstChatDnd : public QObject {
  Q_OBJECT

private slots:
  void fileDropSendsFile();
  void folderDropSendsFolder();
  void folderWithoutFolderCapSwallowed();
  void fileWithoutCapsSwallowed();
  void missingPathSwallowed();
  void httpUrlInsertsText();
  void mixedFolderFirstSendsFileOnly();
  void imagePasteSendsMemoryFile();
  void imagePasteSequentialSendsTwice();
  void imagePasteRefusedSendsNothing();
  void imageDropSendsMemoryFile();
  void imageTooLargeShowsError();
  void imagePasteWithoutCapSwallowed();
  void nullImagePasteSwallowed();
  void imageRejectedNoMemoryFile();
  void imagePostConfirmFailureLogged();
  void imageDropOnLogSendsMemoryFile();
};

void TstChatDnd::fileDropSendsFile() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QString filePath = writeTempFile(dir, QStringLiteral("drop-file.txt"));
  QVERIFY(!filePath.isEmpty());

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(filePath)});
  bool enterAccepted = false;
  dropOnInput(window, mime, &enterAccepted);
  QVERIFY(enterAccepted);
  QCOMPARE(sent.types.size(), 1);
  QCOMPARE(sent.types.at(0), static_cast<int>(MT_File));
  QCOMPARE(sent.paths.at(0), filePath);
  QVERIFY(input->toPlainText().isEmpty());
}

void TstChatDnd::folderDropSendsFolder() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(dir.path())});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 1);
  QCOMPARE(sent.types.at(0), static_cast<int>(MT_Folder));
  QCOMPARE(sent.paths.at(0), dir.path());
}

void TstChatDnd::folderWithoutFolderCapSwallowed() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(dir.path())});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 0);
  QVERIFY(input->toPlainText().isEmpty());
}

void TstChatDnd::fileWithoutCapsSwallowed() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QString filePath = writeTempFile(dir, QStringLiteral("drop-file.txt"));
  QVERIFY(!filePath.isEmpty());

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_None);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(filePath)});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 0);
  QVERIFY(input->toPlainText().isEmpty());
}

void TstChatDnd::missingPathSwallowed() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QString missing = QDir::tempPath() + QStringLiteral("/lmc-dnd-missing.txt");
  QVERIFY(!QFileInfo::exists(missing));
  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(missing)});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 0);
  QVERIFY(input->toPlainText().isEmpty());
}

void TstChatDnd::httpUrlInsertsText() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
  QTextEdit* input = window.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(input != nullptr);

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl(QStringLiteral("https://example.com/"))});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 0);
  QVERIFY(input->toPlainText().contains(QStringLiteral("example.com")));
}

void TstChatDnd::mixedFolderFirstSendsFileOnly() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QString subDirPath = dir.path() + QStringLiteral("/sub");
  QVERIFY(QDir().mkpath(subDirPath));
  QString filePath = writeTempFile(dir, QStringLiteral("drop-file.txt"));
  QVERIFY(!filePath.isEmpty());

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File);
  lmcChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  Sent sent;
  connect(&window, &lmcChatWindow::messageSent, &window,
          [&](MessageType t, QString*, XmlMessage* m) {
            sent.types.append(static_cast<int>(t));
            sent.paths.append(m ? m->data(XN_FILEPATH) : QString());
          });

  QMimeData mime;
  mime.setUrls({QUrl::fromLocalFile(subDirPath), QUrl::fromLocalFile(filePath)});
  dropOnInput(window, mime);
  QCOMPARE(sent.types.size(), 1);
  QCOMPARE(sent.types.at(0), static_cast<int>(MT_File));
  QCOMPARE(sent.paths.at(0), filePath);
}

void TstChatDnd::imagePasteSendsMemoryFile() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);

  struct MemorySent {
    QStringList userIds;
    QStringList fileNames;
    QList<QByteArray> payloads;
  } mem;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString& userId, const QString& fileName, const QByteArray& data) {
            mem.userIds.append(userId);
            mem.fileNames.append(fileName);
            mem.payloads.append(data);
          });

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QMimeData probe;
  probe.setImageData(image);
  QVERIFY(ChatComposerEdit::hasPastedImage(&probe));
  QSignalSpy composerSpy(composer, &ChatComposerEdit::imagePasted);
  QSignalSpy memSpy(&window, &lmcChatWindow::memoryFileRequested);
  emit composer->imagePasted(image);
  QCOMPARE(composerSpy.count(), 1);
  QCOMPARE(memSpy.count(), 1);
  QCOMPARE(mem.userIds.size(), 1);
  QCOMPARE(mem.fileNames.size(), 1);
  QVERIFY(mem.fileNames.at(0).endsWith(QStringLiteral(".png")));
  QCOMPARE(mem.userIds.at(0), QStringLiteral("dndpeer"));
  QVERIFY(!mem.payloads.at(0).isEmpty());
  QImage decoded = QImage::fromData(mem.payloads.at(0), "PNG");
  QVERIFY(!decoded.isNull());
  QCOMPARE(decoded.size(), image.size());
  QCOMPARE(window.confirmCount, 1);
}

void TstChatDnd::imagePasteSequentialSendsTwice() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);
  QSignalSpy memSpy(&window, &lmcChatWindow::memoryFileRequested);

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  emit composer->imagePasted(image);
  QCOMPARE(memSpy.count(), 1);
  emit composer->imagePasted(image);
  QCOMPARE(memSpy.count(), 2);
  QCOMPARE(window.confirmCount, 2);
}

void TstChatDnd::imagePasteRefusedSendsNothing() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.confirmResult = false;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);
  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::green);
  emit composer->imagePasted(image);
  QCOMPARE(window.confirmCount, 1);
  QCOMPARE(memCount, 0);
}

void TstChatDnd::imageDropSendsMemoryFile() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  int memCount = 0;
  QStringList userIds;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString& userId, const QString&, const QByteArray&) {
            memCount++;
            userIds.append(userId);
          });

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QMimeData mime;
  mime.setImageData(image);
  dropOnInput(window, mime);
  QCOMPARE(memCount, 1);
  QCOMPARE(userIds.at(0), QStringLiteral("dndpeer"));
  QCOMPARE(window.confirmCount, 1);
}

void TstChatDnd::imageTooLargeShowsError() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  QImage image(ChatComposerEdit::kMaxPastedImageDim + 1, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QMimeData mime;
  mime.setImageData(image);
  QVERIFY(!ChatComposerEdit::hasPastedImage(&mime));
  emit window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"))->imagePasted(image);
  QCOMPARE(memCount, 0);
  QCOMPARE(window.confirmCount, 0);
  QCOMPARE(window.imageErrors.size(), 1);
  QCOMPARE(window.imageErrors.at(0), QStringLiteral("Image is too large to send."));
}

void TstChatDnd::imagePasteWithoutCapSwallowed() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_None);
  TestChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::blue);
  emit window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"))->imagePasted(image);
  QCOMPARE(memCount, 0);
  QCOMPARE(window.confirmCount, 0);
  QCOMPARE(window.imageErrors.size(), 1);
  QCOMPARE(window.imageErrors.at(0), QStringLiteral("This peer does not support file transfer."));
}

void TstChatDnd::nullImagePasteSwallowed() {
  QMimeData mime;
  mime.setImageData(QImage());
  QVERIFY(!ChatComposerEdit::hasPastedImage(&mime));

  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  lmcChatWindow window;
  window.init(&local, &remote, true);

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  QMetaObject::invokeMethod(&window, "handleImagePaste", Qt::DirectConnection,
                            Q_ARG(QImage, QImage()));
  QCOMPARE(memCount, 0);
}

void TstChatDnd::imageRejectedNoMemoryFile() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);
  QSignalSpy rejectedSpy(composer, &ChatComposerEdit::imagePasteRejected);
  emit composer->imagePasteRejected(ChatComposerEdit::ImagePasteRejection::InvalidImage);
  QCOMPARE(rejectedSpy.count(), 1);
  QCOMPARE(memCount, 0);
  QCOMPARE(window.imageErrors.size(), 1);
  QCOMPARE(window.imageErrors.at(0), QStringLiteral("Image cannot be pasted here."));

  emit composer->imagePasteRejected(ChatComposerEdit::ImagePasteRejection::TooLarge);
  QCOMPARE(memCount, 0);
  QCOMPARE(window.imageErrors.size(), 2);
  QCOMPARE(window.imageErrors.at(1), QStringLiteral("Image is too large to send."));
}

void TstChatDnd::imagePostConfirmFailureLogged() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.disconnectOnConfirm = true;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  int memCount = 0;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString&, const QString&, const QByteArray&) { memCount++; });

  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);
  ChatMessageView* log = window.findChild<ChatMessageView*>();
  QVERIFY(log != nullptr);

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  emit composer->imagePasted(image);
  QCOMPARE(window.confirmCount, 1);
  QCOMPARE(memCount, 0);
  QVERIFY(window.imageErrors.isEmpty());
  QVERIFY(log->plainText().contains(QStringLiteral("This message was not delivered to Peer:")));
  QVERIFY(log->plainText().contains(QStringLiteral("screenshot-")));
  QVERIFY(log->plainText().contains(QStringLiteral(".png")));
}

void TstChatDnd::imageDropOnLogSendsMemoryFile() {
  User local = makeUser(QStringLiteral("me"), QStringLiteral("Me"), UC_File | UC_Folder);
  User remote = makeUser(QStringLiteral("dndpeer"), QStringLiteral("Peer"), UC_File | UC_Folder);
  TestChatWindow window;
  window.init(&local, &remote, true);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));

  int memCount = 0;
  QStringList userIds;
  connect(&window, &lmcChatWindow::memoryFileRequested, &window,
          [&](const QString& userId, const QString&, const QByteArray&) {
            memCount++;
            userIds.append(userId);
          });

  QImage image(8, 8, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QMimeData mime;
  mime.setImageData(image);
  dropOnWindow(window, mime);
  QCOMPARE(memCount, 1);
  QCOMPARE(userIds.at(0), QStringLiteral("dndpeer"));
  QCOMPARE(window.confirmCount, 1);
  QVERIFY(window.imageErrors.isEmpty());

  //  Drop on the log is a send gesture: accompanying text is ignored,
  //  unlike a drop on the input itself.
  ChatComposerEdit* composer = window.findChild<ChatComposerEdit*>(QStringLiteral("txtMessage"));
  QVERIFY(composer != nullptr);
  QMimeData mixed;
  mixed.setImageData(image);
  mixed.setText(QStringLiteral("caption"));
  dropOnWindow(window, mixed);
  QCOMPARE(memCount, 2);
  QCOMPARE(window.confirmCount, 2);
  QVERIFY(composer->toPlainText().isEmpty());
}

QTEST_MAIN(TstChatDnd)
#include "tst_chatdnd.moc"
