#include "TouchDeckModel.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace touchdeck {

Action::Action()
	: type(ACTION_KEY), joyButton(0), activation(ACTIVATION_TAP),
	  repeatDelayMs(400), repeatIntervalMs(120)
{
}

Deck::Deck()
	: enabled(true), inputMode("touchdeck")
{
}

PadOverride::PadOverride()
	: type(PAD_TARGET_NONE), joyButton(0)
{
}

Decor::Decor()
	: type(DECOR_DIVIDER)
{
	bounds.x = bounds.y = bounds.w = bounds.h = 0;
}

/****************************************************************************
 * A small JSON reader. Enough for the profile format: objects, arrays,
 * strings (with escapes), numbers, true/false/null. Depth-limited.
 ***************************************************************************/
namespace {

static const int kMaxDepth = 16;

struct JValue {
	enum Type { NUL, BOOL, NUMBER, STRING, ARRAY, OBJECT };
	Type type;
	bool b;
	double num;
	std::string str;
	std::vector<JValue> items;      // ARRAY elements, or OBJECT values
	std::vector<std::string> keys;  // OBJECT keys, parallel to items

	JValue() : type(NUL), b(false), num(0) {}
};

class JsonReader {
public:
	explicit JsonReader(const std::string & text) : s(text), p(0) {}

	bool Read(JValue & out, std::string & error)
	{
		if (!Value(out, 0)) {
			error = err;
			return false;
		}
		Skip();
		if (p != s.size()) {
			error = Msg("unexpected text after the profile");
			return false;
		}
		return true;
	}

private:
	const std::string & s;
	size_t p;
	std::string err;

	std::string Msg(const char * what) const
	{
		char buf[96];
		std::sprintf(buf, "%s (at byte %lu)", what, (unsigned long)p);
		return buf;
	}

	bool Fail(const char * what)
	{
		if (err.empty())
			err = Msg(what);
		return false;
	}

	void Skip()
	{
		while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n'))
			p++;
	}

	bool Literal(const char * word)
	{
		size_t n = std::strlen(word);
		if (s.compare(p, n, word) != 0)
			return false;
		p += n;
		return true;
	}

	bool Value(JValue & v, int depth)
	{
		if (depth > kMaxDepth)
			return Fail("nested too deeply");
		Skip();
		if (p >= s.size())
			return Fail("unexpected end of profile");

		const char c = s[p];
		if (c == '{')
			return Object(v, depth);
		if (c == '[')
			return Array(v, depth);
		if (c == '"') {
			v.type = JValue::STRING;
			return String(v.str);
		}
		if (c == '-' || (c >= '0' && c <= '9'))
			return Number(v);
		if (Literal("true")) {
			v.type = JValue::BOOL;
			v.b = true;
			return true;
		}
		if (Literal("false")) {
			v.type = JValue::BOOL;
			v.b = false;
			return true;
		}
		if (Literal("null")) {
			v.type = JValue::NUL;
			return true;
		}
		return Fail("unexpected character");
	}

	bool Object(JValue & v, int depth)
	{
		v.type = JValue::OBJECT;
		p++;  // {
		Skip();
		if (p < s.size() && s[p] == '}') {
			p++;
			return true;
		}
		for (;;) {
			Skip();
			if (p >= s.size() || s[p] != '"')
				return Fail("expected a field name");
			std::string key;
			if (!String(key))
				return false;
			Skip();
			if (p >= s.size() || s[p] != ':')
				return Fail("expected ':' after a field name");
			p++;
			JValue child;
			if (!Value(child, depth + 1))
				return false;
			v.keys.push_back(key);
			v.items.push_back(child);
			Skip();
			if (p < s.size() && s[p] == ',') {
				p++;
				continue;
			}
			if (p < s.size() && s[p] == '}') {
				p++;
				return true;
			}
			return Fail("expected ',' or '}'");
		}
	}

	bool Array(JValue & v, int depth)
	{
		v.type = JValue::ARRAY;
		p++;  // [
		Skip();
		if (p < s.size() && s[p] == ']') {
			p++;
			return true;
		}
		for (;;) {
			JValue child;
			if (!Value(child, depth + 1))
				return false;
			v.items.push_back(child);
			Skip();
			if (p < s.size() && s[p] == ',') {
				p++;
				continue;
			}
			if (p < s.size() && s[p] == ']') {
				p++;
				return true;
			}
			return Fail("expected ',' or ']'");
		}
	}

