// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#pragma once

#include <QtCore/QRect>

namespace WebPanel {

// The window has two tabs: the web app alone, or the web app's sidebar with
// the native app's own widgets beside it.
enum class Tab {
	Web,
	Native,
};

struct LayoutState {
	// The tab asked for, by the page or by the native app.
	Tab tab = Tab::Web;

	// Width of the web sidebar in logical pixels, as the page reports it.
	// Zero until the page says, then LayoutLimits::defaultSidebarWidth.
	int sidebarWidth = 0;

	// False keeps the native tab closed whatever `tab` says, for example
	// until the user has signed in to the web app.
	bool nativeAllowed = true;

	// The native app's own lock screen (a passcode) covers the whole
	// window: nothing of the web app is shown.
	bool nativeLocked = false;

	// False when there is no web app at all (no OS webview, or no URL).
	// The native app then gets the whole window, and `nativeAllowed` is
	// ignored: only the page can open that gate.
	bool webAvailable = true;
};

// The tab really shown: `state.tab`, unless the native tab isn't allowed.
[[nodiscard]] Tab ShownTab(const LayoutState &state);

struct LayoutLimits {
	int defaultSidebarWidth = 264;
	int maxSidebarWidth = 480;
	int minNativeWidth = 380;
};

struct LayoutResult {
	// An empty rect means that part is hidden.
	QRect web;
	QRect native;
};

// Splits the window body between the web panel (left) and the native
// widgets (right). The two never overlap, because a native webview always
// draws above the widgets painted by Qt.
[[nodiscard]] LayoutResult ComputeLayout(
	QRect full,
	const LayoutState &state,
	const LayoutLimits &limits = LayoutLimits());

} // namespace WebPanel
