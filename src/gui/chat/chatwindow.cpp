// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "chatwindow.h"
#include <QToolBar>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QFileDialog>
#include <QFontDialog>
#include <QColorDialog>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTextCursor>
#include <QTextDocument>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QDesktopServices>
#include <QTimer>
#include <QMimeData>
#include <QDir>
#include <QApplication>
#include <QBuffer>
#include <QImage>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QIcon>
#include <QDateTime>
#include <QtGlobal>
#include "core/iconprovider.h"
#include "core/shared.h"
#include "core/settings.h"
#include "core/stdlocation.h"
#include "core/uidefinitions.h"
#include "core/lmccategories.h"
#include "storage/historystore.h"
#include "messaging/xmlmessage.h"
#include "gui/chat/chatmessageview.h"
#include "gui/chat/chatcomposeredit.h"
#include "gui/widgets/subcontrols.h"
#include "gui/chat/emojipicker.h"
#include "gui/chat/emojipickeraction.h"
#include "gui/chat/chathelper.h"
#include "gui/widgets/actionhelper.h"
#include "gui/widgets/infobar.h"
#include "core/soundplayer.h"

const qint64 pauseTime = 5000;

lmcChatWindow::lmcChatWindow(QWidget* parent, Qt::WindowFlags flags)
    : QWidget(parent, flags) {
  ui.setupUi(this);
  //	Destroy the window when it closes
  setAttribute(Qt::WA_DeleteOnClose, true);
  setAcceptDrops(true);

  pMessageLog = new ChatMessageView(ui.wgtLog);
  ui.logLayout->addWidget(pMessageLog);
  connect(pMessageLog, &ChatMessageView::messageSent, this, &lmcChatWindow::log_sendMessage);
  connect(ui.txtMessage, &ChatComposerEdit::imagePasted, this, &lmcChatWindow::handleImagePaste);
  connect(ui.txtMessage, &ChatComposerEdit::imagePasteRejected, this, &lmcChatWindow::handleImageRejected);

  pMessageLog->installEventFilter(this);
  ui.txtMessage->installEventFilter(this);
  ui.txtMessage->viewport()->installEventFilter(this);
  ui.btnSend->installEventFilter(this);
  connect(ui.btnSend, &QAbstractButton::clicked, this, &lmcChatWindow::btnSend_clicked);
  infoFlag = IT_Ok;

  localId = QString();
  localName = QString();
  peerIds.clear();
  peerNames.clear();
  peerStatuses.clear();
  peerCaps.clear();
  threadId = QString();
  groupMode = false;
  loopbackMode = false;
  loopbackEchoId = QString();
  dataSaved = false;

  chatState = CS_Blank;
  keyStroke = 0;
}

lmcChatWindow::~lmcChatWindow(void) {
}

void lmcChatWindow::init(User* pLocalUser, User* pRemoteUser, bool connected) {
  localId = pLocalUser->id;
  localName = pLocalUser->name;

  peerId = pRemoteUser->id;
  peerIds.insert(peerId, pRemoteUser->id);
  peerNames.insert(peerId, pRemoteUser->name);
  peerStatuses.insert(peerId, pRemoteUser->status);
  peerCaps.insert(peerId, pRemoteUser->caps);

  this->pLocalUser = pLocalUser;

  pMessageLog->localId = localId;
  pMessageLog->peerId = peerId;
  pMessageLog->peerName = pRemoteUser->name;

  //	get the avatar image for the users
  pMessageLog->participantAvatars.insert(localId, pLocalUser->avatarPath);
  pMessageLog->participantAvatars.insert(peerId, pRemoteUser->avatarPath);

  createEmojiMenu();
  createToolBar();

  //	Log takes extra space, composer collapses to its minimum.
  ui.splitter->setStretchFactor(0, 1);
  ui.splitter->setStretchFactor(1, 0);
  QList<int> sizes;
  sizes.append(1);
  sizes.append(0);
  ui.splitter->setSizes(sizes);

  bConnected = connected;
  if(!bConnected)
    showStatus(IT_Disconnected, true);

  int index = Helper::statusIndexFromCode(pRemoteUser->status);
  if(index != -1) {
    setWindowIcon(IconProvider::icon(bubblePic[index]));
    if(statusType[index] == StatusTypeOffline)
      showStatus(IT_Offline, true);
    else if(statusType[index] == StatusTypeAway)
      showStatus(IT_Away, true);
    else if(statusType[index] == StatusTypeBusy)
      showStatus(IT_Busy, true);
  }

  pSoundPlayer = new lmcSoundPlayer();

  pSettings = new lmcSettings();
  pMessageLog->autoFile = pSettings->value(IDS_AUTOFILE, IDS_AUTOFILE_VAL).toBool();
  pMessageLog->fontSizeVal = pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt();
  pMessageLog->allowLinks = pSettings->value(IDS_ALLOWLINKS, IDS_ALLOWLINKS_VAL).toBool();
  pMessageLog->pathToLink = pSettings->value(IDS_PATHTOLINK, IDS_PATHTOLINK_VAL).toBool();
  pMessageLog->trimMessage = pSettings->value(IDS_TRIMMESSAGE, IDS_TRIMMESSAGE_VAL).toBool();
  QFont font = QApplication::font();
  font.fromString(pSettings->value(IDS_FONT, IDS_FONT_VAL).toString());
  messageColor = QApplication::palette().text().color();
  messageColor.setNamedColor(pSettings->value(IDS_COLOR, IDS_COLOR_VAL).toString());
  sendKeyMod = pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool();
  clearOnClose = pSettings->value(IDS_CLEARONCLOSE, IDS_CLEARONCLOSE_VAL).toBool();
  showSendButton = pSettings->value(IDS_SHOWSENDBUTTON, IDS_SHOWSENDBUTTON_VAL).toBool();
  ui.btnSend->setVisible(showSendButton);

  setUIText();

  ui.txtMessage->setComposerBaseFont(font);
  ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
  ui.txtMessage->setFocus();

  //  Theme by name (user dir wins over built-in qrc), mode is Appearance/Mode.
  pMessageLog->setThemeName(pSettings->value(IDS_THEME, IDS_THEME_VAL).toString());
  pMessageLog->setAppearanceMode(
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString());
  pMessageLog->initChat();
  if(!clearOnClose) {
    // restoreMessageLog() clears identity when the tmp file is missing/corrupt;
    // a fresh chat must restore it (shutdown loop reuses one view).
    if(!pMessageLog->restoreMessageLog(QDir(StdLocation::cacheDir()).absoluteFilePath("msg_" + peerId + ".tmp"))) {
      pMessageLog->peerId = peerId;
      pMessageLog->peerName = peerNames.value(peerId);
    }
  }
}