	static void AppendUtf8(std::string & out, unsigned long cp)
	{
		if (cp < 0x80) {
			out += (char)cp;
		}
		else if (cp < 0x800) {
			out += (char)(0xC0 | (cp >> 6));
			out += (char)(0x80 | (cp & 0x3F));
		}
		else {
			out += (char)(0xE0 | (cp >> 12));
			out += (char)(0x80 | ((cp >> 6) & 0x3F));
			out += (char)(0x80 | (cp & 0x3F));
		}
	}

	bool Hex4(unsigned long & cp)
	{
		if (p + 4 > s.size())
			return Fail("truncated \\u escape");
		cp = 0;
		for (int i = 0; i < 4; i++) {
			const char c = s[p + i];
			int d;
			if (c >= '0' && c <= '9') d = c - '0';
			else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
			else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
			else return Fail("bad \\u escape");
			cp = cp * 16 + d;
		}
		p += 4;
		return true;
	}

	bool String(std::string & out)
	{
		p++;  // opening quote
		out.clear();
		while (p < s.size()) {
			const unsigned char c = (unsigned char)s[p];
			if (c == '"') {
				p++;
				return true;
			}
			if (c < 0x20)
				return Fail("control character in a string");
			if (c != '\\') {
				out += (char)c;
				p++;
				continue;
			}
			p++;
			if (p >= s.size())
				break;
			const char e = s[p++];
			switch (e) {
			case '"': out += '"'; break;
			case '\\': out += '\\'; break;
			case '/': out += '/'; break;
			case 'b': out += '\b'; break;
			case 'f': out += '\f'; break;
			case 'n': out += '\n'; break;
			case 'r': out += '\r'; break;
			case 't': out += '\t'; break;
			case 'u': {
				unsigned long cp;
				if (!Hex4(cp))
					return false;
				AppendUtf8(out, cp);
				break;
			}
			default:
				return Fail("bad escape in a string");
			}
		}
		return Fail("unterminated string");
	}

