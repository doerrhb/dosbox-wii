#include "TouchDeckInput.h"

namespace touchdeck {

// How long a tap or repeat pulse keeps its key down. DOS games often poll
// key state, so a same-frame down/up can be missed.
static const unsigned kTapMs = 40;

Session::Session()
	: deck_(NULL), page_(0), wasTouching_(false), ignoreUntilUp_(false),
	  owner_(OWNER_NONE), ownerButton_(-1), nextRepeatMs_(0)
{
}

void Session::SetDeck(const Deck * deck, std::vector<OutputEvent> & out)
{
	ReleaseAll(out);
	deck_ = deck;
	page_ = 0;
	if (deck_) {
		const int idx = FindPage(*deck_, deck_->initialPage);
		page_ = idx < 0 ? 0 : idx;
	}
	owner_ = OWNER_NONE;
	ownerButton_ = -1;
	ignoreUntilUp_ = wasTouching_;
}

void Session::Reset(std::vector<OutputEvent> & out)
{
	ReleaseAll(out);
	owner_ = OWNER_NONE;
	ownerButton_ = -1;
	ignoreUntilUp_ = wasTouching_;
}

void Session::ChangePage(int page, std::vector<OutputEvent> & out)
{
	// Page switches never leave keys down
	ReleaseAll(out);
	page_ = page;
}

void Session::ReleaseAll(std::vector<OutputEvent> & out)
{
	press_.active = false;
	press_.timed = false;
	press_.events.clear();
	// Reverse order: the last key pressed is the first released
	for (size_t i = held_.size(); i-- > 0;) {
		Held & h = held_[i];
		out.push_back(OutputEvent(
			h.event.kind == OutputEvent::KEY_DOWN ? OutputEvent::KEY_UP : OutputEvent::JOY_UP,
			h.event.key, h.event.joyButton));
	}
	held_.clear();
}

void Session::Down(const OutputEvent & e, std::vector<OutputEvent> & out)
{
	for (size_t i = 0; i < held_.size(); i++) {
		const OutputEvent & h = held_[i].event;
		if (h.kind == e.kind && h.key == e.key && h.joyButton == e.joyButton) {
			held_[i].refs++;
			return;
		}
	}
	held_.push_back(Held(e));
	out.push_back(e);
}

void Session::Up(const OutputEvent & e, std::vector<OutputEvent> & out)
{
	for (size_t i = 0; i < held_.size(); i++) {
		const OutputEvent & h = held_[i].event;
		if (h.kind == e.kind && h.key == e.key && h.joyButton == e.joyButton) {
			if (--held_[i].refs > 0)
				return;
			held_.erase(held_.begin() + i);
			OutputEvent up(e.kind == OutputEvent::KEY_DOWN ? OutputEvent::KEY_UP : OutputEvent::JOY_UP,
				e.key, e.joyButton);
			out.push_back(up);
			return;
		}
	}
}

void Session::StartPress(const Action & action, bool timed, unsigned nowMs, std::vector<OutputEvent> & out)
{
	if (press_.active)
		EndPress(out);

	press_.events.clear();
	if (action.type == ACTION_JOY_BUTTON) {
		press_.events.push_back(OutputEvent(OutputEvent::JOY_DOWN, "", action.joyButton));
	}
	else {
		// Modifiers go down first and come up last
		for (size_t i = 0; i < action.modifiers.size(); i++)
			press_.events.push_back(OutputEvent(OutputEvent::KEY_DOWN, action.modifiers[i], 0));
		press_.events.push_back(OutputEvent(OutputEvent::KEY_DOWN, action.key, 0));
	}

	for (size_t i = 0; i < press_.events.size(); i++)
		Down(press_.events[i], out);

	press_.active = true;
	press_.timed = timed;
	press_.endAt = nowMs + kTapMs;
}

void Session::EndPress(std::vector<OutputEvent> & out)
{
	if (!press_.active)
		return;
	// Reverse order: main key up, then modifiers
	for (size_t i = press_.events.size(); i-- > 0;) {
		const OutputEvent & e = press_.events[i];
		Up(e, out);
	}
	press_.active = false;
	press_.timed = false;
	press_.events.clear();
}

void Session::Update(bool touching, float u, float v, unsigned nowMs, std::vector<OutputEvent> & out)
{
	// Taps and repeat pulses finish on their own timer, touch or not
	if (press_.active && press_.timed && nowMs >= press_.endAt)
		EndPress(out);

	if (!touching) {
		if (press_.active && !press_.timed)
			EndPress(out);
		owner_ = OWNER_NONE;
		ownerButton_ = -1;
		ignoreUntilUp_ = false;
		wasTouching_ = false;
		return;
	}

	if (!deck_) {
		wasTouching_ = true;
		return;
	}

	if (ignoreUntilUp_) {
		wasTouching_ = true;
		return;
	}

	const Page & page = deck_->pages[page_];

	if (!wasTouching_) {
		// Touch down
		wasTouching_ = true;
		owner_ = OWNER_NONE;
		ownerButton_ = -1;

		const int tab = HitTab(deck_->pages.size(), u, v);
		if (tab >= 0) {
			owner_ = OWNER_TAB;
			if (tab != page_)
				ChangePage(tab, out);
			return;
		}

		const int index = HitButton(page, u, v);
		if (index < 0)
			return;  // empty panel space: consumed, does nothing

		const Button & button = page.buttons[index];
		owner_ = OWNER_BUTTON;
		ownerButton_ = index;
		if (button.action.activation == ACTIVATION_HOLD) {
			StartPress(button.action, false, nowMs, out);
		}
		else {
			StartPress(button.action, true, nowMs, out);
			if (button.action.activation == ACTIVATION_REPEAT)
				nextRepeatMs_ = nowMs + button.action.repeatDelayMs;
		}
		return;
	}

	// Touch held
	if (owner_ != OWNER_BUTTON || ownerButton_ < 0 || ownerButton_ >= (int)page.buttons.size())
		return;

	const Button & button = page.buttons[ownerButton_];
	if (!Inside(button.bounds, u, v)) {
		// Slid off the button. A tap or repeat pulse still finishes on its timer.
		// A hold releases now. Nothing re-presses until the touch lifts.
		if (!press_.timed)
			EndPress(out);
		owner_ = OWNER_NONE;
		ownerButton_ = -1;
		return;
	}

	if (button.action.activation == ACTIVATION_REPEAT && nowMs >= nextRepeatMs_) {
		StartPress(button.action, true, nowMs, out);
		nextRepeatMs_ = nowMs + button.action.repeatIntervalMs;
	}
}

}  // namespace touchdeck
