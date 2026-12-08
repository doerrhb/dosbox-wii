/*
 * TouchDeck runtime. See TouchDeckRuntime.h.
 *
 * The deck lives at SD:/DOSBox/touchdeck.json for now. It is loaded once,
 * on the first touch the runtime sees while the game is running.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "drivers/Platform.h"
#include "drivers/VideoDriver.h"
#include "drivers/EmulatorVideoDriver.h"
#include "drivers/KeyboardDriver.h"
#include "drivers/Time.h"
#include "libgui/GuiTextRenderer.h"
#include "dosboxsupport.h"
#include "menu/gamesave.h"
#include "menu/controlslive.h"
#include "menu/controlsmapper.h"
#include "menu/controlsmodel.h"
#include "menu/menu.h"
#include "sdlshim/SDL_input.h"
#include "osk.h"
#include "TouchDeckInput.h"
#include "TouchDeckRuntime.h"

namespace {

// Largest button text size as a fraction of the GamePad height
const float kFontFraction = 0.065f;
const int kMinPixels = 6;
// Room kept free around wrapped text: total width and height
const int kPadX = 18;
const int kPadY = 14;
// Labels wrap at this fraction of the inner width, so text never nearly fills a button on one line
const float kWrapFraction = 0.85f;
// Border drawn around each button so it reads as a button
const PixelColor kButtonEdge = { 110, 116, 128, 255 };

// Colours (RGBA)
const PixelColor kBackground = { 16, 16, 16, 255 };
const PixelColor kTabIdle = { 48, 48, 48, 255 };
const PixelColor kTabActive = { 90, 90, 110, 255 };
const PixelColor kButton = { 60, 64, 72, 255 };
const PixelColor kButtonDown = { 200, 150, 40, 255 };
const PixelColor kText = { 240, 240, 240, 255 };
const PixelColor kDivider = { 90, 96, 106, 255 };

bool loadTried = false;
std::string loadedConf;     // the game conf the loaded deck came from
int loadedRun = -1;         // the DOSBox run it was loaded in
bool deckReady = false;     // a deck is loaded, enabled and in touchdeck mode
bool overlayOn = false;
int touchedButton = -1;     // button under the touch, for the pressed highlight
bool layoutReady = false;   // text sizes below are measured for the loaded deck
int tabPixels = 0;          // one size for all tab names
std::vector<int> pagePixels; // per page: one size for its buttons and decor labels

touchdeck::Deck deck;
touchdeck::Session session;
std::vector<touchdeck::OutputEvent> outputs;

// Key events waiting for the keyboard poll
std::vector<KeyEvent> pendingKeys;
uint16_t modBits = KEYMOD_NONE;

Ticks startTicks;
bool started = false;

unsigned NowMs()
{
	Ticks t = SystemTime::now();
	if (!started)
	{
		startTicks = t;
		started = true;
	}
	return SystemTime::diffMillisecs(startTicks, t);
}

// HID usage and implicit modifier for a key name from the deck
bool KeyUsage(const std::string & name, uint16_t & usage, uint16_t & implicitMod)
{
	implicitMod = KEYMOD_NONE;
	usage = 0;

	if (name.size() == 1)
	{
		char c = name[0];
		if (c >= 'A' && c <= 'Z') { usage = 0x04 + (c - 'A'); return true; }
		if (c >= 'a' && c <= 'z') { usage = 0x04 + (c - 'a'); return true; }
		if (c >= '1' && c <= '9') { usage = 0x1E + (c - '1'); return true; }
		if (c == '0') { usage = 0x27; return true; }
		switch (c)
		{
			case '-': usage = 0x2D; return true;
			case '=': usage = 0x2E; return true;
			case '+': usage = 0x2E; implicitMod = KEYMOD_LSHIFT; return true;
			case '[': usage = 0x2F; return true;
			case ']': usage = 0x30; return true;
			case '\\': usage = 0x31; return true;
			case ';': usage = 0x33; return true;
			case '\'': usage = 0x34; return true;
			case '`': usage = 0x35; return true;
			case ',': usage = 0x36; return true;
			case '.': usage = 0x37; return true;
			case '/': usage = 0x38; return true;
		}
		return false;
	}

	struct Named { const char * name; uint16_t usage; };
	static const Named named[] = {
		{ "Enter", 0x28 }, { "Esc", 0x29 }, { "Backspace", 0x2A }, { "Tab", 0x2B },
		{ "Space", 0x2C }, { "Insert", 0x49 }, { "Home", 0x4A }, { "PageUp", 0x4B },
		{ "Delete", 0x4C }, { "End", 0x4D }, { "PageDown", 0x4E }, { "Right", 0x4F },
		{ "Left", 0x50 }, { "Down", 0x51 }, { "Up", 0x52 },
		{ "KP /", 0x54 }, { "KP *", 0x55 }, { "KP -", 0x56 }, { "KP +", 0x57 },
		{ "KP Enter", 0x58 }, { "KP 1", 0x59 }, { "KP 2", 0x5A }, { "KP 3", 0x5B },
		{ "KP 4", 0x5C }, { "KP 5", 0x5D }, { "KP 6", 0x5E }, { "KP 7", 0x5F },
		{ "KP 8", 0x60 }, { "KP 9", 0x61 }, { "KP 0", 0x62 }, { "KP .", 0x63 },
		{ "Ctrl", 0xE0 }, { "Shift", 0xE1 }, { "Alt", 0xE2 },
	};
	for (size_t i = 0; i < sizeof(named) / sizeof(named[0]); i++)
	{
		if (name == named[i].name)
		{
			usage = named[i].usage;
			return true;
		}
	}
	if (name.size() >= 2 && name[0] == 'F')
	{
		int n = atoi(name.c_str() + 1);
		if (n >= 1 && n <= 12)
		{
			usage = (uint16_t)(0x3A + (n - 1));
			return true;
		}
	}
	return false;
}

// Modifier bit for a modifier usage (Ctrl, Shift, Alt)
uint16_t ModifierBit(uint16_t usage)
{
	switch (usage)
	{
		case 0xE0: return KEYMOD_LCTRL;
		case 0xE1: return KEYMOD_LSHIFT;
		case 0xE2: return KEYMOD_LALT;
	}
	return KEYMOD_NONE;
}

void Emit(std::vector<touchdeck::OutputEvent> & events)
{
	for (size_t i = 0; i < events.size(); i++)
	{
		const touchdeck::OutputEvent & e = events[i];
		if (e.kind != touchdeck::OutputEvent::KEY_DOWN && e.kind != touchdeck::OutputEvent::KEY_UP)
			continue;	// joystick output is not wired yet

		uint16_t usage, implicitMod;
		if (!KeyUsage(e.key, usage, implicitMod))
			continue;

		bool down = (e.kind == touchdeck::OutputEvent::KEY_DOWN);
uint16_t mod = ModifierBit(usage);
		if (mod != KEYMOD_NONE)
		{
			if (down) modBits |= mod;
			else modBits &= (uint16_t)~mod;
		}

		KeyEvent ev;
		ev.hidUsage = usage;
		ev.modifiers = (uint16_t)(modBits | (down ? implicitMod : 0));
		ev.pressed = down;
		pendingKeys.push_back(ev);
	}
	events.clear();
}

std::string TrimText(const std::string & s)
{
	const char * ws = " \t\r\n";
	size_t a = s.find_first_not_of(ws);
	if (a == std::string::npos)
		return std::string();
	size_t b = s.find_last_not_of(ws);
	return s.substr(a, b - a + 1);
}

std::string LowerText(const std::string & s)
{
	std::string out = s;
	for (size_t i = 0; i < out.size(); i++)
		out[i] = (char)tolower((unsigned char)out[i]);
	return out;
}

bool ReadText(const std::string & path, std::string & out)
{
	FILE * f = fopen(path.c_str(), "rb");
	if (!f)
		return false;

	char buf[1024];
	size_t n;
	out.clear();
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		out.append(buf, n);
	fclose(f);
	return true;
}

// Absolute on the Wii ("sd:/...") and the Wii U ("/vol/..."), not relative to the DOSBox folder
bool IsRootedPath(const std::string & p)
{
	if (!p.empty() && (p[0] == '/' || p[0] == '\\'))
		return true;
	size_t n = 0;
	while (n < p.size() && isalnum((unsigned char)p[n]))
		n++;
	return n > 1 && n < p.size() && p[n] == ':';
}

std::string DirOf(const std::string & path)
{
	size_t s = path.find_last_of("/\\");
	return s == std::string::npos ? std::string() : path.substr(0, s);
}

// The conf's [touchdeck] layout value, or empty when it has none
std::string ConfLayout(const std::string & text)
{
	std::string section;
	size_t pos = 0;
	while (pos < text.size())
	{
		size_t end = text.find('\n', pos);
		if (end == std::string::npos)
			end = text.size();
		std::string line = TrimText(text.substr(pos, end - pos));
		pos = end + 1;

		if (line.empty() || line[0] == '#' || line[0] == ';')
			continue;
		if (line[0] == '[')
		{
			size_t close = line.find(']');
			section = LowerText(TrimText(line.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
			continue;
		}
		size_t eq = line.find('=');
		if (section == "touchdeck" && eq != std::string::npos && LowerText(TrimText(line.substr(0, eq))) == "layout")
			return TrimText(line.substr(eq + 1));
	}
	return std::string();
}

// GamePad overrides. A deck's "gamepad" section changes the live mapper binds of the
// listed controls, in memory only (the mapper file is never written). The binds each
// changed source had are kept, so they can be put back when the deck goes away.
struct SavedSource {
	int source;
	std::string event;
};
std::vector<SavedSource> savedSources;
bool padApplied = false;

int ControlFor(const std::string & name)
{
	if (name == "a") return INPUT_BTN_A;
	if (name == "b") return INPUT_BTN_B;
	if (name == "x") return INPUT_BTN_X;
	if (name == "y") return INPUT_BTN_Y;
	if (name == "zl") return INPUT_TRIGGER_ZL;
	if (name == "zr") return INPUT_TRIGGER_ZR;
	if (name == "plus") return INPUT_BTN_PLUS;
	if (name == "minus") return INPUT_BTN_MINUS;
	if (name == "thumb_l") return (int)INPUT_THUMB_L | BIND_STICK_CLICK;
	if (name == "thumb_r") return (int)INPUT_THUMB_R | BIND_STICK_CLICK;
	if (name == "up") return INPUT_BTN_UP;
	if (name == "down") return INPUT_BTN_DOWN;
	if (name == "left") return INPUT_BTN_LEFT;
	if (name == "right") return INPUT_BTN_RIGHT;
	return -1;
}

bool TargetFor(const touchdeck::PadOverride & o, BindingTarget & t)
{
	switch (o.type)
	{
		case touchdeck::PAD_TARGET_KEY:
			t = BindingTarget(TARGET::KEY, Catalog_Find(TARGET::KEY, o.key.c_str()));
			return t.code >= 0;
		case touchdeck::PAD_TARGET_JOY_BUTTON:
			t = BindingTarget(TARGET::JOYSTICK, o.joyButton - 1);
			return true;
		case touchdeck::PAD_TARGET_MOUSE:
			t = BindingTarget(TARGET::MOUSE, Catalog_Find(TARGET::MOUSE, (o.mouse + " button").c_str()));
			return t.code >= 0;
		case touchdeck::PAD_TARGET_NONE:
			t = BindingTarget();
			return true;
	}
	return false;
}

// Puts back the binds the overrides replaced
void RestoreGamepad()
{
	if (!padApplied)
		return;
	PadMapper & mapper = Mapper_Live();
	for (size_t i = savedSources.size(); i-- > 0; )
		mapper.setEvent(0, savedSources[i].source, savedSources[i].event.c_str());
	savedSources.clear();
	padApplied = false;
	InputHal_RefreshPadRouting();
}

// Applies the overrides. A source that has more than one bind is left alone, because
// the mapper can only put back one bind per source.
void ApplyGamepad(const std::vector<touchdeck::PadOverride> & overrides)
{
	PadMapper & mapper = Mapper_Live();
	for (size_t i = 0; i < overrides.size(); i++)
	{
		const touchdeck::PadOverride & o = overrides[i];
		const int control = ControlFor(o.control);
		const int source = control < 0 ? -1 : Pad_SourceOfControl(control);
		BindingTarget target;
		std::string event;
		if (source < 0 || !TargetFor(o, target) || !Mapper_EventFor(0, target, event))
			continue;
		if (!event.empty() && !mapper.eventExists(event.c_str()))
			continue;

		std::vector<std::string> before = mapper.events(0, source);
		if (before.size() > 1)
			continue;

		SavedSource saved;
		saved.source = source;
		saved.event = before.empty() ? std::string() : before[0];
		if (mapper.setEvent(0, source, event.c_str()))
			savedSources.push_back(saved);
	}
	padApplied = true;
	InputHal_RefreshPadRouting();
}

// The deck for the game DOSBox is running: the [touchdeck] layout of its conf, else the
// sidecar name.touchdeck.json next to name.conf. Nothing else is read.
void Load()
{
	loadTried = true;
	loadedRun = RunNumber();
	loadedConf = GetGameConf();

	RestoreGamepad();
	if (deckReady)
	{
		session.Reset(outputs);
		Emit(outputs);
		deckReady = false;
	}
	touchedButton = -1;
	layoutReady = false;
	if (loadedConf.empty())
		return;

	std::string confPath = loadedConf;
	if (!IsRootedPath(confPath))
	{
		const std::string base = GameSave_Live().dosboxDirectory();
		if (!base.empty())
			confPath = base + "/" + confPath;
	}

	std::string confText;
	if (!ReadText(confPath, confText))
		return;

	std::string layout = ConfLayout(confText);
	std::string path;
	if (!layout.empty())
		path = IsRootedPath(layout) ? layout : DirOf(confPath) + "/" + layout;
	else
	{
		path = confPath;
		if (path.size() > 5 && path.compare(path.size() - 5, 5, ".conf") == 0)
			path.erase(path.size() - 5);
		path += ".touchdeck.json";
	}

	std::string text, error;
	if (!ReadText(path, text))
		return;
	touchdeck::Deck candidate;
	if (!touchdeck::ParseDeck(text, candidate, error))
		return;
	if (!candidate.enabled || candidate.inputMode != "touchdeck")
		return;

	deck = candidate;
	deckReady = true;
	session.SetDeck(&deck, outputs);
	Emit(outputs);
	ApplyGamepad(deck.gamepad);
}

int TextWidth(const std::string & text)
{
	std::vector<wchar_t> wide(text.size() + 1);
	size_t len = GuiTextRenderer::utf8ToWide(text.c_str(), &wide[0], wide.size());
	GuiTextRun run = { &wide[0], len };
	return fontSystem->getWidth(&run, 1);
}

// Splits text into lines of at most maxW pixels at the current font size.
// Breaks at spaces; a word longer than maxW is kept whole on its own line.
void WrapText(const std::string & text, int maxW, std::vector<std::string> & lines)
{
	lines.clear();
	std::string line;
	size_t pos = 0;
	while (pos <= text.size())
	{
		size_t sp = text.find(' ', pos);
		std::string word = text.substr(pos, sp == std::string::npos ? std::string::npos : sp - pos);
		pos = (sp == std::string::npos) ? text.size() + 1 : sp + 1;
		if (word.empty())
			continue;
		std::string trial = line.empty() ? word : line + " " + word;
		if (line.empty() || TextWidth(trial) <= maxW)
			line = trial;
		else
		{
			lines.push_back(line);
			line = word;
		}
	}
	if (!line.empty())
		lines.push_back(line);
}

// True when the text, wrapped to the box, fits inside the box at the current font size.
// Every word must fit the width on its own, so a long word shrinks the text instead of overflowing.
bool FitsBox(const std::string & text, float w, float h)
{
	const int maxW = (int)w - kPadX;
	const int maxH = (int)h - kPadY;
	std::vector<std::string> lines;
	WrapText(text, (int)((w - kPadX) * kWrapFraction), lines);
	const int lineH = (int)fontSystem->getLineHeight();
	if (lines.empty())
		return true;
	for (size_t i = 0; i < lines.size(); i++)
		if (TextWidth(lines[i]) > maxW)
			return false;
	return (int)lines.size() * lineH <= maxH;
}

// Largest whole-pixel size, at most maxPixels, at which the label fits its box.
int FitPixels(const std::string & text, float w, float h, int maxPixels)
{
	int px = maxPixels;
	for (;;)
	{
		fontSystem->setPixelSize((int16_t)px);
		if (px <= kMinPixels || FitsBox(text, w, h))
			return px;
		px--;
	}
}

// Draws the label centred in its box, wrapped onto as many lines as it needs.
// The size is the deck-wide size so every label in a deck uses one font size.
void DrawLabel(const std::string & text, float x, float y, float w, float h, int px, PixelColor color)
{
	if (text.empty())
		return;
	fontSystem->setPixelSize((int16_t)px);
	std::vector<std::string> lines;
	WrapText(text, (int)((w - kPadX) * kWrapFraction), lines);
	const int lineH = (int)fontSystem->getLineHeight();
	float top = y + h / 2 - lines.size() * lineH / 2.0f;
	for (size_t i = 0; i < lines.size(); i++)
	{
		std::vector<wchar_t> wide(lines[i].size() + 1);
		size_t len = GuiTextRenderer::utf8ToWide(lines[i].c_str(), &wide[0], wide.size());
		GuiTextRun run = { &wide[0], len };
		fontSystem->drawText((int16_t)(x + w / 2), (int16_t)(top + i * lineH + lineH / 2),
			&run, 1, color, GUI_TEXT_JUSTIFY_CENTER | GUI_TEXT_ALIGN_GLYPH_MIDDLE);
	}
}

// Tab names share one size: the smallest that fits every tab. Each page's
// buttons and decor labels share one size, chosen from that page alone, so a
// page with few buttons may use bigger text than a crowded one.
void ComputeLayout(float W, float H)
{
	const float tabH = H * touchdeck::kTabStripHeight;
	const size_t pageCount = deck.pages.size();
	const float tabW = W / (pageCount ? pageCount : 1);
	const int maxPixels = (int)(H * kFontFraction);
	tabPixels = maxPixels;
	pagePixels.assign(pageCount, maxPixels);
	for (size_t p = 0; p < pageCount; p++)
	{
		const touchdeck::Page & page = deck.pages[p];
		tabPixels = FitPixels(page.tab, tabW, tabH, tabPixels);
		int px = maxPixels;
		for (size_t i = 0; i < page.decor.size(); i++)
			if (page.decor[i].type == touchdeck::DECOR_LABEL)
				px = FitPixels(page.decor[i].text, page.decor[i].bounds.w * W, page.decor[i].bounds.h * H, px);
		for (size_t i = 0; i < page.buttons.size(); i++)
		{
			const touchdeck::Button & b = page.buttons[i];
			px = FitPixels(b.label.empty() ? b.id : b.label, b.bounds.w * W, b.bounds.h * H, px);
		}
		pagePixels[p] = px;
	}
	layoutReady = true;
}

void DrawOverlay(void *)
{
	VideoDriver * video = platform->getVideo();
	ImageRenderer * ir = video->getImageRenderer();
	const float W = (float)video->getScreenWidth();
	const float H = (float)video->getScreenHeight();

	ir->drawRectangle(0, 0, W, H, kBackground);
	if (!deckReady)
		return;

	if (!layoutReady)
		ComputeLayout(W, H);

	const int page = session.page();
	const size_t pageCount = deck.pages.size();
	if (page < 0 || (size_t)page >= pageCount)
		return;

	// Tab strip: equal slots, the current page highlighted
	const float tabH = H * touchdeck::kTabStripHeight;
	for (size_t i = 0; i < pageCount; i++)
	{
		float x = W * i / pageCount;
		float w = W / pageCount;
		ir->drawRectangle(x + 2, 2, w - 4, tabH - 4, (int)i == page ? kTabActive : kTabIdle);
		DrawLabel(deck.pages[i].tab, x, 0, w, tabH, tabPixels, kText);
	}

	// Decor first, so buttons are drawn over it
	const touchdeck::Page & current = deck.pages[page];
	for (size_t i = 0; i < current.decor.size(); i++)
	{
		const touchdeck::Decor & d = current.decor[i];
		float x = d.bounds.x * W;
		float y = d.bounds.y * H;
		float w = d.bounds.w * W;
		float h = d.bounds.h * H;
		if (d.type == touchdeck::DECOR_DIVIDER)
			ir->drawRectangle(x, y, w, h, kDivider);
		else
			DrawLabel(d.text, x, y, w, h, pagePixels[page], kText);
	}

	// Buttons on the current page
	for (size_t i = 0; i < current.buttons.size(); i++)
	{
		const touchdeck::Button & b = current.buttons[i];
		float x = b.bounds.x * W;
		float y = b.bounds.y * H;
		float w = b.bounds.w * W;
		float h = b.bounds.h * H;
		PixelColor color = ((int)i == touchedButton) ? kButtonDown : kButton;
		ir->drawRectangle(x + 3, y + 3, w - 6, h - 6, kButtonEdge);
		ir->drawRectangle(x + 5, y + 5, w - 10, h - 10, color);
		DrawLabel(b.label.empty() ? b.id : b.label, x, y, w, h, pagePixels[page], kText);
	}
}

}  // namespace

// ---------------------------------------------------------------------------
// Keyboard: physical keys first, then TouchDeck key events

class TouchDeckKeyboardMux : public KeyboardDriver
{
	public:
		TouchDeckKeyboardMux(KeyboardDriver * p) : physical(p) {}

		void init() override { physical->init(); }
		void shutdown() override { physical->shutdown(); }
		bool isConnected() const override { return physical->isConnected(); }
		void refresh() override { physical->refresh(); }

		bool poll(KeyEvent & out) override
		{
			if (physical->poll(out))
				return true;
			if (pendingKeys.empty())
				return false;
			out = pendingKeys.front();
			pendingKeys.erase(pendingKeys.begin());
			return true;
		}

	private:
		KeyboardDriver * physical;
};

KeyboardDriver * TouchDeck_WrapKeyboard(KeyboardDriver * physical)
{
	static TouchDeckKeyboardMux mux(physical);
	return &mux;
}

// ---------------------------------------------------------------------------

// Whether the deck runs this frame: a deck is loaded, the OSK is closed and the game is running.
// Menus and paused states keep the GamePad, so TouchDeck steps aside there.
static bool DeckRunning()
{
	// a new game or a new DOSBox run gets its own deck
	if (!loadTried || loadedRun != RunNumber() || loadedConf != GetGameConf())
		Load();

	return deckReady && !OSK_IsActive() && !HomeMenu_IsOpen() && platform->getStatus() == Status::Running;
}

bool TouchDeck_Active()
{
	return DeckRunning();
}

bool TouchDeck_Poll(bool touching, float canvasX, float canvasY)
{
	if (!DeckRunning())
	{
		TouchDeck_Stop();
		return false;
	}

	// touch arrives in screen pixels, the same space the overlay is drawn in
	VideoDriver * video = platform->getVideo();
	const float W = (float)video->getScreenWidth();
	const float H = (float)video->getScreenHeight();
	float u = W > 0 ? canvasX / W : 0;
	float v = H > 0 ? canvasY / H : 0;
	session.Update(touching, u, v, NowMs(), outputs);
	Emit(outputs);

	int hit = -1;
	if (touching && v >= touchdeck::kTabStripHeight && session.page() >= 0 && (size_t)session.page() < deck.pages.size())
		hit = touchdeck::HitButton(deck.pages[session.page()], u, v);
	touchedButton = hit;

	EmulatorVideoDriver * emu = platform->getVideo()->getEmulatorVideo();
	if (emu && !overlayOn)
		overlayOn = emu->setGamePadOverlay(DrawOverlay, NULL);
	if (emu && overlayOn)
		emu->refreshGamePadOverlay();

	return true;
}

void TouchDeck_Stop()
{
	if (!deckReady)
		return;

	session.Reset(outputs);
	Emit(outputs);
	touchedButton = -1;

	// The OSK owns the single GamePad overlay slot while open: give it up here, so the
	// next poll after the OSK closes registers TouchDeck's overlay again
	EmulatorVideoDriver * emu = platform->getVideo()->getEmulatorVideo();
	if (OSK_IsActive())
	{
		overlayOn = false;
		return;
	}
	if (overlayOn && emu)
	{
		emu->setGamePadOverlay(NULL, NULL);
		overlayOn = false;
	}
}