void lmcChatWindow::enableLoopbackEcho(void) {
  loopbackMode = true;
  loopbackEchoId = localId + QStringLiteral("/echo");
  peerNames.insert(loopbackEchoId, peerNames.value(peerId));
  pMessageLog->participantAvatars.insert(loopbackEchoId,
                                         pMessageLog->participantAvatars.value(peerId));
}

QString* lmcChatWindow::loopbackEchoSender(bool loopbackMode, QString* lpszUserId,
                                           const QString& localId, QString* pEchoId) {
  if(loopbackMode && lpszUserId && pEchoId && !pEchoId->isEmpty() &&
     lpszUserId->compare(localId) == 0)
    return pEchoId;
  return lpszUserId;
}

void lmcChatWindow::stop(void) {
  bool saveHistory = pSettings->value(IDS_HISTORY, IDS_HISTORY_VAL).toBool();
  if(pMessageLog->hasData && saveHistory && !dataSaved) {
    if(clearOnClose) {
      QString name =
        !groupMode ? peerNames.value(peerId) : tr("Group Conversation");
      if(HistoryStore::instance()->saveSession(name, QDateTime::currentDateTime(),
                                               pMessageLog->storedMessages()))
        dataSaved = true;
      else
        qCWarning(lmcUi, "ChatWindow: saveSession failed, history not saved");
    } else {
      pMessageLog->saveMessageLog(QDir(StdLocation::cacheDir()).absoluteFilePath("msg_" + peerId + ".tmp"));
    }
  }
}

void lmcChatWindow::receiveMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  QString title;
  int statusIndex;

  //	if lpszUserId is NULL, the message was sent locally
  QString senderId = lpszUserId ? *lpszUserId : localId;
  QString senderName = lpszUserId ? peerNames.value(senderId) : localName;
  QString data;
  //  Status/name/avatar updates below keep addressing the real self id.
  QString* pLogId =
    lmcChatWindow::loopbackEchoSender(loopbackMode, lpszUserId, localId, &loopbackEchoId);
  if(pLogId != lpszUserId)
    senderName = peerNames.value(*pLogId);

  switch(type) {
  case MT_Message:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    if(isHidden() || !isActiveWindow()) {
      pSoundPlayer->play(SE_NewMessage);
      title = tr("%1 says...");
      setWindowTitle(title.arg(senderName));
    }
    break;
  case MT_Broadcast:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    if(isHidden() || !isActiveWindow()) {
      pSoundPlayer->play(SE_NewMessage);
      title = tr("Broadcast from %1");
      setWindowTitle(title.arg(senderName));
    }
    break;
  case MT_ChatState:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    break;
  case MT_Status:
    data = pMessage->data(XN_STATUS);
    statusIndex = Helper::statusIndexFromCode(data);
    if(statusIndex != -1) {
      setWindowIcon(IconProvider::icon(bubblePic[statusIndex]));
      statusType[statusIndex] == StatusTypeOffline ? showStatus(IT_Offline, true) : showStatus(IT_Offline, false);
      statusType[statusIndex] == StatusTypeBusy ? showStatus(IT_Busy, true) : showStatus(IT_Busy, false);
      statusType[statusIndex] == StatusTypeAway ? showStatus(IT_Away, true) : showStatus(IT_Away, false);
      peerStatuses.insert(senderId, data);
    }
    break;
  case MT_Avatar:
    data = pMessage->data(XN_FILEPATH);
    // this message may come with or without user id. NULL user id means avatar change
    // by local user, while non NULL user id means avatar change by a peer.
    pMessageLog->updateAvatar(&senderId, &data);
    if(loopbackMode && senderId.compare(localId) == 0)
      pMessageLog->updateAvatar(&loopbackEchoId, &data);
    break;
  case MT_UserName:
    data = pMessage->data(XN_NAME);
    if(peerNames.contains(senderId)) {
      peerNames.insert(senderId, data);
      pMessageLog->peerName = data;
    }
    if(loopbackMode && senderId.compare(localId) == 0 && peerNames.contains(loopbackEchoId))
      peerNames.insert(loopbackEchoId, data);
    pMessageLog->updateUserName(&senderId, &data);
    if(loopbackMode && senderId.compare(localId) == 0)
      pMessageLog->updateUserName(&loopbackEchoId, &data);
    break;
  case MT_Failed:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    break;
  case MT_File:
  case MT_Folder:
    if(pMessage->data(XN_FILEOP) == FileOpNames[FO_Request]) {
      //	a file request has been received
      appendMessageLog(type, pLogId, &senderName, pMessage);
      if(pMessage->data(XN_MODE) == FileModeNames[FM_Receive] && (isHidden() || !isActiveWindow())) {
        pSoundPlayer->play(SE_NewFile);
        if(type == MT_File)
          title = tr("%1 sends a file...");
        else
          title = tr("%1 sends a folder...");
        setWindowTitle(title.arg(senderName));
      }
    } else {
      // a file message of op other than request has been received
      processFileOp(pMessage);
    }
    break;
  case MT_Depart:
    pMessageLog->abortPendingFileOperations();
    break;
  default:
    break;
  }
}

