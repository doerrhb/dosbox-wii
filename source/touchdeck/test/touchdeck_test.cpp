// Host tests for the platform-neutral TouchDeck core.
// Build: c++ -std=c++98 -Wall -Wextra -I.. ../TouchDeckModel.cpp ../TouchDeckInput.cpp touchdeck_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "TouchDeckInput.h"

using namespace touchdeck;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static const char * kGood =
"{"
"  \"schema_version\": 1, \"id\": \"tie-prop\", \"name\": \"TIE\", \"future_field\": [1,2,{}],"
"  \"initial_page\": \"prop\","
"  \"pages\": ["
"    {\"id\": \"abc\", \"tab\": \"ABC\", \"buttons\": ["
"      {\"id\": \"a\", \"label\": \"A\", \"bounds\": {\"x\":0.04,\"y\":0.15,\"w\":0.28,\"h\":0.70},"
"       \"action\": {\"type\":\"key\",\"key\":\"A\"}}"
"    ]},"
"    {\"id\": \"prop\", \"tab\": \"PROP\", \"buttons\": ["
"      {\"id\": \"plus\", \"bounds\": {\"x\":0.04,\"y\":0.15,\"w\":0.28,\"h\":0.70},"
"       \"action\": {\"type\":\"key\",\"key\":\"+\",\"activation\":\"repeat\",\"repeat_delay_ms\":300,\"repeat_interval_ms\":100}},"
"      {\"id\": \"full\", \"bounds\": {\"x\":0.36,\"y\":0.15,\"w\":0.28,\"h\":0.70},"
"       \"action\": {\"type\":\"key\",\"key\":\"Backspace\"}},"
"      {\"id\": \"shiftx\", \"bounds\": {\"x\":0.68,\"y\":0.15,\"w\":0.28,\"h\":0.70},"
"       \"action\": {\"type\":\"key\",\"key\":\"x\",\"modifiers\":[\"Shift\",\"Ctrl\"]}},"
"      {\"id\": \"joy\", \"bounds\": {\"x\":0.04,\"y\":0.90,\"w\":0.20,\"h\":0.08},"
"       \"action\": {\"type\":\"joy_button\",\"button\":2,\"activation\":\"hold\"}}"
"    ]}"
"  ]"
"}";

static void TestParseGood()
{
	Deck d; std::string err;
	CHECK(ParseDeck(kGood, d, err));
	if (!err.empty()) std::printf("  err: %s\n", err.c_str());
	CHECK(d.pages.size() == 2);
	CHECK(d.initialPage == "prop");
	CHECK(d.inputMode == "touchdeck");
	CHECK(d.enabled);
	CHECK(d.pages[1].buttons.size() == 4);
	CHECK(d.pages[1].buttons[0].action.activation == ACTIVATION_REPEAT);
	CHECK(d.pages[1].buttons[0].action.repeatDelayMs == 300);
	CHECK(d.pages[1].buttons[2].action.key == "X");           // lowercase normalized
	CHECK(d.pages[1].buttons[2].action.modifiers.size() == 2);
	CHECK(d.pages[1].buttons[3].action.type == ACTION_JOY_BUTTON);
	CHECK(d.pages[1].buttons[3].action.joyButton == 2);
	CHECK(d.pages[1].buttons[3].action.activation == ACTIVATION_HOLD);
	CHECK(d.pages[1].buttons[0].label == "plus");              // label defaults to id
}

static void ExpectError(const std::string & json, const char * needle)
{
	Deck d; std::string err;
	bool ok = ParseDeck(json, d, err);
	if (ok || err.find(needle) == std::string::npos) {
		std::printf("FAIL expected error containing '%s', got ok=%d err='%s'\n", needle, ok, err.c_str());
		failures++;
	}
}

static std::string WithButtons(const std::string & buttons)
{
	return "{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[" + buttons + "]}]}";
}

