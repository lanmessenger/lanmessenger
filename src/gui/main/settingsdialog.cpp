// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "settingsdialog.h"
#include <QUrl>
#include <QSystemTrayIcon>
#include <QLocale>
#include <QMessageBox>
#include <QFileDialog>
#include <QFontDialog>
#include <QColorDialog>
#include <QFileInfo>
#include <QDesktopServices>
#include <QListWidget>
#include <QApplication>
#include <QPalette>
#include <QIcon>
#include "core/iconprovider.h"
#include "core/shared.h"
#include "core/lmccategories.h"
#include "core/settings.h"
#include "core/stdlocation.h"
#include "core/soundplayer.h"
#include "app/application.h"
#include "storage/historystore.h"
#include "gui/chat/chatmessageview.h"

lmcSettingsDialog::lmcSettingsDialog(QWidget* parent, Qt::WindowFlags flags)
    : QDialog(parent, flags) {
  ui.setupUi(this);
  //	remove the help button from window button group
  setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
  //	Destroy the window when it closes
  setAttribute(Qt::WA_DeleteOnClose, true);

  pMessageLog = new ChatMessageView(ui.fraMessageLog);
  ui.logLayout->addWidget(pMessageLog);

  statusTimerId = 0;
  statusNow = 0;

  connect(ui.lvCategories, &QListWidget::currentRowChanged, this, &lmcSettingsDialog::lvCategories_currentRowChanged);
  connect(ui.btnOK, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnOk_clicked);
  connect(ui.chkAllowLinks, &QAbstractButton::toggled, this, &lmcSettingsDialog::chkAllowLinks_toggled);
  connect(ui.rdbSysHistoryPath, &QAbstractButton::toggled, this, &lmcSettingsDialog::rdbSysHistoryPath_toggled);
  connect(ui.btnHistoryPath, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnHistoryPath_clicked);
  connect(ui.btnFilePath, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnFilePath_clicked);
  connect(ui.btnClearHistory, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnClearHistory_clicked);
  connect(ui.btnClearFileHistory, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnClearFileHistory_clicked);
  connect(ui.btnViewFiles, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnViewFiles_clicked);
  connect(ui.chkSound, &QAbstractButton::toggled, this, &lmcSettingsDialog::chkSound_toggled);
  connect(ui.chkAutoShowFile, &QAbstractButton::toggled, this, &lmcSettingsDialog::chkAutoShowFile_toggled);
  connect(ui.btnFont, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnFont_clicked);
  connect(ui.btnColor, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnColor_clicked);
  connect(ui.btnReset, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnReset_clicked);
  connect(ui.cboTheme, &QComboBox::currentIndexChanged, this, &lmcSettingsDialog::refreshPreview);
  connect(ui.cboMode, &QComboBox::currentIndexChanged, this, &lmcSettingsDialog::refreshPreview);
  connect(ui.cboFontSize, &QComboBox::currentIndexChanged, this,
          &lmcSettingsDialog::refreshPreview);
  connect(ui.lvBroadcasts, &QListWidget::currentRowChanged, this, &lmcSettingsDialog::lvBroadcasts_currentRowChanged);
  connect(ui.txtBroadcast, &QLineEdit::textEdited, this, &lmcSettingsDialog::txtBroadcast_textEdited);
  connect(ui.txtBroadcast, &QLineEdit::returnPressed, this, &lmcSettingsDialog::btnAddBroadcast_clicked);
  connect(ui.btnAddBroadcast, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnAddBroadcast_clicked);
  connect(ui.btnDeleteBroadcast, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnDeleteBroadcast_clicked);
  connect(ui.lvSounds, &QListWidget::currentRowChanged, this, &lmcSettingsDialog::lvSounds_currentRowChanged);
  connect(ui.btnPlaySound, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnPlaySound_clicked);
  connect(ui.btnSoundPath, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnSoundPath_clicked);
  connect(ui.btnResetSounds, &QAbstractButton::clicked, this, &lmcSettingsDialog::btnResetSounds_clicked);
}

lmcSettingsDialog::~lmcSettingsDialog(void) {
}