void lmcChatWindow::connectionStateChanged(bool connected) {
  bConnected = connected;
  bConnected ? showStatus(IT_Disconnected, false) : showStatus(IT_Disconnected, true);
}

void lmcChatWindow::settingsChanged(void) {
  pMessageLog->fontSizeVal = pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt();
  pMessageLog->autoFile = pSettings->value(IDS_AUTOFILE, IDS_AUTOFILE_VAL).toBool();
  sendKeyMod = pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool();
  clearOnClose = pSettings->value(IDS_CLEARONCLOSE, IDS_CLEARONCLOSE_VAL).toBool();
  showSendButton = pSettings->value(IDS_SHOWSENDBUTTON, IDS_SHOWSENDBUTTON_VAL).toBool();
  ui.btnSend->setVisible(showSendButton);
  pSoundPlayer->settingsChanged();
  if(localName.compare(pLocalUser->name) != 0) {
    localName = pLocalUser->name;
    pMessageLog->updateUserName(&localId, &localName);
    if(loopbackMode && !loopbackEchoId.isEmpty())
      pMessageLog->updateUserName(&loopbackEchoId, &localName);
  }

  bool allowLinks = pSettings->value(IDS_ALLOWLINKS, IDS_ALLOWLINKS_VAL).toBool();
  bool pathToLink = pSettings->value(IDS_PATHTOLINK, IDS_PATHTOLINK_VAL).toBool();
  bool trim = pSettings->value(IDS_TRIMMESSAGE, IDS_TRIMMESSAGE_VAL).toBool();
  QString themeName = pSettings->value(IDS_THEME, IDS_THEME_VAL).toString();
  bool lookChanged = false;
  if(themeName.compare(pMessageLog->themeNameString()) != 0) {
    //  Theme switch alone: setThemeName repaints with the new theme,
    //  the log stays (no reloadMessageLog needed).
    pMessageLog->setThemeName(themeName);
    lookChanged = true;
  }
  QString appearanceMode =
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString();
  if(appearanceMode.compare(pMessageLog->appearanceModeString()) != 0) {
    //  Mode switch alone: setAppearanceMode repaints with the new palette,
    //  the log stays (no reloadMessageLog needed).
    pMessageLog->setAppearanceMode(appearanceMode);
    lookChanged = true;
  }
  if(allowLinks != pMessageLog->allowLinks || pathToLink != pMessageLog->pathToLink ||
     trim != pMessageLog->trimMessage) {
    pMessageLog->allowLinks = allowLinks;
    pMessageLog->pathToLink = pathToLink;
    pMessageLog->trimMessage = trim;
    pMessageLog->reloadMessageLog();
    lookChanged = true;
  }
  //  The view repaints only its viewport: siblings (toolbar, input)
  //  need a window-wide update or keep transition artifacts.
  if(lookChanged)
    update();
}