	bool Number(JValue & v)
	{
		// Scan the token ourselves: strtod would also take hex and inf/nan
		const size_t start = p;
		if (s[p] == '-')
			p++;
		while (p < s.size() && ((s[p] >= '0' && s[p] <= '9') || s[p] == '.' ||
			s[p] == 'e' || s[p] == 'E' || s[p] == '+' || s[p] == '-'))
			p++;
		const std::string token = s.substr(start, p - start);
		char * end = NULL;
		const double d = std::strtod(token.c_str(), &end);
		if (token.empty() || end == token.c_str() || *end != '\0')
			return Fail("bad number");
		v.type = JValue::NUMBER;
		v.num = d;
		return true;
	}
};

/****************************************************************************
 * Field access and validation
 ***************************************************************************/

typedef std::string Err;

static const JValue * Field(const JValue & obj, const char * key)
{
	if (obj.type != JValue::OBJECT)
		return NULL;
	for (size_t i = 0; i < obj.keys.size(); i++)
		if (obj.keys[i] == key)
			return &obj.items[i];
	return NULL;
}

static bool Fail(Err & error, const std::string & where, const std::string & what)
{
	error = where.empty() ? what : where + ": " + what;
	return false;
}

// A string field: required or optional. An absent optional field keeps its default.
static bool StringField(const JValue & obj, const char * key, const std::string & where,
	bool required, std::string & out, Err & error)
{
	const JValue * v = Field(obj, key);
	if (!v) {
		if (required)
			return Fail(error, where, std::string("missing \"") + key + "\"");
		return true;
	}
	if (v->type != JValue::STRING)
		return Fail(error, where, std::string("\"") + key + "\" must be a string");
	out = v->str;
	return true;
}

static bool IsIdChar(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
		c == '-' || c == '_';
}

static bool ValidId(const std::string & id)
{
	if (id.empty() || id.size() > 64)
		return false;
	for (size_t i = 0; i < id.size(); i++)
		if (!IsIdChar(id[i]))
			return false;
	return true;
}

static bool IdField(const JValue & obj, const std::string & where, Err & error, std::string & id)
{
	if (!StringField(obj, "id", where, true, id, error))
		return false;
	if (!ValidId(id))
		return Fail(error, where, "\"id\" must be 1-64 letters, digits, '-' or '_'");
	return true;
}

// An integer field within [lo, hi], with a default when absent
static bool IntField(const JValue & obj, const char * key, const std::string & where,
	int lo, int hi, int def, int & out, Err & error)
{
	out = def;
	const JValue * v = Field(obj, key);
	if (!v)
		return true;
	if (v->type != JValue::NUMBER || v->num != std::floor(v->num))
		return Fail(error, where, std::string("\"") + key + "\" must be a whole number");
	if (v->num < lo || v->num > hi) {
		char buf[160];
		std::sprintf(buf, "\"%s\" must be between %d and %d", key, lo, hi);
		return Fail(error, where, buf);
	}
	out = (int)v->num;
	return true;
}

static bool Bounded(const JValue * v, float & out)
{
	if (!v || v->type != JValue::NUMBER || std::isnan(v->num) || std::isinf(v->num))
		return false;
	out = (float)v->num;
	return true;
}

static const float kEdge = 1e-4f;

static bool ParseBounds(const JValue & obj, const std::string & where, Err & error, Bounds & b)
{
	const JValue * bv = Field(obj, "bounds");
	if (!bv)
		return Fail(error, where, "missing \"bounds\"");
	if (bv->type != JValue::OBJECT)
		return Fail(error, where, "\"bounds\" must be an object");
	if (!Bounded(Field(*bv, "x"), b.x) || !Bounded(Field(*bv, "y"), b.y) ||
		!Bounded(Field(*bv, "w"), b.w) || !Bounded(Field(*bv, "h"), b.h))
		return Fail(error, where, "\"bounds\" needs numeric x, y, w and h");
	if (b.w <= 0 || b.h <= 0)
		return Fail(error, where, "bounds width and height must be above 0");
	if (b.x < 0 || b.y < kTabStripHeight - kEdge)
		return Fail(error, where, "bounds must start at x >= 0 and below the tab strip");
	if (b.x + b.w > 1 + kEdge || b.y + b.h > 1 + kEdge)
		return Fail(error, where, "bounds must stay within the panel (0 to 1)");
	return true;
}

static bool ParseAction(const JValue & obj, const std::string & where, Err & error, Action & a)
{
	const JValue * av = Field(obj, "action");
	if (!av)
		return Fail(error, where, "missing \"action\"");
	if (av->type != JValue::OBJECT)
		return Fail(error, where, "\"action\" must be an object");

	std::string type;
	if (!StringField(*av, "type", where, true, type, error))
		return false;

	if (type == "key") {
		a.type = ACTION_KEY;
		std::string key;
		if (!StringField(*av, "key", where, true, key, error))
			return false;
		// a single letter is written in either case
		if (key.size() == 1 && ((key[0] >= 'a' && key[0] <= 'z')))
			key[0] = (char)(key[0] - 'a' + 'A');
		if (!IsKnownKey(key))
			return Fail(error, where, "unknown key \"" + key + "\"");
		a.key = key;

		const JValue * mv = Field(*av, "modifiers");
		if (mv) {
			if (mv->type != JValue::ARRAY)
				return Fail(error, where, "\"modifiers\" must be an array");
			for (size_t i = 0; i < mv->items.size(); i++) {
				const JValue & m = mv->items[i];
				if (m.type != JValue::STRING || (m.str != "Shift" && m.str != "Ctrl" && m.str != "Alt"))
					return Fail(error, where, "modifiers must be \"Shift\", \"Ctrl\" or \"Alt\"");
				a.modifiers.push_back(m.str);
			}
		}
	}
	else if (type == "joy_button") {
		a.type = ACTION_JOY_BUTTON;
		if (!IntField(*av, "button", where, 1, 8, 0, a.joyButton, error))
			return false;
		if (a.joyButton == 0)
			return Fail(error, where, "joy_button needs \"button\" from 1 to 8");
	}
	else {
		return Fail(error, where, "action type must be \"key\" or \"joy_button\"");
	}

	std::string activation = "tap";
	if (!StringField(*av, "activation", where, false, activation, error))
		return false;
	if (activation == "tap") a.activation = ACTIVATION_TAP;
	else if (activation == "hold") a.activation = ACTIVATION_HOLD;
	else if (activation == "repeat") a.activation = ACTIVATION_REPEAT;
	else return Fail(error, where, "activation must be \"tap\", \"hold\" or \"repeat\"");

	if (!IntField(*av, "repeat_delay_ms", where, 0, 5000, 400, a.repeatDelayMs, error))
		return false;
	if (!IntField(*av, "repeat_interval_ms", where, 20, 5000, 120, a.repeatIntervalMs, error))
		return false;
	return true;
}

static bool ParseButton(const JValue & obj, const std::string & pageWhere, size_t index,
	Button & btn, Err & error)
{
	char where[64];
	std::sprintf(where, "%s buttons[%lu]", pageWhere.c_str(), (unsigned long)index);
	const std::string w(where);

	if (!IdField(obj, w, error, btn.id))
		return false;
	btn.label = btn.id;
	if (!StringField(obj, "label", w, false, btn.label, error))
		return false;
	if (!ParseBounds(obj, w, error, btn.bounds))
		return false;
	btn.preset = "key";
	const JValue * style = Field(obj, "style");
	if (style && style->type == JValue::OBJECT) {
		if (!StringField(*style, "preset", w, false, btn.preset, error))
			return false;
	}
	return ParseAction(obj, w, error, btn.action);
}

// Decor takes the same bounds rules as buttons. Decor may sit under buttons, so no overlap check.
static bool ParseDecor(const JValue & obj, const std::string & pageWhere, size_t index,
	Decor & decor, Err & error)
{
	char where[64];
	std::sprintf(where, "%s decor[%lu]", pageWhere.c_str(), (unsigned long)index);
	const std::string w(where);

	std::string type;
	if (!StringField(obj, "type", w, true, type, error))
		return false;
	if (type == "divider") decor.type = DECOR_DIVIDER;
	else if (type == "label") decor.type = DECOR_LABEL;
	else return Fail(error, w, "decor type must be \"divider\" or \"label\"");

	decor.text.clear();
	if (!StringField(obj, "text", w, decor.type == DECOR_LABEL, decor.text, error))
		return false;
	if (decor.text.size() > kMaxDecorText)
		return Fail(error, w, "decor text is longer than 80 characters");

	return ParseBounds(obj, w, error, decor.bounds);
}

static bool Overlaps(const Bounds & a, const Bounds & b)
{
	return a.x < b.x + b.w - kEdge && b.x < a.x + a.w - kEdge &&
		a.y < b.y + b.h - kEdge && b.y < a.y + a.h - kEdge;
}

static bool ParsePage(const JValue & obj, size_t index, Page & page, Err & error)
{
	char where[48];
	std::sprintf(where, "pages[%lu]", (unsigned long)index);
	const std::string w(where);

	if (!IdField(obj, w, error, page.id))
		return false;
	if (!StringField(obj, "tab", w, true, page.tab, error))
		return false;
	if (page.tab.empty())
		return Fail(error, w, "\"tab\" must not be empty");

	const JValue * bv = Field(obj, "buttons");
	if (!bv)
		return Fail(error, w, "missing \"buttons\"");
	if (bv->type != JValue::ARRAY)
		return Fail(error, w, "\"buttons\" must be an array");
	if (bv->items.size() > kMaxButtons)
		return Fail(error, w, "too many buttons (limit is 64)");

	for (size_t i = 0; i < bv->items.size(); i++) {
		Button btn;
		if (bv->items[i].type != JValue::OBJECT) {
			char msg[64];
			std::sprintf(msg, "buttons[%lu] must be an object", (unsigned long)i);
			return Fail(error, w, msg);
		}
		if (!ParseButton(bv->items[i], w, i, btn, error))
			return false;
		for (size_t j = 0; j < page.buttons.size(); j++) {
			if (page.buttons[j].id == btn.id)
				return Fail(error, w, "duplicate button id \"" + btn.id + "\"");
			if (Overlaps(page.buttons[j].bounds, btn.bounds))
				return Fail(error, w, "button \"" + btn.id + "\" overlaps \"" + page.buttons[j].id + "\"");
		}
		page.buttons.push_back(btn);
	}

	const JValue * dv = Field(obj, "decor");
	if (dv) {
		if (dv->type != JValue::ARRAY)
			return Fail(error, w, "\"decor\" must be an array");
		if (dv->items.size() > kMaxDecor)
			return Fail(error, w, "too many decor items (limit is 32)");
		for (size_t i = 0; i < dv->items.size(); i++) {
			Decor decor;
			if (dv->items[i].type != JValue::OBJECT) {
				char msg[64];
				std::sprintf(msg, "decor[%lu] must be an object", (unsigned long)i);
				return Fail(error, w, msg);
			}
			if (!ParseDecor(dv->items[i], w, i, decor, error))
				return false;
			page.decor.push_back(decor);
		}
	}
	return true;
}

// The GamePad controls a deck may change. L and R always switch pages, and Home and TV belong to the console.
static bool IsPadControl(const std::string & name)
{
	static const char * const names[] = { "a", "b", "x", "y", "zl", "zr", "plus", "minus",
		"thumb_l", "thumb_r", "up", "down", "left", "right" };
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		if (name == names[i])
			return true;
	return false;
}

static bool ParsePadTarget(const JValue & obj, const std::string & where, PadOverride & o, Err & error)
{
	if (obj.type != JValue::OBJECT)
		return Fail(error, where, "target must be an object");
	std::string type;
	if (!StringField(obj, "type", where, true, type, error))
		return false;
	if (type == "key") {
		o.type = PAD_TARGET_KEY;
		if (!StringField(obj, "key", where, true, o.key, error))
			return false;
		if (o.key.size() == 1 && o.key[0] >= 'a' && o.key[0] <= 'z')
			o.key[0] = (char)(o.key[0] - 'a' + 'A');
		if (!IsKnownKey(o.key))
			return Fail(error, where, "unknown key \"" + o.key + "\"");
	}
	else if (type == "joy_button") {
		o.type = PAD_TARGET_JOY_BUTTON;
		if (!IntField(obj, "button", where, 1, 4, 0, o.joyButton, error))
			return false;
		if (o.joyButton == 0)
			return Fail(error, where, "joy_button needs \"button\" from 1 to 4");
	}
	else if (type == "mouse") {
		o.type = PAD_TARGET_MOUSE;
		if (!StringField(obj, "button", where, true, o.mouse, error))
			return false;
		if (o.mouse != "left" && o.mouse != "right" && o.mouse != "middle")
			return Fail(error, where, "mouse button must be \"left\", \"right\" or \"middle\"");
	}
	else if (type == "none") {
		o.type = PAD_TARGET_NONE;
	}
	else {
		return Fail(error, where, "target type must be \"key\", \"joy_button\", \"mouse\" or \"none\"");
	}
	return true;
}

// "gamepad": { "a": { "type": "key", "key": "Enter" }, ... }
static bool ParseGamepad(const JValue & obj, std::vector<PadOverride> & out, Err & error)
{
	if (obj.type != JValue::OBJECT)
		return Fail(error, "", "\"gamepad\" must be an object");
	for (size_t i = 0; i < obj.keys.size(); i++) {
		const std::string & control = obj.keys[i];
		const std::string where = "gamepad." + control;
		if (control == "l" || control == "r" || control == "home" || control == "tv")
			return Fail(error, where, "this control is reserved and cannot be changed");
		if (!IsPadControl(control))
			return Fail(error, where, "unknown GamePad control");
		PadOverride o;
		o.control = control;
		if (!ParsePadTarget(obj.items[i], where, o, error))
			return false;
		out.push_back(o);
	}
	return true;
}

}  // namespace