void lmcSettingsDialog::init(void) {
  QMap<QString, QString> languages;
  //	Loop through available languages and add them to a map. This ensures that
  //	the languages are sorted alphabetically. After that add the sorted items
  //	to the combo box.
  for(int index = 0; index < Application::availableLanguages().count(); index++) {
    QString langCode = Application::availableLanguages().value(index);
    QLocale locale(langCode);
    QString language = QLocale::languageToString(locale.language());
    languages.insert(language, langCode);
  }
  for(int index = 0; index < languages.count(); index++)
    ui.cboLanguage->addItem(languages.keys().value(index), languages.values().value(index));

  ui.cboFontSize->blockSignals(true);
  for(int index = 0; index < FS_COUNT; index++)
    ui.cboFontSize->addItem(lmcStrings::fontSize()[index], index);
  ui.cboFontSize->blockSignals(false);

  for(int index = 0; index < SE_Max; index++) {
    QListWidgetItem* pListItem = new QListWidgetItem(ui.lvSounds);
    pListItem->setText(lmcStrings::soundDesc()[index]);
    pListItem->setData(Qt::UserRole, soundFile[index]);
    pListItem->setCheckState(IDS_SOUNDEVENT_VAL);
  }

  for(int index = 0; index < ULV_Max; index++)
    ui.cboUserListView->addItem(lmcStrings::userListView()[index], index);

  //  The first addItem auto-selects index 0 and emits currentIndexChanged,
  //  but pSettings does not exist yet, so keep refreshPreview quiet here.
  ui.cboMode->blockSignals(true);
  ui.cboMode->addItem(tr("System"), QStringLiteral("system"));
  ui.cboMode->addItem(tr("Light"), QStringLiteral("light"));
  ui.cboMode->addItem(tr("Dark"), QStringLiteral("dark"));
  ui.cboMode->blockSignals(false);

  fontSize = 0;
  font = QApplication::font();
  color = QApplication::palette().text().color();
  ui.lvCategories->setCurrentRow(0);

  setWindowIcon(QIcon(IDR_APPICON));

  ui.lvCategories->setIconSize(QSize(32, 32));
  ui.lvCategories->item(0)->setIcon(IconProvider::icon(IconId::SettingsGeneral));
  ui.lvCategories->item(1)->setIcon(IconProvider::icon(IconId::SettingsAccount));
  ui.lvCategories->item(2)->setIcon(IconProvider::icon(IconId::SettingsMessage));
  ui.lvCategories->item(3)->setIcon(IconProvider::icon(IconId::SettingsHistory));
  ui.lvCategories->item(4)->setIcon(IconProvider::icon(IconId::SettingsAlert));
  ui.lvCategories->item(5)->setIcon(IconProvider::icon(IconId::SettingsNetwork));
  ui.lvCategories->item(6)->setIcon(IconProvider::icon(IconId::SettingsTransfer));
  ui.lvCategories->item(7)->setIcon(IconProvider::icon(IconId::SettingsTheme));
  ui.lvCategories->item(8)->setIcon(IconProvider::icon(IconId::SettingsHotkey));

  setPageHeaderStyle(ui.lblGeneralPage);
  setPageHeaderStyle(ui.lblAccountPage);
  setPageHeaderStyle(ui.lblMessagesPage);
  setPageHeaderStyle(ui.lblHistoryPage);
  setPageHeaderStyle(ui.lblAlertsPage);
  setPageHeaderStyle(ui.lblNetworkPage);
  setPageHeaderStyle(ui.lblFileTransferPage);
  setPageHeaderStyle(ui.lblThemePage);
  setPageHeaderStyle(ui.lblHotkeysPage);

  ui.btnPlaySound->setIcon(IconProvider::icon(IconId::Play));

  pPortValidator = new QIntValidator(1, 65535, this);
  ui.txtUDPPort->setValidator(pPortValidator);
  ui.txtTCPPort->setValidator(pPortValidator);

  ipRegExp = QRegularExpression(QRegularExpression::anchoredPattern("\\b(?:(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\.){3}(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\b"));
  pIpValidator = new QRegularExpressionValidator(ipRegExp, this);
  ui.txtMulticast->setValidator(pIpValidator);

  pMessageLog->setAutoScroll(false);

  pSettings = new lmcSettings();
  setUIText();
  loadSettings();
}

void lmcSettingsDialog::settingsChanged(void) {
  loadSettings();
}

void lmcSettingsDialog::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::LanguageChange:
    setUIText();
    break;
  default:
    break;
  }

  QDialog::changeEvent(pEvent);
}

void lmcSettingsDialog::timerEvent(QTimerEvent* event) {
  if(event->timerId() == statusTimerId) {
    XmlMessage msg;
    msg.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
    QString userId = "Jack";
    QString userName = "Jack";
    msg.removeData(XN_MESSAGE);
    switch(statusNow++) {
    case 0:
      msg.addData(XN_CHATSTATE, "");
      break;
    case 1:
      msg.addData(XN_CHATSTATE, "composing");
      break;
    default:
      msg.addData(XN_CHATSTATE, "paused");
      statusNow = 0;
      break;
    }
    pMessageLog->appendMessageLog(MT_ChatState, &userId, &userName, &msg, true);
  }
}

void lmcSettingsDialog::lvCategories_currentRowChanged(int currentRow) {
  ui.stackedWidget->setCurrentIndex(currentRow);
}

void lmcSettingsDialog::btnOk_clicked(void) {
  saveSettings();
}

void lmcSettingsDialog::chkAllowLinks_toggled(bool checked) {
  Q_UNUSED(checked);

  ui.chkPathToLink->setEnabled(ui.chkAllowLinks->isChecked());
}

void lmcSettingsDialog::rdbSysHistoryPath_toggled(bool checked) {
  ui.txtHistoryPath->setEnabled(!checked);
  ui.btnHistoryPath->setEnabled(!checked);

  if(!checked)
    ui.txtHistoryPath->setText(StdLocation::historyDatabase());
  else
    ui.txtHistoryPath->clear();
}

void lmcSettingsDialog::btnHistoryPath_clicked(void) {
  QString historyPath = QFileDialog::getSaveFileName(this, tr("Save History"),
                                                     ui.txtHistoryPath->text(), "Messenger DB (*.db)");
  if(!historyPath.isEmpty())
    ui.txtHistoryPath->setText(historyPath);
}