bool lmcChatWindow::eventFilter(QObject* pObject, QEvent* pEvent) {
  if(pObject == ui.txtMessage || pObject == ui.txtMessage->viewport()) {
    QEvent::Type type = pEvent->type();
    if(type == QEvent::DragEnter || type == QEvent::DragMove || type == QEvent::Drop)
      return filterInputFileDrag(static_cast<QDropEvent*>(pEvent), type);
  }
  if(pEvent->type() == QEvent::KeyPress) {
    QKeyEvent* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
    if(pObject == ui.txtMessage) {
      if(pKeyEvent->key() == Qt::Key_Return || pKeyEvent->key() == Qt::Key_Enter) {
        bool keyMod = ((pKeyEvent->modifiers() & Qt::ControlModifier) == Qt::ControlModifier);
        if(keyMod == sendKeyMod) {
          sendMessage();
          setChatState(CS_Active);
          return true;
        }
        // The TextEdit widget does not insert new line when Ctrl+Enter is pressed
        // So we insert a new line manually
        if(keyMod)
          ui.txtMessage->insertPlainText("\n");
      } else if(pKeyEvent->key() == Qt::Key_Escape) {
        close();
        return true;
      }
      keyStroke++;
      setChatState(CS_Composing);
    } else {
      if(pKeyEvent->key() == Qt::Key_Escape) {
        close();
        return true;
      }
    }
  }

  return false;
}

void lmcChatWindow::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::ActivationChange:
    if(isActiveWindow())
      setWindowTitle(getWindowTitle());
    break;
  case QEvent::LanguageChange:
    setUIText();
    break;
  case QEvent::StyleChange: {
    ChatHelper::applyCompactToolBarIcons(ui.toolBar);
    break;
  }
  default:
    break;
  }

  QWidget::changeEvent(pEvent);
}

void lmcChatWindow::closeEvent(QCloseEvent* pEvent) {
  setChatState(CS_Inactive);
  // Call stop() to save history
  stop();
  emit closed(&peerId);

  QWidget::closeEvent(pEvent);
}

void lmcChatWindow::dragEnterEvent(QDragEnterEvent* pEvent) {
  if(fileDropAccepted(pEvent->mimeData()) || ChatComposerEdit::hasImageMime(pEvent->mimeData()))
    pEvent->acceptProposedAction();
}

void lmcChatWindow::dragMoveEvent(QDragMoveEvent* pEvent) {
  if(fileDropHint(pEvent->mimeData()) || ChatComposerEdit::hasImageMime(pEvent->mimeData()))
    pEvent->acceptProposedAction();
}

void lmcChatWindow::dropEvent(QDropEvent* pEvent) {
  const QMimeData* pMime = pEvent->mimeData();
  if(fileDropAccepted(pMime)) {
    handleFileDrop(pMime);
    pEvent->acceptProposedAction();
    return;
  }
  //  Images dropped on the log are a send gesture, like file drops:
  //  decode via the composer's result, then confirm/reject as usual.
  //  Accompanying text is ignored here (unlike a drop on the input).
  if(ChatComposerEdit::hasImageMime(pMime)) {
    const ChatComposerEdit::PastedImageResult result = ChatComposerEdit::pastedImageResult(pMime);
    if(result.status == ChatComposerEdit::PastedImageStatus::Ok)
      handleImagePaste(result.image);
    else if(result.status == ChatComposerEdit::PastedImageStatus::TooLarge)
      handleImageRejected(ChatComposerEdit::ImagePasteRejection::TooLarge);
    else
      handleImageRejected(ChatComposerEdit::ImagePasteRejection::InvalidImage);
    pEvent->acceptProposedAction();
  }
}

bool lmcChatWindow::fileDropAccepted(const QMimeData* pMime) const {
  if(!pMime || !pMime->hasUrls())
    return false;
  uint caps = peerCaps.value(peerId);
  for(const QUrl& url : pMime->urls()) {
    QString path = url.toLocalFile();
    if(path.isEmpty())
      continue;
    QFileInfo fileInfo(path);
    if(!fileInfo.exists())
      continue;
    if(fileInfo.isDir()) {
      if((caps & UC_Folder) == UC_Folder)
        return true;
    } else if(fileInfo.isFile()) {
      if((caps & UC_File) == UC_File)
        return true;
    }
  }
  return false;
}

bool lmcChatWindow::fileDropHint(const QMimeData* pMime) const {
  // Optimistic: type/exists unchecked, Enter/Drop revalidate.
  if(!hasLocalFile(pMime))
    return false;
  uint caps = peerCaps.value(peerId);
  return (caps & (UC_File | UC_Folder)) != 0;
}

bool lmcChatWindow::filterInputFileDrag(QDropEvent* pEvent, QEvent::Type type) {
  const QMimeData* pMime = pEvent->mimeData();
  if(type == QEvent::DragMove) {
    if(fileDropHint(pMime)) {
      pEvent->acceptProposedAction();
      return true;
    }
  } else if(fileDropAccepted(pMime)) {
    if(type == QEvent::Drop)
      handleFileDrop(pMime);
    pEvent->acceptProposedAction();
    return true;
  }
  if(hasLocalFile(pMime))
    return true;
  return false;
}

bool lmcChatWindow::hasLocalFile(const QMimeData* pMime) {
  if(!pMime || !pMime->hasUrls())
    return false;
  for(const QUrl& url : pMime->urls()) {
    if(!url.toLocalFile().isEmpty())
      return true;
  }
  return false;
}