static void TestValidation()
{
	ExpectError("{\"id\":\"x\",\"pages\":[]}", "schema_version");
	ExpectError("{\"schema_version\":2,\"id\":\"x\",\"pages\":[]}", "newer than this build");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"pages\":[]}", "1 to 8 pages");
	ExpectError("{\"schema_version\":1,\"id\":\"bad id\",\"pages\":[]}", "\"id\"");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"\",\"buttons\":[]}]}", "tab");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"input_mode\":\"mouse\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[]}]}", "input_mode");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"initial_page\":\"nope\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[]}]}", "initial_page");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[]},{\"id\":\"p\",\"tab\":\"Q\",\"buttons\":[]}]}", "duplicate page");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[]}],}", "expected a field name");
	ExpectError("{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[]}]} junk", "after the profile");

	const std::string ok = "\"action\":{\"type\":\"key\",\"key\":\"A\"}";
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.05,\"w\":0.1,\"h\":0.1}," + ok + "}"), "tab strip");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0.95,\"y\":0.2,\"w\":0.1,\"h\":0.1}," + ok + "}"), "within the panel");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0,\"h\":0.1}," + ok + "}"), "above 0");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1},\"action\":{\"type\":\"key\",\"key\":\"Bogus\"}}"), "unknown key");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1},\"action\":{\"type\":\"key\",\"key\":\"A\",\"modifiers\":[\"Win\"]}}"), "modifiers");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1},\"action\":{\"type\":\"joy_button\",\"button\":9}}"), "button");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1},\"action\":{\"type\":\"key\",\"key\":\"A\",\"activation\":\"toggle\"}}"), "activation");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1},\"action\":{\"type\":\"key\",\"key\":\"A\",\"repeat_interval_ms\":5}}"), "repeat_interval_ms");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.1,\"h\":0.1}," + ok + "},"
		"{\"id\":\"b\",\"bounds\":{\"x\":0.5,\"y\":0.2,\"w\":0.1,\"h\":0.1}," + ok + "}"), "duplicate button");
	ExpectError(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.5,\"h\":0.1}," + ok + "},"
		"{\"id\":\"c\",\"bounds\":{\"x\":0.4,\"y\":0.2,\"w\":0.1,\"h\":0.1}," + ok + "}"), "overlaps");

	// Touching edges is not overlap
	Deck d; std::string err;
	CHECK(ParseDeck(WithButtons("{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.5,\"h\":0.1}," + ok + "},"
		"{\"id\":\"c\",\"bounds\":{\"x\":0.5,\"y\":0.2,\"w\":0.5,\"h\":0.1}," + ok + "}"), d, err));
}

static void TestHitTest()
{
	Deck d; std::string err;
	CHECK(ParseDeck(kGood, d, err));
	const Page & prop = d.pages[1];
	CHECK(HitButton(prop, 0.10f, 0.50f) == 0);
	CHECK(HitButton(prop, 0.40f, 0.50f) == 1);
	CHECK(HitButton(prop, 0.50f, 0.50f) == 1);        // inside "full" (0.36-0.64)
	CHECK(HitButton(prop, 0.80f, 0.50f) == 2);
	CHECK(HitButton(prop, 0.10f, 0.10f) == -1);       // tab strip area
	CHECK(HitButton(prop, 0.10f, 0.14f) == -1);       // above the button (y 0.15)
	CHECK(HitButton(prop, 0.10f, 0.15f) == 0);        // top edge included
	CHECK(HitButton(prop, 0.10f, 0.85f) == -1);       // bottom edge excluded
	CHECK(HitButton(prop, 0.10f, 0.90f) == 3);

	CHECK(HitTab(2, 0.25f, 0.05f) == 0);
	CHECK(HitTab(2, 0.75f, 0.05f) == 1);
	CHECK(HitTab(2, 0.75f, 0.12f) == -1);             // strip ends at 0.12
	CHECK(HitTab(1, 0.99f, 0.05f) == 0);
	CHECK(HitTab(3, 1.00f, 0.05f) == -1);
	CHECK(FindPage(d, "abc") == 0);
	CHECK(FindPage(d, "zzz") == -1);
}

static int CountKind(const std::vector<OutputEvent> & ev, OutputEvent::Kind k, const std::string & key)
{
	int n = 0;
	for (size_t i = 0; i < ev.size(); i++)
		if (ev[i].kind == k && ev[i].key == key) n++;
	return n;
}

// Downs minus ups across all outputs. Zero means nothing is left held.
static int Balance(const std::vector<OutputEvent> & ev)
{
	int b = 0;
	for (size_t i = 0; i < ev.size(); i++) {
		if (ev[i].kind == OutputEvent::KEY_DOWN || ev[i].kind == OutputEvent::JOY_DOWN) b++;
		else b--;
	}
	return b;
}

static Deck Load()
{
	Deck d; std::string err;
	ParseDeck(kGood, d, err);
	return d;
}