void lmcSettingsDialog::btnFilePath_clicked(void) {
  QString filePath = QFileDialog::getExistingDirectory(this, tr("Select folder"),
                                                       ui.txtFilePath->text(), QFileDialog::ShowDirsOnly);
  if(!filePath.isEmpty())
    ui.txtFilePath->setText(filePath);
}

void lmcSettingsDialog::btnClearHistory_clicked(void) {
  // Still emit: views must resync to the store state, not a phantom empty list.
  if(!HistoryStore::instance()->clearSessions())
    qCWarning(lmcApp(), "Settings: clearSessions failed, views resync to stored data");
  emit historyCleared();
}

void lmcSettingsDialog::btnClearFileHistory_clicked(void) {
  if(!HistoryStore::instance()->clearTransfers())
    qCWarning(lmcApp(), "Settings: clearTransfers failed, views resync to stored data");
  emit fileHistoryCleared();
}

void lmcSettingsDialog::chkSound_toggled(bool checked) {
  ui.lvSounds->setEnabled(checked);
}

void lmcSettingsDialog::chkAutoShowFile_toggled(bool checked) {
  ui.rdbFileTop->setEnabled(checked);
  ui.rdbFileBottom->setEnabled(checked);
}

void lmcSettingsDialog::btnViewFiles_clicked(void) {
  QDesktopServices::openUrl(QUrl::fromLocalFile(ui.txtFilePath->text()));
}

void lmcSettingsDialog::btnFont_clicked(void) {
  bool ok;
  QFont newFont = QFontDialog::getFont(&ok, font, this, tr("Select Font"));
  if(ok)
    font = newFont;
}

void lmcSettingsDialog::btnColor_clicked(void) {
  QColor newColor = QColorDialog::getColor(color, this, tr("Select Color"));
  if(newColor.isValid())
    color = newColor;
}

void lmcSettingsDialog::btnReset_clicked(void) {
  QString message = tr("Are you sure you want to reset your %1 preferences?");
  if(QMessageBox::question(this, tr("Reset Preferences"), message.arg(lmcStrings::appName()), QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes) {
    QFile::remove(pSettings->fileName());
    pSettings->sync();
    accept();
  }
}

void lmcSettingsDialog::refreshPreview(void) {
  //  The preview renders mock messages with the selected theme and mode.
  int sizeFromUi = ui.cboFontSize->currentIndex();
  if(sizeFromUi >= FS_SMALL && sizeFromUi < FS_COUNT)
    pMessageLog->fontSizeVal = sizeFromUi;
  else if(pSettings)
    pMessageLog->fontSizeVal =
      qBound(FS_SMALL, pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt(), FS_LARGE);
  else
    pMessageLog->fontSizeVal = FS_MEDIUM;
  pMessageLog->localId = "Myself";
  pMessageLog->peerId = "Jack";
  QString themeName = ui.cboTheme->currentData().toString();
  if(themeName.isEmpty() && pSettings)
    themeName = pSettings->value(IDS_THEME, IDS_THEME_VAL).toString();
  QString appearanceMode = ui.cboMode->currentData().toString();
  if(appearanceMode.isEmpty() && pSettings)
    appearanceMode =
      pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString();
  pMessageLog->setThemeName(themeName);
  pMessageLog->setAppearanceMode(appearanceMode);
  pMessageLog->initChat();

  XmlMessage msg;
  msg.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));

  QString userId = "Jack";
  QString userName = "Jack";

  msg.addData(XN_MESSAGE, "Hello, this is an incoming message.");
  pMessageLog->appendMessageLog(MT_Message, &userId, &userName, &msg, true);

  msg.removeData(XN_MESSAGE);
  msg.addData(XN_MESSAGE, "Hello, this is a consecutive incoming message with a link: "
                          "https://example.com");
  pMessageLog->appendMessageLog(MT_Message, &userId, &userName, &msg, true);

  msg.removeData(XN_MESSAGE);
  msg.addData(XN_BROADCAST, "This is a broadcast message!");
  pMessageLog->appendMessageLog(MT_Broadcast, &userId, &userName, &msg, true);

  userId = "Myself";
  userName = "Myself";

  msg.removeData(XN_BROADCAST);
  msg.addData(XN_MESSAGE, "Hi, this is an outgoing message.");
  pMessageLog->appendMessageLog(MT_Message, &userId, &userName, &msg, true);

  msg.removeData(XN_MESSAGE);
  msg.addData(XN_MESSAGE, "Hi, this is a consecutive outgoing message with a link: "
                          "https://example.com");
  pMessageLog->appendMessageLog(MT_Message, &userId, &userName, &msg, true);

  userId = "Jack";
  userName = "Jack";

  pMessageLog->autoFile = false;
  XmlMessage fileMsg;
  auto fileId = Helper::getUuid();
  fileMsg.addData(XN_FILEPATH, "C:\\unreal file path\\file name.txt");
  fileMsg.addData(XN_FILEID, fileId);
  fileMsg.addData(XN_MODE, FileModeNames[FileMode::FM_Receive]);
  fileMsg.addData(XN_FILENAME, "test_file.txt");
  fileMsg.addData(XN_FILESIZE, "800000");
  fileMsg.addData(XN_FILEOP, FileOpNames[FileOp::FO_Request]);
  bool bReload = true;
