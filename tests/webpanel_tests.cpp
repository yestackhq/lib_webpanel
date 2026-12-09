// This file is part of lib_webpanel,
// a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
//
// For license and copyright information please follow this link:
// https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL
//
#include "webpanel/webpanel_bridge.h"
#include "webpanel/webpanel_layout.h"

#include <QtCore/QJsonObject>
#include <QtTest/QtTest>

using namespace WebPanel;

class WebPanelTests final : public QObject {
	Q_OBJECT

private slots:
	void webTabGetsEverything() {
		const auto full = QRect(0, 30, 1200, 800);
		const auto result = ComputeLayout(full, { .tab = Tab::Web });
		QCOMPARE(result.web, full);
		QVERIFY(result.native.isEmpty());
	}

	void nativeTabSplitsAtTheSidebar() {
		const auto full = QRect(0, 30, 1200, 800);
		const auto result = ComputeLayout(full, {
			.tab = Tab::Native,
			.sidebarWidth = 300,
		});
		QCOMPARE(result.web, QRect(0, 30, 300, 800));
		QCOMPARE(result.native, QRect(300, 30, 900, 800));
	}

	void sidebarDefaultsUntilThePageSays() {
		const auto result = ComputeLayout(QRect(0, 0, 1200, 800), {
			.tab = Tab::Native,
		});
		QCOMPARE(result.web.width(), LayoutLimits().defaultSidebarWidth);
	}

	void sidebarIsCappedAndLeavesTheNativeMinimum() {
		const auto limits = LayoutLimits();
		const auto wide = ComputeLayout(QRect(0, 0, 2000, 800), {
			.tab = Tab::Native,
			.sidebarWidth = 4000,
		});
		QCOMPARE(wide.web.width(), limits.maxSidebarWidth);

		const auto narrow = ComputeLayout(QRect(0, 0, 500, 800), {
			.tab = Tab::Native,
			.sidebarWidth = 300,
		});
		QCOMPARE(narrow.native.width(), limits.minNativeWidth);
		QCOMPARE(narrow.web.width(), 500 - limits.minNativeWidth);

		const auto tiny = ComputeLayout(QRect(0, 0, 300, 800), {
			.tab = Tab::Native,
		});
		QVERIFY(tiny.web.isEmpty());
		QCOMPARE(tiny.native, QRect(0, 0, 300, 800));
	}

	void closedGateKeepsTheWebTab() {
		const auto state = LayoutState{
			.tab = Tab::Native,
			.nativeAllowed = false,
		};
		QCOMPARE(ShownTab(state), Tab::Web);
		const auto result = ComputeLayout(QRect(0, 0, 1200, 800), state);
		QCOMPARE(result.web, QRect(0, 0, 1200, 800));
		QVERIFY(result.native.isEmpty());
	}

	void lockScreenCoversEverything() {
		const auto result = ComputeLayout(QRect(0, 0, 1200, 800), {
			.tab = Tab::Web,
			.nativeAllowed = false,
			.nativeLocked = true,
		});
		QVERIFY(result.web.isEmpty());
		QCOMPARE(result.native, QRect(0, 0, 1200, 800));
	}

	void noWebMeansNativeOnly() {
		const auto result = ComputeLayout(QRect(0, 0, 1200, 800), {
			.nativeAllowed = false,
			.webAvailable = false,
		});
		QVERIFY(result.web.isEmpty());
		QCOMPARE(result.native, QRect(0, 0, 1200, 800));
	}

	void emptyWindowShowsNothing() {
		const auto result = ComputeLayout(QRect(), { .tab = Tab::Native });
		QVERIFY(result.web.isEmpty());
		QVERIFY(result.native.isEmpty());
	}

	void parsesBridgeCalls() {
		const auto call = ParseBridgeCall(
			"{\"bridge\":\"webpanel\",\"method\":\"openTab\",\"args\":[\"native\"]}");
		QVERIFY(call.has_value());
		QCOMPARE(call->method, QStringLiteral("openTab"));
		QCOMPARE(call->args.size(), 1);
		QCOMPARE(call->args.at(0).toString(), QStringLiteral("native"));
	}

	void rejectsOtherMessages() {
		QVERIFY(!ParseBridgeCall("not json").has_value());
		const auto array = QByteArray("[\"webpanel\"]");
		QVERIFY(!ParseBridgeCall(array).has_value());
		const auto otherTag = QByteArray(
			"{\"bridge\":\"other\",\"method\":\"openTab\"}");
		const auto noMethod = QByteArray(
			"{\"bridge\":\"webpanel\",\"method\":\"\"}");
		QVERIFY(!ParseBridgeCall(otherTag).has_value());
		QVERIFY(!ParseBridgeCall(noMethod).has_value());

		auto huge = QByteArray("{\"bridge\":\"webpanel\",\"method\":\"x\",\"args\":[\"");
		huge.append(QByteArray(kMaxBridgeMessageBytes, 'a'));
		huge.append("\"]}");
		QVERIFY(!ParseBridgeCall(huge).has_value());
	}

	void emitScriptIsValidJson() {
		const auto script = EmitScript(
			QStringLiteral("tab"),
			QJsonObject{ { QStringLiteral("name"), QStringLiteral("a\"</script>") } });
		QVERIFY(script.startsWith("window.__webPanelEmit && "));
		const auto expected = QByteArray("\"tab\",{\"name\":\"a\\\"</script>\"}");
		QVERIFY(script.contains(expected));
	}

	void bridgeScriptListsTheApi() {
		const auto script = BridgeScript({
			.objectName = QStringLiteral("myApp"),
			.version = QStringLiteral("1.2.3"),
			.platform = QStringLiteral("mac"),
			.methods = { QStringLiteral("openTab") },
			.events = { QStringLiteral("tab"), QStringLiteral("unread") },
			.stateEvents = { QStringLiteral("tab") },
		});
		const QByteArray expected[] = {
			"var name = \"myApp\";",
			"var methods = [\"openTab\"];",
			"var events = [\"tab\",\"unread\"];",
			"var stateEvents = [\"tab\"];",
			"bridge: \"webpanel\",",
			"version: \"1.2.3\",",
		};
		for (const auto &line : expected) {
			QVERIFY2(script.contains(line), line.constData());
		}
		QVERIFY(!script.contains('%'));
	}

	void comparesOrigins() {
		const auto origin = QUrl(QStringLiteral("https://app.example.com"));
		QVERIFY(SameOrigin(
			origin,
			QUrl(QStringLiteral("https://APP.example.com:443/a/b?c"))));
		QVERIFY(!SameOrigin(
			origin,
			QUrl(QStringLiteral("http://app.example.com"))));
		QVERIFY(!SameOrigin(
			origin,
			QUrl(QStringLiteral("https://app.example.com:8443"))));
		QVERIFY(!SameOrigin(
			origin,
			QUrl(QStringLiteral("https://app.example.com.evil.test"))));
		QVERIFY(!SameOrigin(origin, QUrl()));
	}
};

QTEST_GUILESS_MAIN(WebPanelTests)
#include "webpanel_tests.moc"