static void TestTapCompletesAfterLift()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);
	CHECK(s.page() == 1);
	CHECK(out.empty());

	s.Update(true, 0.50f, 0.50f, 0, out);          // Backspace down
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "Backspace") == 1);
	s.Update(false, 0, 0, 10, out);                // lift early
	CHECK(CountKind(out, OutputEvent::KEY_UP, "Backspace") == 0);  // pulse still running
	s.Update(false, 0, 0, 40, out);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "Backspace") == 1);
	CHECK(Balance(out) == 0);
}

static void TestRepeatWhileHeld()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);

	// "+" repeats: first pulse at 0, next after 300 ms, then every 100 ms
	s.Update(true, 0.10f, 0.50f, 0, out);
	for (unsigned t = 1; t < 300; t++) s.Update(true, 0.10f, 0.50f, t, out);
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "+") == 1);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "+") == 1);
	for (unsigned t = 300; t <= 500; t++) s.Update(true, 0.10f, 0.50f, t, out);
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "+") == 4);  // 0, 300, 400, 500
	CHECK(CountKind(out, OutputEvent::KEY_UP, "+") == 3);    // the 500 pulse is still down

	s.Update(false, 0, 0, 600, out);   // lift: no new pulses, last one finishes
	for (unsigned t = 601; t < 700; t++) s.Update(false, 0, 0, t, out);
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "+") == 4);
	CHECK(Balance(out) == 0);
}

static void TestHoldJoyAndModifiers()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);

	s.Update(true, 0.10f, 0.90f, 0, out);          // joy 2 hold
	CHECK(CountKind(out, OutputEvent::JOY_DOWN, "") == 1);
	s.Update(true, 0.10f, 0.90f, 500, out);
	CHECK(CountKind(out, OutputEvent::JOY_UP, "") == 0);
	s.Update(false, 0, 0, 600, out);
	CHECK(CountKind(out, OutputEvent::JOY_UP, "") == 1);
	CHECK(Balance(out) == 0);

	out.clear();
	s.Update(true, 0.80f, 0.50f, 0, out);          // Shift+Ctrl+X
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "Shift") == 1);
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "Ctrl") == 1);
	CHECK(CountKind(out, OutputEvent::KEY_DOWN, "X") == 1);
	s.Update(false, 0, 0, 100, out);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "Shift") == 1);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "Ctrl") == 1);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "X") == 1);
	CHECK(Balance(out) == 0);
}

static void TestTabReleasesPendingPulse()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);

	s.Update(true, 0.10f, 0.50f, 0, out);          // "+" tap
	s.Update(false, 0, 0, 10, out);                // lifted, pulse still running
	s.Update(true, 0.20f, 0.05f, 20, out);         // new touch on the ABC tab
	CHECK(s.page() == 0);
	CHECK(CountKind(out, OutputEvent::KEY_UP, "+") == 1);  // released before the page changed
	CHECK(Balance(out) == 0);
	s.Update(false, 0, 0, 30, out);
	CHECK(Balance(out) == 0);
}

static void TestResetIgnoresUntilUp()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);

	s.Update(true, 0.10f, 0.90f, 0, out);          // joy held
	s.Reset(out);
	CHECK(CountKind(out, OutputEvent::JOY_UP, "") == 1);
	size_t before = out.size();
	s.Update(true, 0.10f, 0.90f, 100, out);        // same touch: no re-press
	CHECK(out.size() == before);
	s.Update(false, 0, 0, 110, out);
	s.Update(true, 0.10f, 0.90f, 120, out);        // new touch presses again
	CHECK(CountKind(out, OutputEvent::JOY_DOWN, "") == 2);
	s.Update(false, 0, 0, 130, out);
	CHECK(Balance(out) == 0);
}

static void TestSlideOffReleasesHoldWithoutRepress()
{
	Deck d = Load();
	Session s; std::vector<OutputEvent> out;
	s.SetDeck(&d, out);

	s.Update(true, 0.10f, 0.90f, 0, out);          // joy held
	s.Update(true, 0.50f, 0.50f, 10, out);         // slid off the button
	CHECK(CountKind(out, OutputEvent::JOY_UP, "") == 1);
	s.Update(true, 0.10f, 0.90f, 20, out);         // back on it: no re-press
	CHECK(CountKind(out, OutputEvent::JOY_DOWN, "") == 1);
	s.Update(false, 0, 0, 30, out);
	CHECK(Balance(out) == 0);
}

static std::string WithGamepad(const std::string & gp)
{
	return "{\"schema_version\": 1, \"id\": \"g\", \"name\": \"g\", \"pages\": [{\"id\": \"p\", \"tab\": \"P\", \"buttons\": ["
		"{\"id\": \"a\", \"bounds\": {\"x\":0.04,\"y\":0.15,\"w\":0.28,\"h\":0.70}, \"action\": {\"type\":\"key\",\"key\":\"A\"}}]}], \"gamepad\": " + gp + "}";
}

