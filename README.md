# lib_webpanel

Put a web app inside Telegram Desktop, or any other app built on the
[Desktop App Toolkit](https://github.com/desktop-app), in the same window as
the native UI. The page and C++ talk through a small JavaScript bridge.

The web app owns the window. The native app appears as a second tab, beside
the web app's sidebar:

```
 Web tab                               Native tab
┌──────────────────────────────────┐  ┌──────────┬───────────────────────┐
│                                  │  │ web      │                       │
│            web app               │  │ sidebar  │   native widgets      │
│          (OS webview)            │  │          │   (e.g. Telegram's    │
│                                  │  │          │    chats)             │
│                                  │  │          │                       │
└──────────────────────────────────┘  └──────────┴───────────────────────┘
   native widgets are hidden            split at the width the page reports
```

The two parts never overlap. A native webview always draws above widgets
that Qt paints, so the layout only ever splits the window side by side.

## What's in it

| Part | Files | What it does |
| --- | --- | --- |
| Panel | `webpanel/webpanel_panel.*` | The OS webview inside a widget you position. Keeps the page's origin, and any origins you allow, in the panel and sends other links to the system browser. Until the first page loads, a failed load shows a retry page that also retries every 10 seconds. |
| Bridge | `webpanel/webpanel_bridge.*` | Generates the script that defines `window.desktop` before any page script runs, and parses the calls the page sends back. Only needs QtCore. |
| Layout | `webpanel/webpanel_layout.*` | Decides which tab is shown and where the window splits. It handles a sidebar width reported by the page, a minimum native width, a gate that keeps the native tab closed (until the user signs in to the web app, say) and the native app's own lock screen. Only needs QtCore. |

It doesn't touch your app's own sources. Telegram Desktop needs a few lines
to make room for the panel, shown below.

## Add it to your project

lib_webpanel builds like the other `lib_*` folders in a Desktop App Toolkit
project:

```sh
git submodule add https://github.com/yestackhq/lib_webpanel Telegram/lib_webpanel
```

```cmake
# After the desktop-app libraries are added.
add_subdirectory(lib_webpanel)
target_link_libraries(Telegram PRIVATE desktop-app::lib_webpanel)
```

It links `desktop-app::lib_webview`, `desktop-app::lib_ui` and
`desktop-app::lib_base`.

## Use it from C++

Create the panel once the window is shown, then lay it out on each resize.
Here `_state`, `_panel` and the functions are members of your own class:

```cpp
#include "webpanel/webpanel_layout.h"
#include "webpanel/webpanel_panel.h"

// WebPanel::LayoutState _state{ .nativeAllowed = false };
// std::unique_ptr<WebPanel::Panel> _panel;

void Integration::createPanel() {
	_panel = std::make_unique<WebPanel::Panel>(WebPanel::PanelArgs{
		.parent = _body,
		.url = QUrl("https://app.example.com"),
		.inPanelOrigins = { QUrl("https://accounts.example.com") },
		.storageId = {
			.path = _dataFolder + "/webview",
			.token = _storageToken, // Webview::GenerateStorageToken(), saved.
		},
		.background = st::windowBg->c,
		.bridgeScript = WebPanel::BridgeScript({
			.version = "1.0.0",
			.platform = "mac",
			.methods = { "openTab", "setSession" },
			.events = { "unread" },
			.stateEvents = { "unread" },
		}),
		.bridgeCall = [this](WebPanel::BridgeCall call) {
			handleCall(call);
		},
		.loaded = [this] {
			_panel->send("unread", QJsonObject{ { "count", unreadCount() } });
		},
		.openExternal = [](QUrl url) { QDesktopServices::openUrl(url); },
	});
	if (!_panel->valid()) {
		_panel = nullptr;
		_state.webAvailable = false; // No OS webview: native UI only.
	}
	relayout();
}

void Integration::handleCall(const WebPanel::BridgeCall &call) {
	const auto arg = call.args.isEmpty() ? QJsonValue() : call.args.at(0);
	if (call.method == "openTab") {
		_state.tab = (arg.toString() == "native")
			? WebPanel::Tab::Native
			: WebPanel::Tab::Web;
	} else if (call.method == "setSession") {
		_state.nativeAllowed = arg.toObject().value("signedIn").toBool();
	}
	relayout();
}

// On every resize of the window body:
void Integration::relayout() {
	const auto result = WebPanel::ComputeLayout(_body->rect(), _state);
	if (_panel) {
		_panel->setGeometry(result.web); // An empty rect hides the panel.
	}
	_nativeContent->setGeometry(result.native);
	_nativeContent->setVisible(!result.native.isEmpty());
}
```

In Telegram Desktop, a good place for this is
`Window::MainWindow::updateControlsGeometry()`. It already lays out `_body`
by hand. Give `_body` the `native` rect and hide it when that rect is empty.
A hidden `_body` isn't painted, and Telegram keeps syncing and sending
notifications. Also make `MainWindow::contentShown()` false while `_body` is
hidden, or Telegram marks messages as read that nobody can see.

## Use it from the page

The bridge object is frozen and exists before any page script runs:

```js
if (window.desktop?.has("openTab")) {
  desktop.openTab("native");
}

const off = desktop.on("unread", ({ count }) => setBadge(count));
```

| Member | |
| --- | --- |
| `desktop.version`, `desktop.platform` | As given to `BridgeScript()`. |
| `desktop.has(name)` | Whether this build has the method or event `name`. |
| `desktop.<method>(...args)` | Sends `{ method, args }` to the `bridgeCall` callback. |
| `desktop.on(event, callback)` | Listens to events from `Panel::send()`. Returns the unsubscribe function. A state event replays its last value to new listeners. |

`BridgeDescription::objectName` renames `window.desktop`.

### Keep old builds working

A web deploy reaches every user at once, but desktop builds update slowly. So
the page should check `desktop.has(name)` before each use. Only ever add
methods and events; never rename or remove one.

## Security

- Calls are accepted only from the page's own origin and the origins in
  `inPanelOrigins`. They must be JSON, under 64 KB, and carry the bridge's tag.
  Anything else is dropped.
- A link to any other origin opens in the system browser and never loads in
  the panel. A link that opens a new window always goes to the system browser.
- Treat every argument from the page as untrusted input, and clamp numbers
  before you use them.
- Event payloads are written into the page as JSON, never as script.

## Platforms

lib_webpanel uses whatever webview lib_webview provides:

- **macOS:** WKWebView. A separate cookie and storage store per
  `storageId` needs macOS 14 or newer.
- **Windows:** WebView2.
- **Linux:** WebKitGTK.

If none is available, `Panel::valid()` is false. Set
`LayoutState::webAvailable` to false and the native UI gets the whole window.

## Tests

The layout and bridge are tested on their own with Qt 6 (Core and Test):

```sh
cmake -S tests -B build/tests
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

## License

GPL-3.0-or-later, with the OpenSSL linking exception, the same terms as
Telegram Desktop and the Desktop App Toolkit it builds on. See
[LEGAL](LEGAL) and [LICENSE](LICENSE).
