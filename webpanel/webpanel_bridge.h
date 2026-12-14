// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonValue>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QUrl>

#include <optional>

// The JavaScript bridge between the page and C++. Only needs QtCore.
//
// Compatibility rule: a web deploy reaches every desktop user at once while
// desktop builds update slowly, so pages check `desktop.has(name)` before
// each use. Only ever add methods and events, never rename or remove one.
namespace WebPanel {

struct BridgeDescription {
	// The page sees the bridge as window[objectName].
	QString objectName = QStringLiteral("desktop");
	QString version;
	QString platform;
	QStringList methods; // Page -> native: desktop.<name>(...args).
	QStringList events; // Native -> page: desktop.on(<name>, callback).
	QStringList stateEvents; // Events replayed to late subscribers.
};

// Injected before any page script runs; defines the frozen bridge object.
[[nodiscard]] QByteArray BridgeScript(const BridgeDescription &description);

struct BridgeCall {
	QString method;
	QJsonArray args;
};

inline constexpr auto kMaxBridgeMessageBytes = 64 * 1024;

// A message the page posted, or nullopt if it isn't a bridge call.
[[nodiscard]] std::optional<BridgeCall> ParseBridgeCall(
	const QByteArray &message,
	int maxBytes = kMaxBridgeMessageBytes);

// Script that delivers one event to the page's on() listeners.
[[nodiscard]] QByteArray EmitScript(
	const QString &event,
	const QJsonValue &payload);

// Same scheme, host and port, with the scheme's default port filled in.
[[nodiscard]] bool SameOrigin(const QUrl &a, const QUrl &b);

} // namespace WebPanel
