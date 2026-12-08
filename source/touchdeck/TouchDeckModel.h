/*
 * TouchDeck profile model: Deck, Page, Button and Action, plus the parser and
 * validator for the versioned .touchdeck.json format. Platform-neutral: no
 * libgui, SDL or DOSBox headers, so it builds and tests on the host.
 */
#ifndef TOUCHDECK_MODEL_H
#define TOUCHDECK_MODEL_H

#include <string>
#include <vector>

namespace touchdeck {

// The only schema version this build understands
static const int kSchemaVersion = 1;

// Pages per Deck and buttons per Page the validator accepts
static const size_t kMaxPages = 8;
static const size_t kMaxButtons = 64;
static const size_t kMaxDecor = 32;
static const size_t kMaxDecorText = 80;

// The tab strip occupies the top of the GamePad panel (normalized 0..1). No
// button may reach into it.
static const float kTabStripHeight = 0.12f;

struct Bounds {
	float x, y, w, h;
};

enum ActionType {
	ACTION_KEY,        // a DOS keyboard key, optionally with modifiers
	ACTION_JOY_BUTTON  // a DOS joystick button (1-based)
};

enum Activation {
	ACTIVATION_TAP,    // press and release at once
	ACTIVATION_HOLD,   // key down while the touch is held
	ACTIVATION_REPEAT  // pulses while held: one at touch, then after a delay, then every interval
};

struct Action {
	ActionType type;
	std::string key;                     // canonical key name (ACTION_KEY)
	std::vector<std::string> modifiers;  // "Shift", "Ctrl" or "Alt", pressed first
	int joyButton;                       // ACTION_JOY_BUTTON
	Activation activation;
	int repeatDelayMs;
	int repeatIntervalMs;

	Action();
};

struct Button {
	std::string id;
	std::string label;
	std::string preset;  // style preset name; "key" when absent
	Bounds bounds;
	Action action;
};

// Passive artwork drawn under the buttons. It never takes touches.
enum DecorType {
	DECOR_DIVIDER,  // a filled rectangle, typically a thin line
	DECOR_LABEL     // text centred in its bounds
};

struct Decor {
	DecorType type;
	std::string text;  // DECOR_LABEL
	Bounds bounds;

	Decor();
};

struct Page {
	std::string id;
	std::string tab;  // title shown on the tab strip
	std::vector<Button> buttons;
	std::vector<Decor> decor;  // optional "decor" section, drawn before the buttons
};

enum PadTargetType {
	PAD_TARGET_KEY,         // a DOS keyboard key
	PAD_TARGET_JOY_BUTTON, // a DOS joystick button (1-based)
	PAD_TARGET_MOUSE,      // a DOS mouse button
	PAD_TARGET_NONE        // the control does nothing
};

// One physical GamePad control the deck changes. Controls not listed keep their
// normal DOSBox behaviour.
struct PadOverride {
	std::string control;   // "a", "b", "x", "y", "zl", "zr", "plus", "minus", "thumb_l", "thumb_r", "up", "down", "left", "right"
	PadTargetType type;
	std::string key;       // PAD_TARGET_KEY
	int joyButton;         // PAD_TARGET_JOY_BUTTON
	std::string mouse;     // PAD_TARGET_MOUSE: "left", "right" or "middle"

	PadOverride();
};

struct Deck {
	std::string id;
	std::string name;
	bool enabled;
	std::string inputMode;   // "touchdeck" or "trackpad"
	std::string initialPage; // id of the page shown first; the first page when empty
	std::vector<Page> pages;
	std::vector<PadOverride> gamepad;  // optional "gamepad" section

	Deck();
};

// Parses and validates profile text. On failure returns false and sets error
// to a message for the user; out is then unspecified. Unknown fields are
// ignored so newer profiles can add data without breaking older parsers.
bool ParseDeck(const std::string & json, Deck & out, std::string & error);

// True if name is a key the DOS input path can send (see TouchDeckModel.cpp)
bool IsKnownKey(const std::string & name);

// Index of the page with this id, or -1
int FindPage(const Deck & deck, const std::string & id);

// Index of the button under (u, v) on the page, or -1. Coordinates are
// normalized panel coordinates, 0..1 from the top-left.
int HitButton(const Page & page, float u, float v);

// Index of the tab under (u, v) for a strip of pageCount tabs, or -1 when the
// point is below the strip or the strip is empty
int HitTab(size_t pageCount, float u, float v);

// Whether (u, v) lies inside the bounds
bool Inside(const Bounds & bounds, float u, float v);

}  // namespace touchdeck

#endif