#ifndef QT_NO_DEBUG
  bReload = false;
#endif
  pMessageLog->appendMessageLog(MT_File, &userId, &userName, &fileMsg, bReload);

  msg.removeData(XN_MESSAGE);
  msg.addData(XN_MESSAGE, "This is another incoming message.");
  pMessageLog->appendMessageLog(MT_Message, &userId, &userName, &msg, true);

  pMessageLog->relayoutPreview();

  killTimer(statusTimerId);
  statusTimerId = startTimer(3000);
}

void lmcSettingsDialog::lvBroadcasts_currentRowChanged(int index) {
  ui.btnDeleteBroadcast->setEnabled(!(index < 0));
}

void lmcSettingsDialog::txtBroadcast_textEdited(const QString& text) {
  ui.btnAddBroadcast->setEnabled(ipRegExp.match(text).hasMatch());
}

void lmcSettingsDialog::btnAddBroadcast_clicked(void) {
  QString address = ui.txtBroadcast->text();
  //	Do not add if not a valid ip address
  if(!ipRegExp.match(address).hasMatch())
    return;

  //	Check if the same address is already present in the list
  for(int index = 0; index < ui.lvBroadcasts->count(); index++) {
    QString text = ui.lvBroadcasts->item(index)->text();
    if(text.compare(address) == 0)
      return;
  }

  QListWidgetItem* item = new QListWidgetItem(ui.lvBroadcasts);
  item->setText(address);

  ui.txtBroadcast->clear();
  ui.btnAddBroadcast->setEnabled(false);
  ui.txtBroadcast->setFocus();
}

void lmcSettingsDialog::btnDeleteBroadcast_clicked(void) {
  if(ui.lvBroadcasts->currentRow() < 0)
    return;

  QListWidgetItem* item = ui.lvBroadcasts->takeItem(ui.lvBroadcasts->currentRow());
  delete item;
}

void lmcSettingsDialog::lvSounds_currentRowChanged(int index) {
  ui.btnPlaySound->setEnabled(!(index < 0));
  ui.btnSoundPath->setEnabled(!(index < 0));

  if(index < 0) {
    ui.txtSoundFile->clear();
    return;
  }

  QFileInfo fileInfo(StdLocation::resolveSoundFile(
    ui.lvSounds->currentItem()->data(Qt::UserRole).toString()));
  if(fileInfo.exists())
    ui.txtSoundFile->setText(fileInfo.fileName());
  else
    ui.txtSoundFile->setText(tr("<File Not Found>"));
}

void lmcSettingsDialog::btnPlaySound_clicked(void) {
  if(ui.lvSounds->currentRow() < 0)
    return;

  lmcSoundPlayer::play(StdLocation::resolveSoundFile(
    ui.lvSounds->currentItem()->data(Qt::UserRole).toString()));
}

void lmcSettingsDialog::btnSoundPath_clicked(void) {
  if(ui.lvSounds->currentRow() < 0)
    return;

  QString soundPath = QFileDialog::getOpenFileName(this, tr("Select sound"),
                                                   StdLocation::resolveSoundFile(
                                                     ui.lvSounds->currentItem()->data(Qt::UserRole).toString()),
                                                   "Wave Files (*.wav)");
  if(!soundPath.isEmpty()) {
    ui.lvSounds->currentItem()->setData(Qt::UserRole, soundPath);
    lvSounds_currentRowChanged(ui.lvSounds->currentRow());
  }
}

void lmcSettingsDialog::btnResetSounds_clicked(void) {
  for(int index = 0; index < SE_Max; index++) {
    QListWidgetItem* pListItem = ui.lvSounds->item(index);
    pListItem->setData(Qt::UserRole, soundFile[index]);
  }
  lvSounds_currentRowChanged(ui.lvSounds->currentRow());
}

void lmcSettingsDialog::populateIconPacks(void) {
  ui.cboIconPack->blockSignals(true);
  ui.cboIconPack->clear();
  for(const QString& name : IconProvider::availablePacks())
    ui.cboIconPack->addItem(IconProvider::displayNameFor(name), name);
  QString savedPack = pSettings->value(IDS_ICONPACK, IDS_ICONPACK_VAL).toString();
  int packIndex = ui.cboIconPack->findData(savedPack);
  ui.cboIconPack->setCurrentIndex(packIndex != -1 ? packIndex : 0);
  ui.cboIconPack->blockSignals(false);
}

void lmcSettingsDialog::populateThemes(void) {
  //  Re-reads theme files (no restart needed).
  ui.cboTheme->blockSignals(true);
  ui.cboTheme->clear();
  for(const QString& name : Theme::availableThemes())
    ui.cboTheme->addItem(Theme::displayNameFor(name), name);
  QString saved = pSettings->value(IDS_THEME, IDS_THEME_VAL).toString();
  int index = ui.cboTheme->findData(saved);
  ui.cboTheme->setCurrentIndex(index != -1 ? index : 0);
  ui.cboTheme->blockSignals(false);
}

void lmcSettingsDialog::setPageHeaderStyle(QLabel* pLabel) {
  QFont font = pLabel->font();
  int fontSize = pLabel->fontInfo().pixelSize();
  fontSize += (fontSize * 0.2);
  font.setPixelSize(fontSize);
  font.setBold(true);
  pLabel->setFont(font);
}

