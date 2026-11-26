// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QtGlobal>
#include <QString>
#include "definitions.h"
#include "lmcstrings.h"

//	Resource name definitions
//	Provider ids: use IconProvider::icon(); brand paths stay direct.
#define IDR_APPICON ":/icons/application"
#define IDR_CLOSE "action.close"
#define IDR_HISTORY "action.history"
#define IDR_INFO "action.info"
#define IDR_QUESTION "action.question"
#define IDR_MESSENGER "action.messenger"
#define IDR_TOOLS "action.tools"
#define IDR_FILE "action.file"
#define IDR_TRANSFER "action.transfer"
#define IDR_FONT "action.font"
#define IDR_FONTCOLOR "action.fontcolor"
#define IDR_SMILEY "action.smiley"
#define IDR_SAVE "action.save"
#define IDR_LOGOSMALL ":/images/logosmall"
#define IDR_DECLINE IDR_CLOSE //	same image as IDR_CLOSE
#define IDR_STOP "action.stop"
#define IDR_FOLDER "action.folder"
#define IDR_BROADCASTMSG "action.broadcast"
#define IDR_CHATROOM "action.chatroom"
#define IDR_NEWCHATROOM "action.newchatroom"
#define IDR_ADDCONTACT "action.addcontact"
#define IDR_GENERALSET "settings.general"
#define IDR_ACCOUNTSET "settings.account"
#define IDR_MESSAGESET "settings.message"
#define IDR_HISTORYSET "settings.history"
#define IDR_ALERTSET "settings.alert"
#define IDR_NETWORKSET "settings.network"
#define IDR_TRANSFERSET "settings.transfer"
#define IDR_THEMESET "settings.theme"
#define IDR_HOTKEYSET "settings.hotkey"
#define IDR_REFRESH "action.refresh"
#define IDR_WEB "action.web"
#define IDR_CHAT "action.chat"
#define IDR_PLAY "action.play"
#define IDR_SENDFOLDER "action.sendfolder"
#define IDR_SEND "action.send"

#define IDR_LICENSETEXT ":/text/license"
#define IDR_THANKSTEXT ":/text/thanks"
#define IDR_LANG ":/lang"

//	item data role definitions
enum ItemDataRole {
  IdRole = Qt::UserRole + 1, // Unique Id of the item
  TypeRole,                  //	Whether item represents a Group or a User
  DataRole,                  //	Custom data associated with the item
  StatusRole,                //	Status of the User
  AvatarRole,                //	Avatar image of the User
  SubtextRole,               //	Subtext to be displayed on the item
  CapsRole                   //  The capabilities of the user
};

//	font size definitions
#define FS_SMALL 0
#define FS_MEDIUM 1
#define FS_LARGE 2

#define FS_COUNT 3
//	Canonical theme point sizes; fontStyle[] is their generated CSS mirror.
constexpr qreal kThemePointSize[FS_COUNT] = {8.25, 9.0, 10.5};
//const QString fontSize[] = {"Small text", "Medium text", "Large text"};
const QString fontStyle[] = {QStringLiteral("font-size:%1pt;").arg(kThemePointSize[0]),
                             QStringLiteral("font-size:%1pt;").arg(kThemePointSize[1]),
                             QStringLiteral("font-size:%1pt;").arg(kThemePointSize[2])};

//	status image definitions
#define IDR_AVAILABLE "status.online"
#define IDR_AWAY "status.away"
#define IDR_BUSY "status.busy"
#define IDR_NODISTURB "status.nodisturb"
#define IDR_OFFLINE "status.offline"
#define IDR_AVAILABLE_BBL "window.online"
#define IDR_AWAY_BBL "window.away"
#define IDR_BUSY_BBL "window.busy"
#define IDR_NODISTURB_BBL "window.nodisturb"
#define IDR_OFFLINE_BBL "window.offline"

//const QString statusDesc[] = {"Available", "Busy", "Do Not Disturb", "Be Right Back", "Away", "Appear Offline"};
const QString statusPic[] = {IDR_AVAILABLE, IDR_BUSY, IDR_NODISTURB, IDR_AWAY, IDR_AWAY, IDR_OFFLINE};
const QString bubblePic[] = {IDR_AVAILABLE_BBL, IDR_BUSY_BBL, IDR_NODISTURB_BBL, IDR_AWAY_BBL, IDR_AWAY_BBL, IDR_OFFLINE_BBL};

//	Avatar definitions
#define AVT_DEFAULT ":/avatars/default"
#define AVT_0 ":/avatars/0"
#define AVT_1 ":/avatars/1"
#define AVT_2 ":/avatars/2"
#define AVT_3 ":/avatars/3"
#define AVT_4 ":/avatars/4"
#define AVT_5 ":/avatars/5"
#define AVT_6 ":/avatars/6"
#define AVT_7 ":/avatars/7"
#define AVT_8 ":/avatars/8"
#define AVT_9 ":/avatars/9"
#define AVT_10 ":/avatars/10"
#define AVT_11 ":/avatars/11"
#define AVT_12 ":/avatars/12"
#define AVT_13 ":/avatars/13"
#define AVT_14 ":/avatars/14"
#define AVT_15 ":/avatars/15"
#define AVT_16 ":/avatars/16"
#define AVT_17 ":/avatars/17"
#define AVT_18 ":/avatars/18"
#define AVT_19 ":/avatars/19"

#define AVT_COUNT 20
const QString avtPic[] = {AVT_0, AVT_1, AVT_2, AVT_3, AVT_4, AVT_5, AVT_6, AVT_7, AVT_8, AVT_9,
                          AVT_10, AVT_11, AVT_12, AVT_13, AVT_14, AVT_15, AVT_16, AVT_17, AVT_18, AVT_19};

#define AVT_WIDTH 48
#define AVT_HEIGHT 48

//	Sound events definitions
enum SoundEvent {
  SE_NewMessage = 0,
  SE_UserOnline,
  SE_UserOffline,
  SE_NewFile,
  SE_FileDone,
  SE_NewPubMessage,
  SE_Max
};

#define SND_NEWMESSAGE "newmessage.wav"
#define SND_USERONLINE "useronline.wav"
#define SND_USEROFFLINE "useroffline.wav"
#define SND_NEWFILE "newfile.wav"
#define SND_FILEDONE "filedone.wav"
#define SND_NEWPUBMESSAGE SND_NEWMESSAGE

#define SE_COUNT 6
const QString soundFile[] = {SND_NEWMESSAGE, SND_USERONLINE, SND_USEROFFLINE, SND_NEWFILE, SND_FILEDONE, SND_NEWPUBMESSAGE};

#define AT_COUNT 8
const int awayTimeVal[] = {5, 10, 15, 20, 30, 45, 60, 0};

//	User list views
enum UserListView {
  ULV_Detailed = 0,
  ULV_Compact,
  ULV_Max
};

#define ULV_COUNT 2
const int itemViewHeight[] = {36, 20};

#define RTL_LAYOUT "RTL"