static void TestGamepadOverrides()
{
	Deck d; std::string err;
	CHECK(ParseDeck(WithGamepad("{\"zl\": {\"type\": \"key\", \"key\": \"Enter\"}, \"b\": {\"type\": \"joy_button\", \"button\": 3}, \"thumb_l\": {\"type\": \"none\"}, \"up\": {\"type\": \"mouse\", \"button\": \"middle\"}}"), d, err));
	CHECK(d.gamepad.size() == 4);
	CHECK(d.gamepad[0].control == "zl" && d.gamepad[0].type == PAD_TARGET_KEY && d.gamepad[0].key == "Enter");
	CHECK(d.gamepad[1].type == PAD_TARGET_JOY_BUTTON && d.gamepad[1].joyButton == 3);
	CHECK(d.gamepad[2].type == PAD_TARGET_NONE);
	CHECK(d.gamepad[3].type == PAD_TARGET_MOUSE && d.gamepad[3].mouse == "middle");

	ExpectError(WithGamepad("{\"l\": {\"type\": \"none\"}}"), "reserved");
	ExpectError(WithGamepad("{\"home\": {\"type\": \"none\"}}"), "reserved");
	ExpectError(WithGamepad("{\"nose\": {\"type\": \"none\"}}"), "unknown GamePad control");
	ExpectError(WithGamepad("{\"a\": {\"type\": \"joy_button\", \"button\": 5}}"), "button");
	ExpectError(WithGamepad("{\"a\": {\"type\": \"mouse\", \"button\": \"nose\"}}"), "mouse button");
	ExpectError(WithGamepad("{\"a\": {\"type\": \"key\", \"key\": \"Bogus\"}}"), "unknown key");
	ExpectError(WithGamepad("[]"), "gamepad");
}

static void TestDecor()
{
	const std::string ok = "\"action\":{\"type\":\"key\",\"key\":\"A\"}";
	const std::string btn = "{\"id\":\"b\",\"bounds\":{\"x\":0,\"y\":0.2,\"w\":0.5,\"h\":0.1}," + ok + "}";
	const std::string head = "{\"schema_version\":1,\"id\":\"x\",\"pages\":[{\"id\":\"p\",\"tab\":\"P\",\"buttons\":[" + btn + "],\"decor\":[";

	ExpectError(head + "{\"type\":\"line\",\"bounds\":{\"x\":0,\"y\":0.5,\"w\":1,\"h\":0.01}}]}]}", "decor type");
	ExpectError(head + "{\"type\":\"label\",\"bounds\":{\"x\":0,\"y\":0.5,\"w\":1,\"h\":0.1}}]}]}", "\"text\"");
	ExpectError(head + "{\"type\":\"divider\",\"bounds\":{\"x\":0,\"y\":0.05,\"w\":1,\"h\":0.01}}]}]}", "tab strip");
	ExpectError(head + "{\"type\":\"divider\",\"bounds\":{\"x\":0.5,\"y\":0.5,\"w\":0.9,\"h\":0.01}}]}]}", "within the panel");

	Deck d; std::string err;
	// Decor may sit under a button: no overlap rule
	CHECK(ParseDeck(head + "{\"type\":\"divider\",\"bounds\":{\"x\":0,\"y\":0.25,\"w\":1,\"h\":0.01}},"
		"{\"type\":\"label\",\"text\":\"VIEW\",\"bounds\":{\"x\":0.5,\"y\":0.2,\"w\":0.5,\"h\":0.1}}]}]}", d, err));
	CHECK(d.pages[0].decor.size() == 2);
	CHECK(d.pages[0].decor[0].type == DECOR_DIVIDER);
	CHECK(d.pages[0].decor[1].type == DECOR_LABEL);
	CHECK(d.pages[0].decor[1].text == "VIEW");
}

int main()
{
	TestDecor();
	TestParseGood();
	TestValidation();
	TestHitTest();
	TestTapCompletesAfterLift();
	TestRepeatWhileHeld();
	TestHoldJoyAndModifiers();
	TestTabReleasesPendingPulse();
	TestResetIgnoresUntilUp();
	TestSlideOffReleasesHoldWithoutRepress();
	TestGamepadOverrides();
	std::printf("%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
	return failures ? 1 : 0;
}
