// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#pragma once

#include "base/basic_types.h"
#include "base/unique_qptr.h"
#include "webpanel/webpanel_bridge.h"
#include "webview/webview_common.h"

#include <QtCore/QUrl>
#include <QtGui/QColor>

#include <memory>
#include <vector>

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Webview {
class Window;
} // namespace Webview

namespace WebPanel {

struct PanelText {
	QString errorTitle = QStringLiteral("Can't reach the page");
	QString errorText = QStringLiteral("Check your connection.");
	QString retry = QStringLiteral("Try again");
};

struct PanelArgs {
	not_null<QWidget*> parent;

	// First page to load. Everything on its origin stays in the panel, and
	// so do the origins in `inPanelOrigins` (a sign-in provider, say).
	// Links anywhere else go to `openExternal`.
	QUrl url;
	std::vector<QUrl> inPanelOrigins;

	// Where cookies and local storage live. Keep the token between runs so
	// the user stays signed in. Separate stores need macOS 14 or newer.
	Webview::StorageId storageId;
	QColor background;
	QByteArray bridgeScript; // From BridgeScript().
	PanelText text;

	Fn<void(BridgeCall)> bridgeCall; // Only calls from in-panel origins.
	// Larger calls are dropped. Raise it for a page that sends files.
	int maxBridgeMessageBytes = kMaxBridgeMessageBytes;
	Fn<void()> loaded; // Each time a page finished loading.
	Fn<void()> failed; // Each time the first page failed to load.
	Fn<void(QUrl)> openExternal;
};

// The OS webview (WKWebView, WebView2 or WebKitGTK) inside a plain widget
// that the window positions. Until the first page loads, a failed load
// shows a small error page that retries by itself every 10 seconds.
class Panel final {
public:
	explicit Panel(PanelArgs &&args);
	~Panel();

	// False if the OS webview could not be created.
	[[nodiscard]] bool valid() const;

	// An empty rect hides the panel.
	void setGeometry(QRect geometry);
	void focus();

	// Loads `url` in the panel. Ignored unless it may be shown there (the
	// page's origin, or one of `inPanelOrigins`).
	void navigate(const QUrl &url);

	// Reloads the page in place. From the error page, or from a page on
	// another origin (a sign-in page that went nowhere), loads `url` again.
	void reload();

	// Sends an event to the page's on() listeners. Dropped before the first
	// page has loaded: send your state from the `loaded` callback.
	void send(const QString &event, const QJsonValue &payload);

private:
	void create();
	[[nodiscard]] bool inPanel(const QUrl &url) const;
	void handleMessage(const std::string &text, const QUrl &source);
	void showLoadError();

	const PanelArgs _args;
	base::unique_qptr<Ui::RpWidget> _wrap;
	std::unique_ptr<Webview::Window> _webview;
	QUrl _currentUrl;
	bool _loadedOnce = false;
	bool _retrying = false;
	bool _showingError = false;

};

} // namespace WebPanel