bool IsKnownKey(const std::string & name)
{
	if (name.size() == 1) {
		const char c = name[0];
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
			return true;
		return std::strchr("+-=[]\\;',./`", c) != NULL && c != '\0';
	}
	static const char * const named[] = {
		"Enter", "Esc", "Space", "Tab", "Backspace", "Up", "Down", "Left", "Right",
		"Home", "End", "PageUp", "PageDown", "Insert", "Delete",
		"Shift", "Ctrl", "Alt",
		"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
		"KP /", "KP *", "KP -", "KP +", "KP Enter", "KP .", "KP 0", "KP 1", "KP 2", "KP 3", "KP 4",
		"KP 5", "KP 6", "KP 7", "KP 8", "KP 9",
	};
	for (size_t i = 0; i < sizeof(named) / sizeof(named[0]); i++)
		if (name == named[i])
			return true;
	return false;
}

int FindPage(const Deck & deck, const std::string & id)
{
	for (size_t i = 0; i < deck.pages.size(); i++)
		if (deck.pages[i].id == id)
			return (int)i;
	return -1;
}

bool Inside(const Bounds & b, float u, float v)
{
	return u >= b.x && u < b.x + b.w && v >= b.y && v < b.y + b.h;
}

int HitButton(const Page & page, float u, float v)
{
	for (size_t i = 0; i < page.buttons.size(); i++)
		if (Inside(page.buttons[i].bounds, u, v))
			return (int)i;
	return -1;
}