void lmcChatWindow::handleFileDrop(const QMimeData* pMime) {
  if(!pMime)
    return;
  const auto urls = pMime->urls();
  if(urls.isEmpty())
    return;

  uint caps = peerCaps.value(peerId);
  for(const QUrl& url : urls) {
    QString path = url.toLocalFile();
    if(path.isEmpty())
      continue;

    QFileInfo fileInfo(path);
    if(!fileInfo.exists())
      continue;

    if(fileInfo.isFile()) {
      if((caps & UC_File) != UC_File)
        continue;
      sendFile(&path);
    } else if(fileInfo.isDir()) {
      if((caps & UC_Folder) != UC_Folder)
        continue;
      sendFolder(&path);
    }
  }
}

void lmcChatWindow::btnFont_clicked(void) {
  bool ok;
  QFont font = ui.txtMessage->font();
  font.setPointSizeF(ui.txtMessage->fontPointSize());
  QFont newFont = QFontDialog::getFont(&ok, font, this, tr("Select Font"));
  if(ok) {
    ui.txtMessage->setComposerBaseFont(newFont);
    messageFontSet = true;
  }
}

void lmcChatWindow::btnFontColor_clicked(void) {
  QColor color = QColorDialog::getColor(messageColor, this, tr("Select Color"));
  if(color.isValid()) {
    messageColor = color;
    messageColorSet = true;
    ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
    QTextCharFormat format;
    format.setForeground(color);
    ChatHelper::mergeFormatOverDocument(ui.txtMessage, format);
  }
}

void lmcChatWindow::btnFile_clicked(void) {
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  // E2E (Robot through the in-process lmc-agent) cannot drive the
  // platform-native open panel (NSOpenPanel on macOS is outside the Qt
  // object tree): force the Qt dialog when the harness asks for it.
  // Unset => production behavior on every OS.
  QFileDialog::Options options;
  if(!qEnvironmentVariableIsEmpty("LMC_NON_NATIVE_DIALOGS"))
    options |= QFileDialog::DontUseNativeDialog;
  QString fileName = QFileDialog::getOpenFileName(this, QString(), dir, QString(), nullptr, options);
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(fileName).dir().absolutePath());
    sendFile(&fileName);
  }
}

void lmcChatWindow::btnFolder_clicked(void) {
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  QString path = QFileDialog::getExistingDirectory(this, QString(), dir, QFileDialog::ShowDirsOnly);
  if(!path.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(path).absolutePath());
    sendFolder(&path);
  }
}

void lmcChatWindow::btnSave_clicked(void) {
  QString dir = pSettings->value(IDS_SAVEPATH, IDS_SAVEPATH_VAL).toString();
  QString fileName = QFileDialog::getSaveFileName(this, tr("Save Conversation"), dir,
                                                  "HTML File (*.html);;Text File (*.txt)");
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_SAVEPATH, QFileInfo(fileName).dir().absolutePath());
    QFile file(fileName);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
      return;
    QTextStream stream(&file);
    Helper::setUtf8Stream(stream);
    stream.setGenerateByteOrderMark(true);
    if(fileName.endsWith(".html", Qt::CaseInsensitive))
      stream << pMessageLog->prepareMessageLogForSave();
    else
      stream << pMessageLog->prepareMessageLogForSave(TextFormat);
    file.close();
  }
}

void lmcChatWindow::btnHistory_clicked(void) {
  emit showHistory();
}

void lmcChatWindow::btnTransfers_clicked(void) {
  emit showTransfers();
}

void lmcChatWindow::btnSend_clicked(void) {
  sendMessage();
  setChatState(CS_Active);
}

void lmcChatWindow::emojiAction_triggered(void) {
  if(nEmoji < 0)
    return;
  const QString emoji = EmojiPicker::emojiAt(nEmoji);
  nEmoji = -1;
  if(emoji.isEmpty())
    return;
  ui.txtMessage->insertPlainText(emoji);
}

void lmcChatWindow::log_sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  emit messageSent(type, lpszUserId, pMessage);
}

void lmcChatWindow::checkChatState(void) {
  if(keyStroke > snapKeyStroke) {
    snapKeyStroke = keyStroke;
    QTimer::singleShot(pauseTime, this, &lmcChatWindow::checkChatState);
    return;
  }

  if(ui.txtMessage->document()->isEmpty())
    setChatState(CS_Active);
  else
    setChatState(CS_Paused);
}

void lmcChatWindow::createEmojiMenu(void) {
  pEmojiAction = new EmojiPickerAction(this, &nEmoji);
  connect(pEmojiAction, &QAction::triggered, this, &lmcChatWindow::emojiAction_triggered);

  pEmojiMenu = new QMenu(this);
  pEmojiMenu->addAction(pEmojiAction);
}

