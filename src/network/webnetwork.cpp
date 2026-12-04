// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "webnetwork.h"
#include <QDebug>
#include <QSslError>
#include "core/lmccategories.h"

const QString ErrorTypeNames[] = {"busy", "error"};

namespace {

constexpr int kTransferTimeoutMs = 30000;
constexpr int kMaxRedirects = 5;

} // namespace

lmcWebNetwork::lmcWebNetwork(void) {
  active = false;
  redirectCount = 0;
  manager = new QNetworkAccessManager(this);
  connect(manager, &QNetworkAccessManager::finished, this, &lmcWebNetwork::replyFinished);
}

lmcWebNetwork::~lmcWebNetwork(void) {}

void lmcWebNetwork::init(void) {}

void lmcWebNetwork::start(void) {}

void lmcWebNetwork::stop(void) {
  const QList<QNetworkReply*> pending = manager->findChildren<QNetworkReply*>();
  for(QNetworkReply* reply : pending) {
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
  }
  active = false;
}

void lmcWebNetwork::sendMessage(QString* lpszUrl, QString* lpszData) {
  Q_UNUSED(lpszData);

  if(!active) {
    redirectCount = 0;
    sendMessage(QUrl(*lpszUrl));
  } else
    raiseError(ET_Busy);
}

void lmcWebNetwork::settingsChanged(void) {}

void lmcWebNetwork::slotError(QNetworkReply::NetworkError code) {
  if(code != QNetworkReply::NoError) {
    // Logged once in replyFinished (with the failing url); no log here.
    raiseError(ET_Error);
    active = false;
  }
}

void lmcWebNetwork::replyFinished(QNetworkReply* reply) {
  if(reply->error() != QNetworkReply::NoError) {
    qCWarning(lmcNet(), "Web request failed: %s : %s", qUtf8Printable(reply->url().toString()),
              qUtf8Printable(reply->errorString()));
    reply->deleteLater();
    active = false;
    return;
  }

  // check if there was an HTTP redirection
  QVariant redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
  if(!redirect.isNull()) {
    if(redirectCount >= kMaxRedirects) {
      qCWarning(lmcNet(), "Web request redirect limit exceeded: %s",
                qUtf8Printable(reply->url().toString()));
      reply->deleteLater();
      active = false;
      raiseError(ET_Error);
      return;
    }
    ++redirectCount;
    // send a new request to the redirected url (resolved against the
    // current url: Location may be relative)
    sendMessage(reply->url().resolved(redirect.toUrl()));
    reply->deleteLater();
    return; // new hop in flight, active stays true
  } else {
    // no redirection, get the data from the reply
    QByteArray data = reply->readAll();
    QString szMessage = QString::fromUtf8(data);
    emit messageReceived(&szMessage);
    reply->close();
  }

  reply->deleteLater();
  active = false;
}

void lmcWebNetwork::sendMessage(const QUrl& url) {
  if(url.isEmpty()) {
    active = false; // nothing in flight: empty url or empty redirect target
    raiseError(ET_Error);
    return;
  }

  active = true;

  QNetworkRequest request(url);
  request.setTransferTimeout(kTransferTimeoutMs);
  // Redirects stay manual (hop-capped in replyFinished).
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       QNetworkRequest::ManualRedirectPolicy);

  QNetworkReply* reply = manager->get(request);
  connect(reply, &QNetworkReply::errorOccurred, this, &lmcWebNetwork::slotError);
  // Log only, the handshake still fails closed.
  connect(reply, &QNetworkReply::sslErrors, this, [](const QList<QSslError>& errors) {
    for(const QSslError& error : errors)
      qCWarning(lmcNet(), "Web request SSL error: %s", qUtf8Printable(error.errorString()));
  });
}

void lmcWebNetwork::raiseError(ErrorType type) {
  XmlMessage xmlMessage;
  xmlMessage.addHeader(XN_TYPE, MessageTypeNames[MT_WebFailed]);
  xmlMessage.addData(XN_ERROR, ErrorTypeNames[type]);

  QString szMessage = xmlMessage.toString();
  emit messageReceived(&szMessage);
}
