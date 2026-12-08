/*
 * TouchDeck runtime: loads the deck, routes GamePad touches into the
 * session, draws the GamePad overlay and feeds DOS key output into the
 * keyboard chain. Headers here must stay free of libgui/ and drivers/
 * includes (see input.h, LOG() collision).
 */
#ifndef TOUCHDECK_RUNTIME_H
#define TOUCHDECK_RUNTIME_H

class KeyboardDriver;

//! Wraps the keyboard seen by DOS. TouchDeck key events are merged in
//! after the physical keyboard.
KeyboardDriver * TouchDeck_WrapKeyboard(KeyboardDriver * physical);

//! One GamePad touch sample per poll. Canvas coordinates are GamePad pixels.
//! Returns true when TouchDeck owns the GamePad this poll, so the trackpad
//! must not use the touch.
bool TouchDeck_Poll(bool touching, float canvasX, float canvasY);

//! True when a deck is running and will take the GamePad touch this frame. The
//! input driver uses it to keep touch from also pressing INPUT_BTN_A.
bool TouchDeck_Active();

//! Ends every TouchDeck press and removes the overlay when leaving the game.
void TouchDeck_Stop();

#endif