void lmcChatWindow::createToolBar(void) {
  QToolBar* pToolBar = ui.toolBar;
  pToolBar->setMovable(false);
  pToolBar->setFloatable(false);
  pToolBar->setContextMenuPolicy(Qt::PreventContextMenu);
  ChatHelper::applyCompactToolBarIcons(pToolBar);

  pFontAction = ActionHelper::createAction(pToolBar, "Change Font...", this, &lmcChatWindow::btnFont_clicked,
                                           IconProvider::icon(IconId::Font));
  pFontColorAction = ActionHelper::createAction(pToolBar, "Change Color...", this,
                                                &lmcChatWindow::btnFontColor_clicked,
                                                IconProvider::icon(IconId::FontColor));

  pToolBar->addSeparator();

  pbtnEmoji = new lmcToolButton(pToolBar);
  pbtnEmoji->setObjectName(QStringLiteral("btnEmoji"));
  pbtnEmoji->setIcon(IconProvider::icon(IconId::Smiley));
  pbtnEmoji->setPopupMode(QToolButton::InstantPopup);
  pbtnEmoji->setMenu(pEmojiMenu);
  pToolBar->addWidget(pbtnEmoji);

  pToolBar->addSeparator();

  pFileAction = ActionHelper::createAction(pToolBar, "Send A &File...", this, &lmcChatWindow::btnFile_clicked,
                                           IconProvider::icon(IconId::SendFile), QKeySequence::Open);
  bool fileCap = ((peerCaps.value(peerId) & UC_File) == UC_File);
  pFileAction->setEnabled(fileCap);
  pFolderAction = ActionHelper::createAction(pToolBar, "Send A Fol&der...", this, &lmcChatWindow::btnFolder_clicked,
                                             IconProvider::icon(IconId::SendFolder));
  bool folderCap = ((peerCaps.value(peerId) & UC_Folder) == UC_Folder);
  pFolderAction->setEnabled(folderCap);

  pToolBar->addSeparator();

  pSaveAction = ActionHelper::createAction(pToolBar, "&Save As...", this, &lmcChatWindow::btnSave_clicked,
                                           IconProvider::icon(IconId::Save), QKeySequence::Save);
  pSaveAction->setEnabled(false);

  QWidget* pSpacer = new QWidget(pToolBar);
  pSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  pToolBar->addWidget(pSpacer);

  pTransferAction = ActionHelper::createAction(pToolBar, "File &Transfers", this,
                                               &lmcChatWindow::btnTransfers_clicked,
                                               IconProvider::icon(IconId::Transfer),
                                               QKeySequence(Qt::CTRL | Qt::Key_J));
  pHistoryAction = ActionHelper::createAction(pToolBar, "&History", this, &lmcChatWindow::btnHistory_clicked,
                                              IconProvider::icon(IconId::History),
                                              QKeySequence(Qt::CTRL | Qt::Key_H));
}

void lmcChatWindow::setUIText(void) {
  ui.retranslateUi(this);

  setWindowTitle(getWindowTitle());

  pFileAction->setText(tr("Send A &File..."));
  pFolderAction->setText(tr("Send A Fol&der..."));
  pSaveAction->setText(tr("&Save As..."));
  pHistoryAction->setText(tr("&History"));
  pTransferAction->setText(tr("File &Transfers"));
  if(!groupMode) {
    QString toolTip = tr("Send a file to %1");
    pFileAction->setToolTip(toolTip.arg(peerNames.value(peerId)));
    toolTip = tr("Send a folder to %1");
    pFolderAction->setToolTip(toolTip.arg(peerNames.value(peerId)));
  }
  pSaveAction->setToolTip(tr("Save this conversation"));
  pHistoryAction->setToolTip(tr("View History"));
  pTransferAction->setToolTip(tr("View File Transfers"));
  ui.btnSend->setText(tr("Send"));
  ui.btnSend->setToolTip(tr("Send message"));
  pFontAction->setText(tr("Change Font..."));
  pFontAction->setToolTip(tr("Change message font"));
  pFontColorAction->setText(tr("Change Color..."));
  pFontColorAction->setToolTip(tr("Change message text color"));
  pbtnEmoji->setToolTip(tr("Insert Emoji"));

  showStatus(IT_Ok, true); //	this will force the info label to retranslate
}

void lmcChatWindow::sendMessage(void) {
  if(ui.txtMessage->document()->isEmpty())
    return;

  if(bConnected) {
    QString szMessage(ui.txtMessage->toPlainText());

    QFont font = ui.txtMessage->font();
    font.setPointSizeF(ui.txtMessage->fontPointSize());

    MessageType type = groupMode ? MT_GroupMessage : MT_Message;
    XmlMessage xmlMessage;
    xmlMessage.addHeader(XN_TIME, QString::number(QDateTime::currentDateTime().toMSecsSinceEpoch()));
    if(messageFontSet)
      xmlMessage.addData(XN_FONT, font.toString());
    if(messageColorSet)
      xmlMessage.addData(XN_COLOR, messageColor.name());
    if(groupMode) {
      xmlMessage.addData(XN_THREAD, threadId);
      xmlMessage.addData(XN_GROUPMESSAGE, szMessage);
    } else
      xmlMessage.addData(XN_MESSAGE, szMessage);

    appendMessageLog(MT_Message, &localId, &localName, &xmlMessage);

    QHash<QString, QString>::const_iterator index = peerIds.constBegin();
    while(index != peerIds.constEnd()) {
      QString userId = index.value();
      emit messageSent(type, &userId, &xmlMessage);
      index++;
    }

    //  One-shot override: an explicitly chosen font/color applies to this
    //  message only, then the composer falls back to the settings defaults.
    if(messageFontSet || messageColorSet) {
      QFont defaultFont = QApplication::font();
      defaultFont.fromString(pSettings->value(IDS_FONT, IDS_FONT_VAL).toString());
      ui.txtMessage->setComposerBaseFont(defaultFont);
      messageFontSet = false;
      messageColor = QApplication::palette().text().color();
      messageColor.setNamedColor(pSettings->value(IDS_COLOR, IDS_COLOR_VAL).toString());
      messageColorSet = false;
      ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
    }
  } else
    appendMessageLog(MT_Error, NULL, NULL, NULL);

  ui.txtMessage->clear();
  ui.txtMessage->setFocus();
}

