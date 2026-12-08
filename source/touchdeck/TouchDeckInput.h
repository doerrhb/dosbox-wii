/*
 * TouchDeck touch routing and action dispatch. Platform-neutral: the caller
 * feeds one touch sample per poll and sends the returned events to DOS.
 *
 * One touch is one owner. A touch that starts on the tab strip changes page
 * and sends nothing. A touch that starts on a button owns that button until
 * it lifts or slides off it. Everything the session holds is released on
 * touch-up (hold), page change, Reset(), and sliding off.
 *
 * Tap and repeat pulses always finish their press/release, even if the touch
 * lifts first. A page change, Reset() or SetDeck() ends them immediately.
 */
#ifndef TOUCHDECK_INPUT_H
#define TOUCHDECK_INPUT_H

#include <string>
#include <vector>

#include "TouchDeckModel.h"

namespace touchdeck {

struct OutputEvent {
	enum Kind { KEY_DOWN, KEY_UP, JOY_DOWN, JOY_UP };
	Kind kind;
	std::string key;  // key name for KEY_*
	int joyButton;    // 1-based button for JOY_*

	OutputEvent(Kind k, const std::string & name, int joy)
		: kind(k), key(name), joyButton(joy) {}
};

class Session {
public:
	Session();

	// Shows deck from its initial page. Releases what an earlier deck held.
	void SetDeck(const Deck * deck, std::vector<OutputEvent> & out);

	// One poll. touching is whether the GamePad reports a touch; (u, v) is
	// its position in normalized panel coordinates; nowMs is a monotonic clock.
	void Update(bool touching, float u, float v, unsigned nowMs, std::vector<OutputEvent> & out);

	// Releases everything held and ignores the current touch until it lifts.
	// Call when the Home menu opens, the game pauses, loses focus or exits.
	void Reset(std::vector<OutputEvent> & out);

	int page() const { return page_; }

private:
	enum Owner { OWNER_NONE, OWNER_TAB, OWNER_BUTTON };

	// One button press in progress. Only one can be active at a time.
	struct Press {
		bool active;
		bool timed;          // ends at endAt even if the touch is still down
		unsigned endAt;
		std::vector<OutputEvent> events;  // in press order
		Press() : active(false), timed(false), endAt(0) {}
	};

	const Deck * deck_;
	int page_;
	bool wasTouching_;
	bool ignoreUntilUp_;
	Owner owner_;
	int ownerButton_;
	unsigned nextRepeatMs_;
	Press press_;

	// Outputs that are down, with a reference count. A modifier shared by two
	// presses stays down until the last one releases it.
	struct Held {
		OutputEvent event;
		int refs;
		Held(const OutputEvent & e) : event(e), refs(1) {}
	};
	std::vector<Held> held_;

	void ChangePage(int page, std::vector<OutputEvent> & out);
	void ReleaseAll(std::vector<OutputEvent> & out);
	void StartPress(const Action & action, bool timed, unsigned nowMs, std::vector<OutputEvent> & out);
	void EndPress(std::vector<OutputEvent> & out);
	void Down(const OutputEvent & e, std::vector<OutputEvent> & out);
	void Up(const OutputEvent & e, std::vector<OutputEvent> & out);
};

}  // namespace touchdeck

#endif