void lmcSettingsDialog::setUIText(void) {
  ui.retranslateUi(this);

  setWindowTitle(tr("Preferences"));

  ui.chkAutoStart->setText(ui.chkAutoStart->text().arg(lmcStrings::appName()));
  ui.chkAutoShow->setText(ui.chkAutoShow->text().arg(lmcStrings::appName()));
  ui.lblFinePrint->setText(ui.lblFinePrint->text().arg(lmcStrings::appName()));
  ui.lblIconPackHint->setText(ui.lblIconPackHint->text().arg(lmcStrings::appName()));

  if(!QSystemTrayIcon::isSystemTrayAvailable()) {
    ui.grpSysTray->setEnabled(false);
    ui.grpSysTray->setTitle(tr("System Tray (Not Available)"));
  }
  if(!QSystemTrayIcon::supportsMessages()) {
    ui.grpAlerts->setEnabled(false);
    ui.grpAlerts->setTitle(tr("Status Alerts (Not Available)"));
  }
  if(!lmcSoundPlayer::isAvailable()) {
    ui.grpSounds->setEnabled(false);
    ui.grpSounds->setTitle(tr("Sounds (Not Available)"));
  }

  for(int index = 0; index < ui.cboFontSize->count(); index++)
    ui.cboFontSize->setItemText(index, lmcStrings::fontSize()[index]);

  for(int index = 0; index < ui.lvSounds->count(); index++)
    ui.lvSounds->item(index)->setText(lmcStrings::soundDesc()[index]);

  for(int index = 0; index < ULV_Max; index++)
    ui.cboUserListView->setItemText(index, lmcStrings::userListView()[index]);

  ui.cboMode->setItemText(0, tr("System"));
  ui.cboMode->setItemText(1, tr("Light"));
  ui.cboMode->setItemText(2, tr("Dark"));

  refreshPreview();

#ifdef Q_OS_MAC
  ui.rdbEnter->setText("Return");
  ui.rdbCmdEnter->setText(QString(QChar(0x2318)) + " + Return"); // U+2318 is the hex code for Bowen Knot symbol
#else
  ui.rdbEnter->setText("Enter");
  ui.rdbCmdEnter->setText("Ctrl + Enter");
#endif

  ui.txtTCPPort->setInputMask("");
  ui.txtTCPPort->setPlaceholderText(tr("auto"));
  ui.txtTCPPort->setToolTip(
    tr("Empty = automatic: try 50000, use any free port if busy. Set a value to require that exact port."));

  //	set minimum possible size
  layout()->setSizeConstraint(QLayout::SetMinimumSize);
}

