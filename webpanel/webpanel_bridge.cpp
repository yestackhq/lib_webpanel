// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#include "webpanel/webpanel_bridge.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

namespace WebPanel {
namespace {

// Marks our messages, so other window.external.invoke() users are ignored.
constexpr auto kBridgeTag = "webpanel";

[[nodiscard]] QByteArray Json(const QJsonValue &value) {
	// A top-level array always serializes, then strip the brackets.
	const auto wrapped = QJsonDocument(QJsonArray{ value }).toJson(
		QJsonDocument::Compact);
	return wrapped.mid(1, wrapped.size() - 2);
}

[[nodiscard]] QJsonArray ToArray(const QStringList &list) {
	auto result = QJsonArray();
	for (const auto &entry : list) {
		result.append(entry);
	}
	return result;
}

} // namespace

QByteArray BridgeScript(const BridgeDescription &description) {
	auto result = QByteArray(R"JS((function () {
var name = %NAME%;
if (window[name]) return;
var methods = %METHODS%;
var events = %EVENTS%;
var stateEvents = %STATE_EVENTS%;
var listeners = {};
var last = {};
function send(method, args) {
	try {
		window.external.invoke(JSON.stringify({
			bridge: %TAG%,
			method: method,
			args: args
		}));
	} catch (e) {
		console.error('[' + name + '] call failed:', method, e);
	}
}
var bridge = {
	version: %VERSION%,
	platform: %PLATFORM%,
	has: function (what) {
		return what === 'on'
			|| methods.indexOf(what) >= 0
			|| events.indexOf(what) >= 0;
	},
	on: function (event, callback) {
		var list = listeners[event] || (listeners[event] = []);
		list.push(callback);
		if (stateEvents.indexOf(event) >= 0
			&& Object.prototype.hasOwnProperty.call(last, event)) {
			try { callback(last[event]); } catch (e) { console.error(e); }
		}
		return function () {
			var index = list.indexOf(callback);
			if (index >= 0) list.splice(index, 1);
		};
	}
};
methods.forEach(function (method) {
	bridge[method] = function () {
		send(method, Array.prototype.slice.call(arguments));
	};
});
Object.defineProperty(window, name, {
	value: Object.freeze(bridge),
	configurable: false,
	writable: false
});
Object.defineProperty(window, '__webPanelEmit', {
	value: function (event, payload) {
		if (stateEvents.indexOf(event) >= 0) last[event] = payload;
		(listeners[event] || []).slice().forEach(function (callback) {
			try { callback(payload); } catch (e) { console.error(e); }
		});
	},
	configurable: false,
	writable: false
});
})();
)JS");
	result.replace("%NAME%", Json(description.objectName));
	result.replace("%METHODS%", Json(ToArray(description.methods)));
	result.replace("%EVENTS%", Json(ToArray(description.events)));
	result.replace("%STATE_EVENTS%", Json(ToArray(description.stateEvents)));
	result.replace("%TAG%", Json(QString::fromLatin1(kBridgeTag)));
	result.replace("%VERSION%", Json(description.version));
	result.replace("%PLATFORM%", Json(description.platform));
	return result;
}

std::optional<BridgeCall> ParseBridgeCall(
		const QByteArray &message,
		int maxBytes) {
	if (message.size() > maxBytes) {
		return std::nullopt;
	}
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(message, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return std::nullopt;
	}
	const auto object = document.object();
	const auto tag = object.value(QStringLiteral("bridge")).toString();
	if (tag != QString::fromLatin1(kBridgeTag)) {
		return std::nullopt;
	}
	const auto method = object.value(QStringLiteral("method")).toString();
	if (method.isEmpty()) {
		return std::nullopt;
	}
	return BridgeCall{
		.method = method,
		.args = object.value(QStringLiteral("args")).toArray(),
	};
}

QByteArray EmitScript(const QString &event, const QJsonValue &payload) {
	return "window.__webPanelEmit && window.__webPanelEmit("
		+ Json(event)
		+ ","
		+ Json(payload)
		+ ");";
}

bool SameOrigin(const QUrl &a, const QUrl &b) {
	if (!a.isValid() || !b.isValid()) {
		return false;
	}
	const auto defaultPort = [](const QUrl &url) {
		const auto scheme = url.scheme().toLower();
		return (scheme == QStringLiteral("https"))
			? 443
			: (scheme == QStringLiteral("http"))
			? 80
			: -1;
	};
	return (a.scheme().compare(b.scheme(), Qt::CaseInsensitive) == 0)
		&& (a.host().compare(b.host(), Qt::CaseInsensitive) == 0)
		&& (a.port(defaultPort(a)) == b.port(defaultPort(b)));
}

} // namespace WebPanel