int HitTab(size_t pageCount, float u, float v)
{
	if (pageCount == 0 || v < 0 || v >= kTabStripHeight || u < 0 || u >= 1)
		return -1;
	int index = (int)(u * pageCount);
	if (index >= (int)pageCount)
		index = (int)pageCount - 1;
	return index;
}

bool ParseDeck(const std::string & json, Deck & out, std::string & error)
{
	JValue root;
	JsonReader reader(json);
	if (!reader.Read(root, error))
		return false;
	if (root.type != JValue::OBJECT)
		return Fail(error, "", "the profile must be a JSON object");

	const JValue * sv = Field(root, "schema_version");
	if (!sv)
		return Fail(error, "", "missing \"schema_version\"");
	if (sv->type != JValue::NUMBER || sv->num != std::floor(sv->num) || sv->num < 1) {
		return Fail(error, "", "\"schema_version\" must be a whole number of 1 or more");
	}
	if (sv->num > kSchemaVersion) {
		char msg[128];
		std::sprintf(msg, "schema_version %d is newer than this build supports (%d)",
			(int)sv->num, kSchemaVersion);
		return Fail(error, "", msg);
	}
	if (sv->num != kSchemaVersion)
		return Fail(error, "", "unsupported schema_version");

	Deck deck;
	if (!IdField(root, "", error, deck.id))
		return false;
	deck.name = deck.id;
	if (!StringField(root, "name", "", false, deck.name, error))
		return false;

	const JValue * en = Field(root, "enabled");
	if (en) {
		if (en->type != JValue::BOOL)
			return Fail(error, "", "\"enabled\" must be true or false");
		deck.enabled = en->b;
	}

	if (!StringField(root, "input_mode", "", false, deck.inputMode, error))
		return false;
	if (deck.inputMode != "touchdeck" && deck.inputMode != "trackpad")
		return Fail(error, "", "\"input_mode\" must be \"touchdeck\" or \"trackpad\"");

	std::string initial;
	if (!StringField(root, "initial_page", "", false, initial, error))
		return false;

	const JValue * pv = Field(root, "pages");
	if (!pv)
		return Fail(error, "", "missing \"pages\"");
	if (pv->type != JValue::ARRAY)
		return Fail(error, "", "\"pages\" must be an array");
	if (pv->items.empty() || pv->items.size() > kMaxPages)
		return Fail(error, "", "a Deck needs 1 to 8 pages");

	for (size_t i = 0; i < pv->items.size(); i++) {
		if (pv->items[i].type != JValue::OBJECT) {
			char msg[64];
			std::sprintf(msg, "pages[%lu] must be an object", (unsigned long)i);
			return Fail(error, "", msg);
		}
		Page page;
		if (!ParsePage(pv->items[i], i, page, error))
			return false;
		if (FindPage(deck, page.id) >= 0)
			return Fail(error, "", "duplicate page id \"" + page.id + "\"");
		deck.pages.push_back(page);
	}

	const JValue * gv = Field(root, "gamepad");
	if (gv && !ParseGamepad(*gv, deck.gamepad, error))
		return false;

	if (initial.empty()) {
		deck.initialPage = deck.pages[0].id;
	}
	else {
		if (FindPage(deck, initial) < 0)
			return Fail(error, "", "initial_page \"" + initial + "\" is not a page");
		deck.initialPage = initial;
	}

	out = deck;
	error.clear();
	return true;
}

}  // namespace touchdeck