void lmcSettingsDialog::loadSettings(void) {
  //	Auto start function not implemented on Mac since Mac itself provides an easy UI for it
#ifdef Q_OS_MAC
  ui.chkAutoStart->setChecked(false);
  ui.chkAutoStart->hide();
#else
  ui.chkAutoStart->setChecked(pSettings->value(IDS_AUTOSTART, IDS_AUTOSTART_VAL).toBool());
#endif
  ui.chkAutoShow->setChecked(pSettings->value(IDS_AUTOSHOW, IDS_AUTOSHOW_VAL).toBool());
  ui.chkSysTray->setChecked(pSettings->value(IDS_SYSTRAY, IDS_SYSTRAY_VAL).toBool());
  ui.chkMinimizeTray->setChecked(pSettings->value(IDS_MINIMIZETRAY, IDS_MINIMIZETRAY_VAL).toBool());
  ui.chkSingleClickTray->setChecked(pSettings->value(IDS_SINGLECLICKTRAY, IDS_SINGLECLICKTRAY_VAL).toBool());
  ui.chkSysTrayMsg->setChecked(pSettings->value(IDS_SYSTRAYMSG, IDS_SYSTRAYMSG_VAL).toBool());
  ui.chkAllowSysTrayMin->setChecked(pSettings->value(IDS_ALLOWSYSTRAYMIN, IDS_ALLOWSYSTRAYMIN_VAL).toBool());
  QString langCode = pSettings->value(IDS_LANGUAGE, IDS_LANGUAGE_VAL).toString();
  for(int index = 0; index < ui.cboLanguage->count(); index++) {
    QString code = ui.cboLanguage->itemData(index, Qt::UserRole).toString();
    if(langCode.compare(code) == 0) {
      ui.cboLanguage->setCurrentIndex(index);
      break;
    }
  }

  ui.txtUserName->setText(pSettings->value(IDS_USERNAME, IDS_USERNAME_VAL).toString());
  ui.txtFirstName->setText(pSettings->value(IDS_USERFIRSTNAME, IDS_USERFIRSTNAME_VAL).toString());
  ui.txtLastName->setText(pSettings->value(IDS_USERLASTNAME, IDS_USERLASTNAME_VAL).toString());
  ui.txtAbout->setPlainText(pSettings->value(IDS_USERABOUT, IDS_USERABOUT_VAL).toString());
  ui.spnRefreshTime->setValue(pSettings->value(IDS_REFRESHTIME, IDS_REFRESHTIME_VAL).toInt());

  ui.rdbMessageTop->setChecked(pSettings->value(IDS_MESSAGETOP, IDS_MESSAGETOP_VAL).toBool());
  ui.rdbMessageBottom->setChecked(!pSettings->value(IDS_MESSAGETOP, IDS_MESSAGETOP_VAL).toBool());
  ui.chkPublicMessagePop->setChecked(pSettings->value(IDS_PUBMESSAGEPOP, IDS_PUBMESSAGEPOP_VAL).toBool());
  ui.chkAllowLinks->setChecked(pSettings->value(IDS_ALLOWLINKS, IDS_ALLOWLINKS_VAL).toBool());
  ui.chkPathToLink->setChecked(pSettings->value(IDS_PATHTOLINK, IDS_PATHTOLINK_VAL).toBool());
  ui.chkTrimMessage->setChecked(pSettings->value(IDS_TRIMMESSAGE, IDS_TRIMMESSAGE_VAL).toBool());
  ui.chkClearOnClose->setChecked(pSettings->value(IDS_CLEARONCLOSE, IDS_CLEARONCLOSE_VAL).toBool());
  ui.chkShowSendButton->setChecked(pSettings->value(IDS_SHOWSENDBUTTON, IDS_SHOWSENDBUTTON_VAL).toBool());
  font.fromString(pSettings->value(IDS_FONT, IDS_FONT_VAL).toString());
  color.setNamedColor(pSettings->value(IDS_COLOR, IDS_COLOR_VAL).toString());
  fontSize = pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt();
  fontSize = qMin(FS_LARGE, qMax(FS_SMALL, fontSize));
  ui.cboFontSize->setCurrentIndex(fontSize);

  ui.chkHistory->setChecked(pSettings->value(IDS_HISTORY, IDS_HISTORY_VAL).toBool());
  ui.rdbSysHistoryPath->setChecked(pSettings->value(IDS_SYSHISTORYPATH, IDS_SYSHISTORYPATH_VAL).toBool());
  ui.rdbCustomHistoryPath->setChecked(!pSettings->value(IDS_SYSHISTORYPATH, IDS_SYSHISTORYPATH_VAL).toBool());
  ui.chkFileHistory->setChecked(pSettings->value(IDS_FILEHISTORY, IDS_FILEHISTORY_VAL).toBool());

  ui.chkAlert->setChecked(pSettings->value(IDS_ALERT, IDS_ALERT_VAL).toBool());
  ui.chkNoBusyAlert->setChecked(pSettings->value(IDS_NOBUSYALERT, IDS_NOBUSYALERT_VAL).toBool());
  ui.chkNoDNDAlert->setChecked(pSettings->value(IDS_NODNDALERT, IDS_NODNDALERT_VAL).toBool());
  ui.chkSound->setChecked(pSettings->value(IDS_SOUND, IDS_SOUND_VAL).toBool());
  // Check so that number of elements read from settings file does not exceed the number of elements
  // in the list view control. This prevents array out of bounds error.
  int size = qMin(pSettings->beginReadArray(IDS_SOUNDEVENTHDR), ui.lvSounds->count());
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    ui.lvSounds->item(index)->setCheckState((Qt::CheckState)pSettings->value(IDS_SOUNDEVENT).toInt());
  }
  pSettings->endArray();
  size = qMin(pSettings->beginReadArray(IDS_SOUNDFILEHDR), ui.lvSounds->count());
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    // Legacy "./sounds/..." normalizes to basename on load.
    ui.lvSounds->item(index)->setData(Qt::UserRole, StdLocation::normalizeSoundFile(
                                                      pSettings->value(IDS_SOUNDFILE).toString()));
  }
  pSettings->endArray();
  ui.chkNoBusySound->setChecked(pSettings->value(IDS_NOBUSYSOUND, IDS_NOBUSYSOUND_VAL).toBool());
  ui.chkNoDNDSound->setChecked(pSettings->value(IDS_NODNDSOUND, IDS_NODNDSOUND_VAL).toBool());

  ui.spnTimeout->setValue(pSettings->value(IDS_TIMEOUT, IDS_TIMEOUT_VAL).toInt());
  ui.spnMaxRetries->setValue(pSettings->value(IDS_MAXRETRIES, IDS_MAXRETRIES_VAL).toInt());
  size = pSettings->beginReadArray(IDS_BROADCASTHDR);
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    QListWidgetItem* item = new QListWidgetItem(ui.lvBroadcasts);
    item->setText(pSettings->value(IDS_BROADCAST).toString());
  }
  pSettings->endArray();
  ui.txtMulticast->setText(pSettings->value(IDS_MULTICAST, IDS_MULTICAST_VAL).toString());
  ui.txtUDPPort->setText(pSettings->value(IDS_UDPPORT, IDS_UDPPORT_VAL).toString());
  ui.txtTCPPort->setText(pSettings->value(IDS_TCPPORT, IDS_TCPPORT_VAL).toString());

  ui.chkAutoFile->setChecked(pSettings->value(IDS_AUTOFILE, IDS_AUTOFILE_VAL).toBool());
  ui.chkAutoShowFile->setChecked(pSettings->value(IDS_AUTOSHOWFILE, IDS_AUTOSHOWFILE_VAL).toBool());
  ui.rdbFileTop->setChecked(pSettings->value(IDS_FILETOP, IDS_FILETOP_VAL).toBool());
  ui.rdbFileBottom->setChecked(!pSettings->value(IDS_FILETOP, IDS_FILETOP_VAL).toBool());
  ui.txtFilePath->setText(StdLocation::fileStorageDir());

  populateThemes();
  QString appearanceMode =
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString();
  int modeIndex = ui.cboMode->findData(appearanceMode);
  ui.cboMode->setCurrentIndex(modeIndex != -1 ? modeIndex : 0);
  populateIconPacks();

  int userListView = pSettings->value(IDS_USERLISTVIEW, IDS_USERLISTVIEW_VAL).toInt();
  ui.cboUserListView->setCurrentIndex(userListView);
  ui.chkUserListToolTip->setChecked(pSettings->value(IDS_STATUSTOOLTIP, IDS_STATUSTOOLTIP_VAL).toBool());

  ui.rdbEnter->setChecked(!pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool());
  ui.rdbCmdEnter->setChecked(pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool());
}

