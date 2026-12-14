// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#include "webpanel/webpanel_panel.h"

#include "ui/rp_widget.h"
#include "webview/webview_embed.h"
#include "webview/webview_interface.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>

namespace WebPanel {
namespace {

[[nodiscard]] bool IsExternalScheme(const QUrl &url) {
	const auto scheme = url.scheme().toLower();
	return (scheme == u"https"_q)
		|| (scheme == u"http"_q)
		|| (scheme == u"mailto"_q)
		|| (scheme == u"tel"_q);
}

[[nodiscard]] bool IsLocalScheme(const QUrl &url) {
	const auto scheme = url.scheme().toLower();
	return (scheme == u"about"_q)
		|| (scheme == u"blob"_q)
		|| (scheme == u"data"_q);
}

[[nodiscard]] QString LoadErrorHtml(
		const QUrl &url,
		const QColor &bg,
		const PanelText &text) {
	// Fully encoded, so the URL can't close the <script> tag.
	const auto target = QString::fromUtf8(QJsonDocument(
		QJsonArray{ url.toString(QUrl::FullyEncoded) }
	).toJson(QJsonDocument::Compact));
	return uR"HTML(<!doctype html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
html,body{margin:0;height:100%;background:%BG%;
  font:13px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;
  color:#888;display:flex;align-items:center;justify-content:center}
div{text-align:center;padding:16px;max-width:280px}
b{display:block;color:inherit;font-size:14px;margin-bottom:6px}
button{margin-top:12px;font:inherit;padding:6px 14px;border-radius:6px;
  border:1px solid #8884;background:transparent;color:inherit;cursor:pointer}
</style></head><body><div>
<b>%TITLE%</b>
%TEXT%
<br><button id="retry">%RETRY%</button>
</div><script>
var target = %TARGET%[0];
function retry() { location.replace(target); }
document.getElementById('retry').onclick = retry;
setTimeout(retry, 10000);
</script></body></html>)HTML"_q
		.replace(u"%BG%"_q, bg.name())
		.replace(u"%TARGET%"_q, target)
		.replace(u"%TITLE%"_q, text.errorTitle.toHtmlEscaped())
		.replace(u"%TEXT%"_q, text.errorText.toHtmlEscaped())
		.replace(u"%RETRY%"_q, text.retry.toHtmlEscaped());
}

} // namespace

Panel::Panel(PanelArgs &&args)
: _args(std::move(args))
, _wrap(base::make_unique_q<Ui::RpWidget>(_args.parent.get())) {
	_wrap->hide();
	create();
}

Panel::~Panel() = default;

bool Panel::valid() const {
	return _webview && _webview->widget();
}

void Panel::create() {
	_webview = std::make_unique<Webview::Window>(
		_wrap.get(),
		Webview::WindowConfig{
			.opaqueBg = _args.background,
			.storageId = _args.storageId,
		});
	const auto raw = _webview.get();
	const auto widget = raw->widget();
	if (!widget) {
		_webview = nullptr;
		return;
	}

	_wrap->sizeValue(
	) | rpl::on_next([=](QSize size) {
		if (const auto widget = raw->widget()) {
			widget->setGeometry(QRect(QPoint(), size));
		}
	}, _wrap->lifetime());

	raw->navigationHistoryState(
	) | rpl::on_next([=](const Webview::NavigationHistoryState &state) {
		_currentUrl = QUrl(QString::fromStdString(state.url));
	}, _wrap->lifetime());

	raw->setMessageHandler(Fn<void(Webview::Message)>([=](
			Webview::Message message) {
		handleMessage(
			message.text,
			QUrl(QString::fromStdString(message.sourceUrl)));
	}));

	raw->setNavigationPolicyHandler([=](const QString &uri, bool newWindow) {
		const auto url = QUrl(uri);
		if (newWindow) {
			// Returning true makes lib_webview open it in the system browser.
			return IsExternalScheme(url);
		} else if (inPanel(url) || IsLocalScheme(url)) {
			return true;
		}
		if (IsExternalScheme(url) && _args.openExternal) {
			_args.openExternal(url);
		}
		return false;
	});

	raw->setNavigationDoneHandler([=](bool success) {
		if (_retrying) {
			// This is the error page itself finishing.
			_retrying = false;
			return;
		} else if (!success) {
			if (!_loadedOnce) {
				showLoadError();
				if (_args.failed) {
					_args.failed();
				}
			}
			return;
		}
		_loadedOnce = true;
		_showingError = false;
		if (_args.loaded) {
			_args.loaded();
		}
	});

	raw->init(_args.bridgeScript);
	raw->navigate(_args.url.toString());
	widget->show();
}

bool Panel::inPanel(const QUrl &url) const {
	if (SameOrigin(url, _args.url)) {
		return true;
	}
	for (const auto &origin : _args.inPanelOrigins) {
		if (SameOrigin(url, origin)) {
			return true;
		}
	}
	return false;
}

void Panel::handleMessage(const std::string &text, const QUrl &source) {
	if (!inPanel(source)) {
		return;
	}
	auto call = ParseBridgeCall(
		QByteArray::fromStdString(text),
		_args.maxBridgeMessageBytes);
	if (call && _args.bridgeCall) {
		_args.bridgeCall(std::move(*call));
	}
}

void Panel::showLoadError() {
	if (!_webview) {
		return;
	}
	_retrying = true;
	_showingError = true;
	_webview->loadHtml(
		LoadErrorHtml(_args.url, _args.background, _args.text),
		_args.url.toString());
}

void Panel::setGeometry(QRect geometry) {
	if (geometry.isEmpty()) {
		_wrap->hide();
		return;
	}
	_wrap->setGeometry(geometry);
	_wrap->show();
	_wrap->raise();
}

void Panel::navigate(const QUrl &url) {
	if (_webview && inPanel(url)) {
		_webview->navigate(url.toString());
	}
}

void Panel::reload() {
	if (!_webview) {
		return;
	} else if (_showingError || !SameOrigin(_currentUrl, _args.url)) {
		_webview->navigate(_args.url.toString());
	} else {
		_webview->reload();
	}
}

void Panel::focus() {
	if (_webview) {
		_webview->focus();
	}
}

void Panel::send(const QString &event, const QJsonValue &payload) {
	if (_webview && _loadedOnce) {
		_webview->eval(EmitScript(event, payload));
	}
}

} // namespace WebPanel
