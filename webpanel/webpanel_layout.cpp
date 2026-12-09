// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#include "webpanel/webpanel_layout.h"

#include <algorithm>

namespace WebPanel {

Tab ShownTab(const LayoutState &state) {
	return (state.tab == Tab::Native && state.nativeAllowed)
		? Tab::Native
		: Tab::Web;
}

LayoutResult ComputeLayout(
		QRect full,
		const LayoutState &state,
		const LayoutLimits &limits) {
	if (full.isEmpty()) {
		return {};
	}
	if (!state.webAvailable || state.nativeLocked) {
		return { .native = full };
	}
	if (ShownTab(state) == Tab::Web) {
		return { .web = full };
	}
	const auto wanted = (state.sidebarWidth > 0)
		? std::min(state.sidebarWidth, limits.maxSidebarWidth)
		: limits.defaultSidebarWidth;
	const auto available = full.width() - limits.minNativeWidth;
	const auto sidebar = std::clamp(wanted, 0, std::max(available, 0));
	if (sidebar <= 0) {
		return { .native = full };
	}
	return {
		.web = QRect(full.x(), full.y(), sidebar, full.height()),
		.native = QRect(
			full.x() + sidebar,
			full.y(),
			full.width() - sidebar,
			full.height()),
	};
}

} // namespace WebPanel