void lmcChatWindow::sendFile(QString* lpszFilePath) {
  sendObject(MT_File, lpszFilePath);
}

void lmcChatWindow::sendFolder(QString* lpszFolderPath) {
  sendObject(MT_Folder, lpszFolderPath);
}

void lmcChatWindow::sendObject(MessageType type, QString* lpszPath) {
  if(bConnected) {
    XmlMessage xmlMessage;
    xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
    xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
    xmlMessage.addData(XN_FILEPATH, *lpszPath);

    QString userId = peerIds.value(peerId);
    emit messageSent(type, &userId, &xmlMessage);
  } else
    appendMessageLog(MT_Error, NULL, NULL, NULL);
}

void lmcChatWindow::handleImagePaste(const QImage& image) {
  if(image.isNull())
    return;
  if(image.width() > ChatComposerEdit::kMaxPastedImageDim ||
     image.height() > ChatComposerEdit::kMaxPastedImageDim ||
     image.sizeInBytes() > ChatComposerEdit::kMaxPastedImageBytes) {
    showImageError(tr("Image is too large to send."));
    return;
  }
  QString reason;
  if(!canSendImage(&reason)) {
    showImageError(reason);
    return;
  }
  const QString fileName = QStringLiteral("screenshot-%1-%2.png").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmsszzz")), Helper::getUuid().left(8));
  //  Encode after confirm: no wasted work on cancelled dialogs.
  if(!confirmImageSend(fileName, image, image.sizeInBytes()))
    return;
  //  Sync encode, bounded by the 64MB/10000px caps above; async offload is a tracked follow-up.
  //  Failures from here on are post-confirmation: log row, no second dialog.
  QByteArray pngData;
  QBuffer buffer(&pngData);
  if(!buffer.open(QIODevice::WriteOnly)) {
    appendImageFailed(fileName);
    return;
  }
  if(!image.save(&buffer, "PNG") || pngData.isEmpty()) {
    appendImageFailed(fileName);
    return;
  }
  buffer.close();
  if(pngData.size() > ChatComposerEdit::kMaxPastedImageBytes) {
    appendImageFailed(fileName, pngData.size());
    return;
  }
  sendMemoryFile(fileName, pngData);
}

void lmcChatWindow::handleImageRejected(ChatComposerEdit::ImagePasteRejection reason) {
  if(reason == ChatComposerEdit::ImagePasteRejection::TooLarge)
    showImageError(tr("Image is too large to send."));
  else
    showImageError(tr("Image cannot be pasted here."));
}

bool lmcChatWindow::confirmImageSend(const QString& fileName, const QImage& image, qint64 byteSize) {
  QMessageBox confirm(QMessageBox::Question, tr("Send image?"),
                      tr("Send %1 (about %2, %3x%4) to %5?")
                        .arg(fileName, Helper::formatSize(byteSize))
                        .arg(image.width())
                        .arg(image.height())
                        .arg(peerNames.value(peerId)),
                      QMessageBox::NoButton, this);
  static constexpr int kPreviewMaxSide = 256;
  QImage preview = image;
  if(preview.width() > kPreviewMaxSide || preview.height() > kPreviewMaxSide)
    preview = preview.scaled(kPreviewMaxSide, kPreviewMaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  confirm.setIconPixmap(QPixmap::fromImage(preview));
  QPushButton* sendButton = confirm.addButton(tr("Send"), QMessageBox::AcceptRole);
  confirm.addButton(QMessageBox::Cancel);
  confirm.setDefaultButton(QMessageBox::Cancel);
  confirm.exec();
  return confirm.clickedButton() == sendButton;
}

bool lmcChatWindow::canSendImage(QString* reason) {
  Q_ASSERT(reason != nullptr);
  if(!reason)
    return false;
  //  Defensive: groupMode is never set on this (1-1 only) window today.
  if(groupMode) {
    *reason = tr("Images cannot be sent in group chats.");
    return false;
  }
  if(!bConnected) {
    *reason = tr("You are no longer connected.");
    return false;
  }
  if((peerCaps.value(peerId) & UC_File) != UC_File) {
    *reason = tr("This peer does not support file transfer.");
    return false;
  }
  if(peerIds.value(peerId).isEmpty()) {
    *reason = tr("Cannot determine the recipient.");
    return false;
  }
  return true;
}

void lmcChatWindow::showImageError(const QString& reason) {
  QMessageBox::warning(this, tr("Cannot send image"), reason);
}

void lmcChatWindow::appendImageFailed(const QString& fileName, qint64 size) {
  //  Same shape as lmcMessaging::emitMemoryFailed, for failures that happen
  //  in this window after confirmation and never reach the messaging layer.
  XmlMessage failed;
  failed.addData(XN_FILENAME, fileName);
  if(size >= 0)
    failed.addData(XN_FILESIZE, QString::number(size));
  failed.addData(XN_MESSAGE, fileName);
  QString userId = peerIds.value(peerId);
  QString userName = peerNames.value(peerId);
  appendMessageLog(MT_Failed, &userId, &userName, &failed);
}

void lmcChatWindow::sendMemoryFile(const QString& fileName, const QByteArray& data) {
  QString reason;
  if(fileName.isEmpty() || data.isEmpty()) {
    appendImageFailed(fileName);
    return;
  }
  //  Recheck after the confirm dialog: the peer may have gone away.
  if(!canSendImage(&reason)) {
    appendImageFailed(fileName, data.size());
    return;
  }
  emit memoryFileRequested(peerIds.value(peerId), fileName, data);
}

void lmcChatWindow::processFileOp(XmlMessage* pMessage) {
  int fileOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));
  QString fileId = pMessage->data(XN_FILEID);

  switch(fileOp) {
  case FO_Cancel:
  case FO_Accept:
  case FO_Decline:
  case FO_Error:
  case FO_Abort:
  case FO_Complete:
    updateFileMessage((FileMode)fileMode, (FileOp)fileOp, fileId);
    break;
  default:
    break;
  }
}

