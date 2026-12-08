using System;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.Json;

namespace TouchDeckDesigner
{
    // Reads and writes the same .touchdeck.json the DOSBox Wii runtime loads.
    public static class DeckFile
    {
        public static Deck Load(string path)
        {
            byte[] bytes = File.ReadAllBytes(path);
            JsonDocument doc;
            try { doc = JsonDocument.Parse(bytes); }
            catch (JsonException e) { throw new InvalidDataException("Not valid JSON: " + e.Message); }

            using (doc)
            {
                JsonElement root = doc.RootElement;
                if (root.ValueKind != JsonValueKind.Object) throw new InvalidDataException("The top level must be an object.");

                int version = IntOr(root, "schema_version", -1);
                if (version < 0) throw new InvalidDataException("Missing \"schema_version\".");
                if (version > Rules.SchemaVersion)
                    throw new InvalidDataException("This file uses schema version " + version + ". This designer supports version " + Rules.SchemaVersion + " only.");
                if (version != Rules.SchemaVersion) throw new InvalidDataException("Unsupported schema version " + version + ".");

                var deck = new Deck();
                deck.Id = StrOr(root, "id", "");
                deck.Name = StrOr(root, "name", "");
                deck.Enabled = BoolOr(root, "enabled", true);
                deck.InputMode = StrOr(root, "input_mode", "touchdeck");
                deck.InitialPage = StrOr(root, "initial_page", "");

                JsonElement pages;
                if (!root.TryGetProperty("pages", out pages) || pages.ValueKind != JsonValueKind.Array)
                    throw new InvalidDataException("\"pages\" must be an array.");
                foreach (JsonElement pe in pages.EnumerateArray())
                {
                    var page = new Page();
                    page.Id = StrOr(pe, "id", "");
                    page.Tab = StrOr(pe, "tab", "");
                    JsonElement buttons;
                    if (pe.TryGetProperty("buttons", out buttons) && buttons.ValueKind == JsonValueKind.Array)
                        foreach (JsonElement be in buttons.EnumerateArray())
                            page.Buttons.Add(ReadButton(be));
                    JsonElement decor;
                    if (pe.TryGetProperty("decor", out decor) && decor.ValueKind == JsonValueKind.Array)
                        foreach (JsonElement de in decor.EnumerateArray())
                            page.Decor.Add(ReadDecor(de));
                    deck.Pages.Add(page);
                }

                JsonElement gp;
                if (root.TryGetProperty("gamepad", out gp) && gp.ValueKind == JsonValueKind.Object)
                    foreach (JsonProperty prop in gp.EnumerateObject())
                        deck.Gamepad.Add(ReadPadTarget(prop.Name, prop.Value));

                if (deck.Id == "") deck.Id = "deck";
                string problem = Rules.Validate(deck);
                if (problem != null) throw new InvalidDataException(problem);
                return deck;
            }
        }

        static Decor ReadDecor(JsonElement de)
        {
            var d = new Decor();
            d.Type = StrOr(de, "type", "");
            d.Text = StrOr(de, "text", "");
            JsonElement bounds = de.GetProperty("bounds");
            d.X = FloatOr(bounds, "x"); d.Y = FloatOr(bounds, "y");
            d.W = FloatOr(bounds, "w"); d.H = FloatOr(bounds, "h");
            return d;
        }

        static PadButton ReadButton(JsonElement be)
        {
            var b = new PadButton();
            b.Id = StrOr(be, "id", "");
            b.Label = StrOr(be, "label", b.Id);
            JsonElement bounds = be.GetProperty("bounds");
            b.X = FloatOr(bounds, "x"); b.Y = FloatOr(bounds, "y");
            b.W = FloatOr(bounds, "w"); b.H = FloatOr(bounds, "h");

            JsonElement action = be.GetProperty("action");
            string type = StrOr(action, "type", "");
            if (type == "joy_button")
            {
                b.JoyButton = IntOr(action, "button", 0);
            }
            else
            {
                b.Key = StrOr(action, "key", "");
                JsonElement mods;
                if (action.TryGetProperty("modifiers", out mods) && mods.ValueKind == JsonValueKind.Array)
                    foreach (JsonElement m in mods.EnumerateArray()) b.Modifiers.Add(m.GetString());
            }
            b.Activation = StrOr(action, "activation", "tap");
            b.RepeatDelayMs = IntOr(action, "repeat_delay_ms", 400);
            b.RepeatIntervalMs = IntOr(action, "repeat_interval_ms", 120);
            return b;
        }

        static PadOverride ReadPadTarget(string control, JsonElement t)
        {
            var o = new PadOverride();
            o.Control = control;
            o.Type = StrOr(t, "type", "");
            if (o.Type == "key") o.Key = StrOr(t, "key", "");
            else if (o.Type == "mouse") o.Mouse = StrOr(t, "button", "left");
            else if (o.Type == "joy_button") o.JoyButton = IntOr(t, "button", 1);
            return o;
        }