void lmcSettingsDialog::saveSettings(void) {
  pSettings->setValue(IDS_VERSION, IDA_VERSION);

  pSettings->setValue(IDS_AUTOSTART, ui.chkAutoStart->isChecked(), IDS_AUTOSTART_VAL);
  pSettings->setValue(IDS_AUTOSHOW, ui.chkAutoShow->isChecked(), IDS_AUTOSHOW_VAL);
  pSettings->setValue(IDS_SYSTRAY, ui.chkSysTray->isChecked(), IDS_SYSTRAY_VAL);
  pSettings->setValue(IDS_MINIMIZETRAY, ui.chkMinimizeTray->isChecked(), IDS_MINIMIZETRAY_VAL);
  pSettings->setValue(IDS_SINGLECLICKTRAY, ui.chkSingleClickTray->isChecked(), IDS_SINGLECLICKTRAY_VAL);
  pSettings->setValue(IDS_SYSTRAYMSG, ui.chkSysTrayMsg->isChecked(), IDS_SYSTRAYMSG_VAL);
  pSettings->setValue(IDS_ALLOWSYSTRAYMIN, ui.chkAllowSysTrayMin->isChecked(), IDS_ALLOWSYSTRAYMIN_VAL);
  QString langCode = ui.cboLanguage->itemData(ui.cboLanguage->currentIndex(), Qt::UserRole).toString();
  pSettings->setValue(IDS_LANGUAGE, langCode, IDS_LANGUAGE_VAL);

  pSettings->setValue(IDS_USERNAME, ui.txtUserName->text(), IDS_USERNAME_VAL);
  pSettings->setValue(IDS_USERFIRSTNAME, ui.txtFirstName->text(), IDS_USERFIRSTNAME_VAL);
  pSettings->setValue(IDS_USERLASTNAME, ui.txtLastName->text(), IDS_USERLASTNAME_VAL);
  pSettings->setValue(IDS_USERABOUT, ui.txtAbout->toPlainText(), IDS_USERABOUT_VAL);
  pSettings->setValue(IDS_REFRESHTIME, ui.spnRefreshTime->value(), IDS_REFRESHTIME_VAL);

  pSettings->setValue(IDS_MESSAGETOP, ui.rdbMessageTop->isChecked(), IDS_MESSAGETOP_VAL);
  pSettings->setValue(IDS_PUBMESSAGEPOP, ui.chkPublicMessagePop->isChecked(), IDS_PUBMESSAGEPOP_VAL);
  pSettings->setValue(IDS_ALLOWLINKS, ui.chkAllowLinks->isChecked(), IDS_ALLOWLINKS_VAL);
  pSettings->setValue(IDS_PATHTOLINK, ui.chkPathToLink->isChecked(), IDS_PATHTOLINK_VAL);
  pSettings->setValue(IDS_TRIMMESSAGE, ui.chkTrimMessage->isChecked(), IDS_TRIMMESSAGE_VAL);
  pSettings->setValue(IDS_CLEARONCLOSE, ui.chkClearOnClose->isChecked(), IDS_CLEARONCLOSE_VAL);
  pSettings->setValue(IDS_SHOWSENDBUTTON, ui.chkShowSendButton->isChecked(), IDS_SHOWSENDBUTTON_VAL);
  pSettings->setValue(IDS_FONT, font.toString(), IDS_FONT_VAL);
  pSettings->setValue(IDS_COLOR, color.name(), IDS_COLOR_VAL);
  pSettings->setValue(IDS_FONTSIZE, ui.cboFontSize->currentIndex(), IDS_FONTSIZE_VAL);

  pSettings->setValue(IDS_HISTORY, ui.chkHistory->isChecked(), IDS_HISTORY_VAL);
  pSettings->setValue(IDS_SYSHISTORYPATH, ui.rdbSysHistoryPath->isChecked(), IDS_SYSHISTORYPATH_VAL);
  pSettings->setValue(IDS_HISTORYPATH, ui.txtHistoryPath->text(), IDS_HISTORYPATH_VAL);
  pSettings->setValue(IDS_FILEHISTORY, ui.chkFileHistory->isChecked(), IDS_FILEHISTORY_VAL);

  pSettings->setValue(IDS_ALERT, ui.chkAlert->isChecked(), IDS_ALERT_VAL);
  pSettings->setValue(IDS_NOBUSYALERT, ui.chkNoBusyAlert->isChecked(), IDS_NOBUSYALERT_VAL);
  pSettings->setValue(IDS_NODNDALERT, ui.chkNoDNDAlert->isChecked(), IDS_NODNDALERT_VAL);
  pSettings->setValue(IDS_SOUND, ui.chkSound->isChecked(), IDS_SOUND_VAL);
  int checkCount = 0;
  int soundFileCount = 0;
  if(ui.lvSounds->count() > 0) {
    pSettings->beginWriteArray(IDS_SOUNDEVENTHDR);
    for(int index = 0; index < ui.lvSounds->count(); index++) {
      pSettings->setArrayIndex(index);
      pSettings->setValue(IDS_SOUNDEVENT, ui.lvSounds->item(index)->checkState());
      if(ui.lvSounds->item(index)->checkState() == IDS_SOUNDEVENT_VAL)
        checkCount++;
    }
    pSettings->endArray();
    pSettings->beginWriteArray(IDS_SOUNDFILEHDR);
    for(int index = 0; index < ui.lvSounds->count(); index++) {
      pSettings->setArrayIndex(index);
      pSettings->setValue(IDS_SOUNDFILE, ui.lvSounds->item(index)->data(Qt::UserRole).toString());
      // Normalized compare: legacy "./sounds/..." counts as default.
      if(StdLocation::normalizeSoundFile(
           ui.lvSounds->item(index)->data(Qt::UserRole).toString())
           .compare(StdLocation::normalizeSoundFile(soundFile[index])) == 0)
        soundFileCount++;
    }
    pSettings->endArray();
  }
  if(ui.lvSounds->count() == 0 || checkCount == ui.lvSounds->count()) {
    pSettings->beginGroup(IDS_SOUNDEVENTHDR);
    pSettings->remove("");
    pSettings->endGroup();
  }
  if(ui.lvSounds->count() == 0 || soundFileCount == ui.lvSounds->count()) {
    pSettings->beginGroup(IDS_SOUNDFILEHDR);
    pSettings->remove("");
    pSettings->endGroup();
  }
  pSettings->setValue(IDS_NOBUSYSOUND, ui.chkNoBusySound->isChecked(), IDS_NOBUSYSOUND_VAL);
  pSettings->setValue(IDS_NODNDSOUND, ui.chkNoDNDSound->isChecked(), IDS_NODNDSOUND_VAL);

  pSettings->setValue(IDS_TIMEOUT, ui.spnTimeout->value(), IDS_TIMEOUT_VAL);
  pSettings->setValue(IDS_MAXRETRIES, ui.spnMaxRetries->value(), IDS_MAXRETRIES_VAL);
  //	If any broadcast address is specified, settings written to settings file
  //	Otherwise, the entire group is removed from the settings file
  if(ui.lvBroadcasts->count() > 0) {
    pSettings->beginWriteArray(IDS_BROADCASTHDR);
    for(int index = 0; index < ui.lvBroadcasts->count(); index++) {
      pSettings->setArrayIndex(index);
      pSettings->setValue(IDS_BROADCAST, ui.lvBroadcasts->item(index)->text());
    }
    pSettings->endArray();
  }
  if(ui.lvBroadcasts->count() == 0) {
    pSettings->beginGroup(IDS_BROADCASTHDR);
    pSettings->remove("");
    pSettings->endGroup();
  }
  pSettings->setValue(IDS_MULTICAST, ui.txtMulticast->text(), IDS_MULTICAST_VAL);
  pSettings->setValue(IDS_UDPPORT, ui.txtUDPPort->text(), IDS_UDPPORT_VAL);
  pSettings->setValue(IDS_TCPPORT, ui.txtTCPPort->text().trimmed(), IDS_TCPPORT_VAL);

  pSettings->setValue(IDS_AUTOFILE, ui.chkAutoFile->isChecked(), IDS_AUTOFILE_VAL);
  pSettings->setValue(IDS_AUTOSHOWFILE, ui.chkAutoShowFile->isChecked(), IDS_AUTOSHOWFILE_VAL);
  pSettings->setValue(IDS_FILETOP, ui.rdbFileTop->isChecked(), IDS_FILETOP_VAL);
  pSettings->setValue(IDS_FILESTORAGEPATH, ui.txtFilePath->text(), IDS_FILESTORAGEPATH_VAL);

  pSettings->setValue(IDS_USERLISTVIEW, ui.cboUserListView->currentIndex(), IDS_USERLISTVIEW_VAL);
  pSettings->setValue(IDS_STATUSTOOLTIP, ui.chkUserListToolTip->isChecked(), IDS_STATUSTOOLTIP_VAL);
  pSettings->setValue(IDS_THEME, ui.cboTheme->currentData().toString(), IDS_THEME_VAL);
  pSettings->setValue(IDS_APPEARANCE_MODE, ui.cboMode->currentData().toString(),
                      IDS_APPEARANCE_MODE_VAL);
  pSettings->setValue(IDS_ICONPACK, ui.cboIconPack->currentData().toString(), IDS_ICONPACK_VAL);

  pSettings->setValue(IDS_SENDKEYMOD, ui.rdbCmdEnter->isChecked(), IDS_SENDKEYMOD_VAL);

  pSettings->sync();
}