void lmcChatWindow::appendMessageLog(MessageType type, QString* lpszUserId, QString* lpszUserName, XmlMessage* pMessage) {
  pMessageLog->appendMessageLog(type, lpszUserId, lpszUserName, pMessage);
  if(!pSaveAction->isEnabled())
    pSaveAction->setEnabled(pMessageLog->hasData);
}

void lmcChatWindow::updateFileMessage(FileMode mode, FileOp op, QString fileId) {
  pMessageLog->updateFileMessage(mode, op, fileId);
}

void lmcChatWindow::showStatus(int flag, bool add) {
  infoFlag = add ? infoFlag | flag : infoFlag & ~flag;

  // TODO
  //	int relScrollPos = pMessageLog->page()->mainFrame()->scrollBarMaximum(Qt::Vertical) -
  //			pMessageLog->page()->mainFrame()->scrollBarValue(Qt::Vertical);

  if(infoFlag & IT_Disconnected) {
    ui.lblInfo->showMessage(lmcInfoBar::Info, tr("You are no longer connected."));
  } else if(!groupMode && (infoFlag & IT_Offline)) {
    QString msg = tr("%1 is offline.");
    ui.lblInfo->showMessage(lmcInfoBar::Info, msg.arg(peerNames.value(peerId)));
  } else if(!groupMode && (infoFlag & IT_Away)) {
    QString msg = tr("%1 is away.");
    ui.lblInfo->showMessage(lmcInfoBar::Warning, msg.arg(peerNames.value(peerId)));
  } else if(!groupMode && (infoFlag & IT_Busy)) {
    QString msg = tr("%1 is busy. You may be interrupting.");
    ui.lblInfo->showMessage(lmcInfoBar::Error, msg.arg(peerNames.value(peerId)));
  } else {
    ui.lblInfo->clear();
  }

  // TODO
  //	int scrollPos = pMessageLog->page()->mainFrame()->scrollBarMaximum(Qt::Vertical) - relScrollPos;
  //	pMessageLog->page()->mainFrame()->setScrollBarValue(Qt::Vertical, scrollPos);
}

QString lmcChatWindow::getWindowTitle(void) {
  QString title = QString();

  QHash<QString, QString>::const_iterator index = peerNames.constBegin();
  while(index != peerNames.constEnd()) {
    title.append(index.value() + ", ");
    index++;
  }

  //	remove the final comma and space
  title.remove(title.length() - 2, 2);
  title.append(" - ");
  title.append(tr("Conversation"));
  return title;
}

void lmcChatWindow::setChatState(ChatState newChatState) {
  if(chatState == newChatState)
    return;

  bool bNotify = false;

  switch(newChatState) {
  case CS_Active:
  case CS_Inactive:
    chatState = newChatState;
    bNotify = true;
    break;
  case CS_Composing:
    chatState = newChatState;
    bNotify = true;
    snapKeyStroke = keyStroke;
    QTimer::singleShot(pauseTime, this, &lmcChatWindow::checkChatState);
    break;
  case CS_Paused:
    if(chatState != CS_Inactive) {
      chatState = newChatState;
      bNotify = true;
    }
    break;
  default:
    break;
  }

  // send a chat state message
  if(bNotify && bConnected) {
    XmlMessage xmlMessage;
    if(groupMode)
      xmlMessage.addData(XN_THREAD, threadId);
    xmlMessage.addData(XN_CHATSTATE, ChatStateNames[chatState]);

    QHash<QString, QString>::const_iterator index = peerIds.constBegin();
    while(index != peerIds.constEnd()) {
      QString userId = index.value();
      emit messageSent(MT_ChatState, &userId, &xmlMessage);
      index++;
    }
  }
}