        // Atomic save: write a temp file, check it re-reads cleanly, then swap it in and keep a .bak.
        public static void Save(Deck deck, string path)
        {
            string problem = Rules.Validate(deck);
            if (problem != null) throw new InvalidDataException(problem);

            string tmp = path + ".tmp";
            using (var stream = File.Create(tmp))
            using (var w = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true }))
            {
                Write(w, deck);
            }
            try { Load(tmp); }
            catch (Exception e)
            {
                File.Delete(tmp);
                throw new InvalidDataException("Save aborted, the file did not re-read: " + e.Message);
            }

            if (File.Exists(path)) File.Replace(tmp, path, path + ".bak");
            else File.Move(tmp, path);
        }

        static void Write(Utf8JsonWriter w, Deck d)
        {
            w.WriteStartObject();
            w.WriteNumber("schema_version", Rules.SchemaVersion);
            w.WriteString("id", d.Id);
            w.WriteString("name", d.Name);
            w.WriteBoolean("enabled", d.Enabled);
            w.WriteString("input_mode", d.InputMode);
            w.WriteString("initial_page", d.InitialPage);

            w.WriteStartArray("pages");
            foreach (Page p in d.Pages)
            {
                w.WriteStartObject();
                w.WriteString("id", p.Id);
                w.WriteString("tab", p.Tab);
                w.WriteStartArray("buttons");
                foreach (PadButton b in p.Buttons) WriteButton(w, b);
                w.WriteEndArray();
                if (p.Decor.Count > 0)
                {
                    w.WriteStartArray("decor");
                    foreach (Decor dc in p.Decor) WriteDecor(w, dc);
                    w.WriteEndArray();
                }
                w.WriteEndObject();
            }
            w.WriteEndArray();

            if (d.Gamepad.Count > 0)
            {
                w.WriteStartObject("gamepad");
                foreach (PadOverride o in d.Gamepad)
                {
                    w.WriteStartObject(o.Control);
                    w.WriteString("type", o.Type);
                    if (o.Type == "key") w.WriteString("key", o.Key);
                    else if (o.Type == "mouse") w.WriteString("button", o.Mouse);
                    else if (o.Type == "joy_button") w.WriteNumber("button", o.JoyButton);
                    w.WriteEndObject();
                }
                w.WriteEndObject();
            }
            w.WriteEndObject();
            w.Flush();
        }

        static void WriteDecor(Utf8JsonWriter w, Decor d)
        {
            w.WriteStartObject();
            w.WriteString("type", d.Type);
            if (d.IsLabel) w.WriteString("text", d.Text);
            w.WriteStartObject("bounds");
            w.WriteNumber("x", Math.Round(d.X, 4));
            w.WriteNumber("y", Math.Round(d.Y, 4));
            w.WriteNumber("w", Math.Round(d.W, 4));
            w.WriteNumber("h", Math.Round(d.H, 4));
            w.WriteEndObject();
            w.WriteEndObject();
        }

        static void WriteButton(Utf8JsonWriter w, PadButton b)
        {
            w.WriteStartObject();
            w.WriteString("id", b.Id);
            w.WriteString("label", b.Label);
            w.WriteStartObject("bounds");
            w.WriteNumber("x", Math.Round(b.X, 4));
            w.WriteNumber("y", Math.Round(b.Y, 4));
            w.WriteNumber("w", Math.Round(b.W, 4));
            w.WriteNumber("h", Math.Round(b.H, 4));
            w.WriteEndObject();

            w.WriteStartObject("action");
            if (b.IsJoy)
            {
                w.WriteString("type", "joy_button");
                w.WriteNumber("button", b.JoyButton);
            }
            else
            {
                w.WriteString("type", "key");
                w.WriteString("key", b.Key);
                if (b.Modifiers.Count > 0)
                {
                    w.WriteStartArray("modifiers");
                    foreach (string m in b.Modifiers) w.WriteStringValue(m);
                    w.WriteEndArray();
                }
            }
            w.WriteString("activation", b.Activation);
            if (b.Activation == "repeat")
            {
                w.WriteNumber("repeat_delay_ms", b.RepeatDelayMs);
                w.WriteNumber("repeat_interval_ms", b.RepeatIntervalMs);
            }
            w.WriteEndObject();
            w.WriteEndObject();
        }

        static string StrOr(JsonElement e, string name, string def)
        {
            JsonElement v;
            if (e.TryGetProperty(name, out v) && v.ValueKind == JsonValueKind.String) return v.GetString();
            return def;
        }

        static int IntOr(JsonElement e, string name, int def)
        {
            JsonElement v;
            if (e.TryGetProperty(name, out v) && v.ValueKind == JsonValueKind.Number)
            {
                int i;
                if (v.TryGetInt32(out i)) return i;
            }
            return def;
        }

        static float FloatOr(JsonElement e, string name)
        {
            JsonElement v;
            if (e.TryGetProperty(name, out v) && v.ValueKind == JsonValueKind.Number) return (float)v.GetDouble();
            throw new InvalidDataException("Button bounds need numeric x, y, w and h.");
        }

        static bool BoolOr(JsonElement e, string name, bool def)
        {
            JsonElement v;
            if (e.TryGetProperty(name, out v) && (v.ValueKind == JsonValueKind.True || v.ValueKind == JsonValueKind.False))
                return v.GetBoolean();
            return def;
        }
    }
}
