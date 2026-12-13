#include "UI.h"
#include "Presets.h"
#include "SkinTone.h"
#include "TextureMode.h"
#include "Assign.h"
#include "Palette.h"

#include "SKSEMenuFramework.h"

namespace FMST::UI
{
	namespace
	{
		using namespace ImGuiMCP;

		const ImVec4 kGrey{ 0.65f, 0.65f, 0.65f, 1.0f };
		const ImVec4 kWarn{ 1.0f, 0.75f, 0.3f, 1.0f };
		const ImVec4 kGreen{ 0.45f, 0.9f, 0.5f, 1.0f };

		bool g_live{ true };

		// presets (menu thread only)
		char g_presetName[64]{};
		std::vector<std::string> g_presets;
		int g_presetIndex{ -1 };
		bool g_presetsLoaded{ false };
		std::string g_presetMessage;

		void Tip(const char* a_text)
		{
			if (IsItemHovered()) {
				SetTooltip("%s", a_text);
			}
		}

		// label on its own line, so it is never cut off by a narrow menu
		bool Slider(const char* a_label, const char* a_id, float* a_value, float a_min, float a_max, const char* a_tip)
		{
			Text("%s", a_label);
			Tip(a_tip);
			SetNextItemWidth(-1.0f);
			bool changed = SliderFloat(a_id, a_value, a_min, a_max, "%.2f");
			Tip(a_tip);
			return changed;
		}

		bool ColorRow(const char* a_label, const char* a_id, float a_col[3], const char* a_tip)
		{
			Text("%s", a_label);
			Tip(a_tip);
			SetNextItemWidth(-80.0f);  // room for the White button
			bool changed = ColorEdit3(a_id, a_col);
			Tip(a_tip);
			SameLine();
			PushID(a_id);
			if (Button("White")) {
				a_col[0] = a_col[1] = a_col[2] = 1.0f;
				changed = true;
			}
			PopID();
			Tip("Back to no colour change.");
			return changed;
		}

		void RefreshPresets()
		{
			g_presets = Presets::List();
			g_presetsLoaded = true;
			if (g_presetIndex >= static_cast<int>(g_presets.size())) {
				g_presetIndex = -1;
			}
		}

		// returns true when a preset was loaded into a_v
		bool PresetSection(Values& a_v)
		{
			if (!g_presetsLoaded) {
				RefreshPresets();
			}
			bool loaded = false;

			Text("Name");
			SetNextItemWidth(-80.0f);
			InputText("##presetname", g_presetName, sizeof(g_presetName));
			SameLine();
			if (Button("Save")) {
				Presets::Save(g_presetName, a_v, g_presetMessage);
				RefreshPresets();
			}
			Tip("Saves these settings as a preset file. It works in every save and for every character.");

			Text("Saved presets");
			SetNextItemWidth(-1.0f);
			const char* preview = g_presetIndex >= 0 ? g_presets[g_presetIndex].c_str() : (g_presets.empty() ? "(none yet)" : "(pick one)");
			if (BeginCombo("##presetlist", preview)) {
				for (int i = 0; i < static_cast<int>(g_presets.size()); ++i) {
					if (Selectable(g_presets[i].c_str(), i == g_presetIndex)) {
						g_presetIndex = i;
						std::snprintf(g_presetName, sizeof(g_presetName), "%s", g_presets[i].c_str());
					}
				}
				EndCombo();
			}
			BeginDisabled(g_presetIndex < 0);
			if (Button("Load on this character")) {
				loaded = Presets::Load(g_presets[g_presetIndex], a_v, g_presetMessage);
			}
			SameLine();
			if (Button("Delete")) {
				Presets::Remove(g_presets[g_presetIndex], g_presetMessage);
				g_presetIndex = -1;
				RefreshPresets();
			}
			EndDisabled();
			SameLine();
			if (Button("Refresh")) {
				RefreshPresets();
			}
			// assignments: this character always gets a preset, in every save
			const auto target = GetTarget();
			BeginDisabled(g_presetIndex < 0);
			if (Button("Assign to this character")) {
				AssignPreset(g_presets[g_presetIndex], g_presetMessage);
			}
			EndDisabled();
			Tip("This character always gets this preset: in every save, after loading, cell changes and armor changes. "
				"Stored in SKSE\\Plugins\\FMPostRacemenu\\Assignments.json. An assigned preset wins over Keep.");
			if (auto assigned = AssignedPreset(target)) {
				TextColored(kGreen, "Assigned preset: %s", assigned->c_str());
				SameLine();
				if (SmallButton("Unassign")) {
					Unassign(target.key, g_presetMessage);
				}
				TextColored(kGrey, "Slider changes are temporary. Save them to the preset to keep them.");
			}

			if (!g_presetMessage.empty()) {
				TextColored(kGrey, "%s", g_presetMessage.c_str());
			}

			if (CollapsingHeader("All assignments")) {
				const auto list = Assign::List();
				if (list.empty()) {
					TextColored(kGrey, "None yet.");
				}
				for (auto& e : list) {
					PushID(e.key.c_str());
					if (SmallButton("Unassign")) {
						Unassign(e.key, g_presetMessage);
					}
					SameLine();
					if (e.id == 0) {
						TextColored(kGrey, "%s -> %s (plugin not loaded)", e.name.c_str(), e.preset.c_str());
					} else {
						Text("%s -> %s", e.name.c_str(), e.preset.c_str());
					}
					PopID();
				}
			}
			return loaded;
		}

		// palette (menu thread only)
		char g_newName[48]{ "My colour" };
		char g_newHex[16]{ "876A62" };
		float g_newColor[3]{ 0x87 / 255.0f, 0x6A / 255.0f, 0x62 / 255.0f };
		char g_renameBuf[48]{};
		std::string g_palMessage;

		// the colour controls of the skin or of the hair
		struct ColourRef
		{
			float* tone;
			float* color;
			bool* exact;
			float* target;
			bool texture;  // texture mode
			bool hair;
			const char* id;
		};

		ColourRef SkinRef(Values& a_v)
		{
			return { &a_v.tone, a_v.color, &a_v.exactColor, a_v.target, a_v.mode == kTextureMode, false, "skin" };
		}

		ColourRef HairRef(Values& a_v)
		{
			return { &a_v.hairTone, a_v.hairColor, &a_v.hairExact, a_v.hairTarget, a_v.mode == kTextureMode, true, "hair" };
		}

		void UseSwatch(const ColourRef& a_c, const Palette::Swatch& a_s)
		{
			*a_c.tone = a_s.tone;
			std::copy_n(a_s.color, 3, a_c.color);
			if (a_s.hasRgb) {
				std::copy_n(a_s.rgb, 3, a_c.target);
				// skin: exact only in texture mode (shader mode uses tone + colour); hair: both modes
				*a_c.exact = a_c.hair || a_c.texture;
			} else {
				*a_c.exact = false;
			}
		}

		// the current colour as a swatch
		Palette::Swatch CurrentSwatch(const ColourRef& a_c, const char* a_name)
		{
			if (*a_c.exact) {
				return Palette::FromRgb(a_name, a_c.target);
			}
			Palette::Swatch s;
			s.name = a_name;
			s.tone = *a_c.tone;
			std::copy_n(a_c.color, 3, s.color);
			return s;
		}

		bool SwatchButton(const char* a_id, const Palette::Swatch& a_s)
		{
			float rgb[3];
			Palette::Preview(a_s, rgb);
			const bool clicked = ColorButton(a_id, ImVec4(rgb[0], rgb[1], rgb[2], 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(30.0f, 30.0f));
			if (IsItemHovered()) {
				SetTooltip("%s", a_s.hasRgb ? std::format("{}  #{}", a_s.name, Palette::Hex(a_s.rgb)).c_str() : a_s.name.c_str());
			}
			return clicked;
		}

		// returns true when a swatch was picked
		bool PaletteSection(const ColourRef& a_v)
		{
			if (!CollapsingHeader(a_v.hair ? "Hair colour palette" : "Colour palette", a_v.hair ? 0 : ImGuiTreeNodeFlags_DefaultOpen)) {
				return false;
			}
			PushID(a_v.id);
			bool picked = false;

			TextColored(kGrey, "My palette  (click = use, right-click = rename / move / remove)");
			const auto mine = Palette::Mine();
			if (mine.empty()) {
				TextColored(kGrey, "Empty. Add colours below.");
			}
			for (std::size_t i = 0; i < mine.size(); ++i) {
				if (i % 8 != 0) {
					SameLine();
				}
				PushID(static_cast<int>(i));
				if (SwatchButton("##mine", mine[i])) {
					UseSwatch(a_v, mine[i]);
					picked = true;
				}
				if (BeginPopupContextItem("##minemenu")) {
					Text("%s", mine[i].name.c_str());
					if (mine[i].hasRgb) {
						SameLine();
						TextColored(kGrey, "#%s", Palette::Hex(mine[i].rgb).c_str());
					}
					SetNextItemWidth(200.0f);
					InputText("##rename", g_renameBuf, sizeof(g_renameBuf));
					SameLine();
					if (SmallButton("Rename") && g_renameBuf[0]) {
						Palette::Rename(i, g_renameBuf, g_palMessage);
						g_renameBuf[0] = 0;
						CloseCurrentPopup();
					}
					if (MenuItem("Move earlier", nullptr, false, i > 0)) {
						Palette::Move(i, -1, g_palMessage);
					}
					if (MenuItem("Move later", nullptr, false, i + 1 < mine.size())) {
						Palette::Move(i, +1, g_palMessage);
					}
					if (MenuItem("Set to the current skin colour")) {
						Palette::Replace(i, CurrentSwatch(a_v, mine[i].name.c_str()), g_palMessage);
					}
					if (MenuItem("Remove")) {
						Palette::Remove(i, g_palMessage);
					}
					EndPopup();
				}
				PopID();
			}

			// add a colour: picker (RGB / HSV / hex) or typed hex
			Spacing();
			Text("Add a colour");
			SetNextItemWidth(-1.0f);
			if (ColorEdit3("##newcolor", g_newColor, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_PickerHueBar)) {
				std::snprintf(g_newHex, sizeof(g_newHex), "%s", Palette::Hex(g_newColor).c_str());
			}
			Tip("Click the colour square for the full picker with RGB, HSV and Hex, like RaceMenu.");
			Text("Hex");
			SameLine();
			SetNextItemWidth(90.0f);
			if (InputText("##newhex", g_newHex, sizeof(g_newHex))) {
				Palette::ParseHex(g_newHex, g_newColor);
			}
			SameLine();
			Text("Name");
			SameLine();
			SetNextItemWidth(-1.0f);
			InputText("##newname", g_newName, sizeof(g_newName));
			if (Button("Add to palette")) {
				Palette::Add(Palette::FromRgb(g_newName[0] ? g_newName : "Colour", g_newColor), g_palMessage);
			}
			Tip("Adds this colour to your palette (Palette.json). It is there in every save, for every character.");
			SameLine();
			if (Button("Use now")) {
				UseSwatch(a_v, Palette::FromRgb("picked", g_newColor));
				picked = true;
			}
			Tip("Puts this colour on the character without adding it to the palette.");
			SameLine();
			if (Button(a_v.hair ? "Add current hair" : "Add current skin")) {
				Palette::Add(CurrentSwatch(a_v, g_newName[0] ? g_newName : "My colour"), g_palMessage);
			}
			Tip("Adds the character's current colour (exact colour, or tone + colour) to your palette.");
			if (!g_palMessage.empty()) {
				TextColored(kGrey, "%s", g_palMessage.c_str());
			}

			Spacing();
			TextColored(kGrey, a_v.hair ? "Natural hair colours (exact colour)" : "Recommended (sets skin tone + skin colour)");
			const auto& rec = a_v.hair ? Palette::RecommendedHair() : Palette::Recommended();
			for (std::size_t i = 0; i < rec.size(); ++i) {
				if (i % 8 != 0) {
					SameLine();
				}
				if (SwatchButton(std::format("##rec{}", i).c_str(), rec[i])) {
					UseSwatch(a_v, rec[i]);
					picked = true;
				}
			}
			PopID();
			return picked;
		}

		std::string g_lookMessage;

		void MyLookSection(const Target& a_target)
		{
			if (a_target.id != 0x14) {
				return;
			}
			SeparatorText("My look in every save");
			TextColored(kGrey, "Saves the player's current settings and puts them back in every save, also new games.");
			if (Button("For every character I play")) {
				SavePlayerLook(false, g_lookMessage);
			}
			Tip("Saved as preset \"My look\" and assigned to the player. Every save and every character uses it, "
				"unless that character has its own look.");
			SameLine();
			const auto name = PlayerName();
			BeginDisabled(name.empty());
			if (Button(name.empty() ? "Only this character" : std::format("Only {}", name).c_str())) {
				SavePlayerLook(true, g_lookMessage);
			}
			EndDisabled();
			Tip("Saved as preset \"My look - <name>\" for this character only (found by name). Wins over the look for every character.");
			for (auto& e : Assign::List()) {
				if (e.key != "player" && e.key != Assign::PlayerKey(name)) {
					continue;
				}
				PushID(e.key.c_str());
				TextColored(kGreen, "%s -> %s", e.name.c_str(), e.preset.c_str());
				SameLine();
				if (SmallButton("Stop")) {
					Unassign(e.key, g_lookMessage);
				}
				PopID();
			}
			if (!g_lookMessage.empty()) {
				TextColored(kGrey, "%s", g_lookMessage.c_str());
			}
			TextColored(kGrey, "After changing sliders, press the button again to store the new look.");
		}

		float g_radius{ 1000.0f };
		std::chrono::steady_clock::time_point g_nearbyAt{};

		// characters near you: click one to pick it
		void NearbyList()
		{
			const auto now = std::chrono::steady_clock::now();
			if (now - g_nearbyAt > std::chrono::milliseconds(1000)) {
				g_nearbyAt = now;
				RefreshNearby(g_radius);
			}
			Text("Nearby (radius)");
			Tip("Characters within this distance of you. 70 units is about 1 metre.");
			SetNextItemWidth(-1.0f);
			if (SliderFloat("##radius", &g_radius, 50.0f, 10000.0f, "%.0f units", ImGuiSliderFlags_Logarithmic)) {
				g_nearbyAt = {};
			}
			const auto target = GetTarget();
			const auto list = GetNearby();
			if (BeginListBox("##nearby", ImVec2(-1.0f, 160.0f))) {
				for (auto& a : list) {
					PushID(static_cast<int>(a.id));
					std::string label = a.distance > 0.0f ? std::format("{}  ({:.0f} m)", a.name, a.distance / 70.0f) : a.name;
					if (!a.state.empty()) {
						label += "  [" + a.state + "]";
					}
					if (Selectable(label.c_str(), a.id == target.id)) {
						PickId(a.id);
					}
					PopID();
				}
				EndListBox();
			}
		}

		void __stdcall Render()
		{
			TextWrapped("Change the skin and hair colours of the player or an NPC, after RaceMenu. Game files are never changed. "
						"With Keep on, the settings are stored in your save and come back after loading.");
			if (FMSkinToneLoaded()) {
				PushStyleColor(ImGuiCol_Text, kWarn);
				TextWrapped("FM-SkinTone is installed too. Both recolour the same skin: disable one of them.");
				PopStyleColor();
			}
			if (CollapsingHeader("Settings")) {
				bool takeOver = GetRaceMenuTakesOver();
				if (Checkbox("RaceMenu takes over the player", &takeOver)) {
					SetRaceMenuTakesOver(takeOver);
				}
				Tip("On: when RaceMenu (showracemenu) opens, the player gets the original colours back and the player's "
					"settings here are reset to default, so RaceMenu shows and saves its own colours. This mod then leaves "
					"the player alone in this save (also Keep and My look) until you apply something to the player here again.\n"
					"Off: the player is left alone only while RaceMenu is open; afterwards this mod's colours come back.\n"
					"Either way the mod never changes the player while RaceMenu is open.");
			}
			if (RaceMenuOpen()) {
				TextColored(kWarn, "RaceMenu is open: the player is left to RaceMenu.");
			}
			Spacing();

			if (Button("Player")) {
				PickPlayer();
			}
			SameLine();
			if (Button("Console selection")) {
				PickConsole();
			}
			Tip("Open the console (~), click an NPC, close the console, then press this.");

			NearbyList();

			bool autoRefresh = GetAutoRefresh();
			if (Checkbox("Auto refresh skins", &autoRefresh)) {
				SetAutoRefresh(autoRefresh);
			}
			Tip("Every 1.5 s, and right after clothes changes and OStim scene events, the mod checks the characters it "
				"changed (this session, Keep or an assigned preset) and puts their skin back when the game rebuilt it.");

			const auto target = GetTarget();
			if (target.id == 0) {
				TextColored(kGrey, "Nobody selected.");
				Separator();
				TextWrapped("%s", Status().c_str());
				return;
			}
			Text("Character: %s", target.name.c_str());

			auto v = GetValues(target.id);
			bool changed = false;

			SeparatorText("Mode");
			changed |= RadioButton("Texture (recommended)", &v.mode, kTextureMode);
			Tip("Makes a recoloured copy of the skin textures in memory while you play. Can go fully black, keeps makeup, "
				"exact colours and smooth / sharp. Takes a moment per change and uses more video memory.");
			SameLine();
			changed |= RadioButton("Shader (fast, experimental)", &v.mode, kShaderMode);
			Tip("Changes the skin shader values. Light and instant, but the darkest it gets is limited by the texture, "
				"and the face can turn too dark. Texture mode is better.");

			SeparatorText("Skin");
			if (v.mode == kTextureMode) {
				changed |= Checkbox("Exact colour", &v.exactColor);
				Tip("The mod measures the skin texture and makes its average colour exactly the colour you pick. "
					"Palette colours with a hex code switch this on. Skin tone and Skin colour are not used then.");
				if (v.exactColor) {
					Text("Skin colour (exact)");
					SetNextItemWidth(-1.0f);
					changed |= ColorEdit3("##target", v.target, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_PickerHueBar);
					Tip("The average colour the skin texture gets. Click the square for RGB, HSV and Hex.");
				}
			}
			BeginDisabled(v.mode == kTextureMode && v.exactColor);
			changed |= Slider("Skin tone", "##tone", &v.tone, 0.0f, 2.0f,
				v.mode == kTextureMode ? "Below 1 darker, above 1 lighter. 0 is fully black." :
										 "Below 1 darker, above 1 lighter. 0 is the darkest the skin texture allows.");
			changed |= ColorRow("Skin colour", "##color", v.color,
				"Multiplies the skin colour. White = unchanged. Try a dark warm or cool tint.");
			EndDisabled();
			if (PaletteSection(SkinRef(v))) {
				changed = true;
			}
			changed |= Slider("Opacity (how much the new colour shows)", "##opacity", &v.opacity, 0.0f, 1.0f,
				"1 = the full new skin colour. Lower it to let the original skin show through, 0 = original. "
				"Works on skin tone and colour (and contrast/saturation in texture mode), for body and face.");
			changed |= Checkbox("Include schlong / genitals (futa)", &v.genitals);
			Tip("Also recolour schlong / genital meshes (SOS, TNG, SPS ...), so they match the body. "
				"Found by mesh, node or texture names. Works best in Texture mode; in Shader mode only meshes with the skin shader change colour.");
			if (v.mode == kTextureMode) {
				changed |= Slider("Contrast", "##contrast", &v.contrast, 0.2f, 3.0f,
					"Above 1 makes the dark parts deeper while light parts stay. Below 1 makes the skin flatter.");
				changed |= Slider("Saturation", "##saturation", &v.saturation, 0.0f, 2.0f,
					"0 is grey skin, 1 is unchanged, above 1 is more colourful. Lower it if dark skin looks too red or brown.");

				SeparatorText("Texture detail");
				changed |= Slider("Smooth  <-  0  ->  Sharp", "##detail", &v.detail, -1.0f, 1.0f,
					"Below 0 blurs the skin texture: softer skin, fewer spots and pores. Above 0 sharpens it: more detail. "
					"Strong sharpening also shows texture compression blocks.");
				if (std::fabs(v.detail) > 0.001f) {
					changed |= Slider("Detail size", "##detailsize", &v.detailSize, 0.25f, 4.0f,
						"Which details smooth / sharp works on: 1 = pores and small spots, higher = bigger patches. "
						"It scales with the texture size, so 2K and 4K skins look the same.");
				}
				changed |= Checkbox("Shine follows smoothness", &v.glossFollows);
				Tip("Smoother skin gets a softer, bigger shine; sharper skin a smaller, crisper one. Gloss and Shine size still work on top.");
			}

			SeparatorText("Face");
			if (v.mode == kTextureMode) {
				changed |= Checkbox("Match face to body (auto)", &v.autoMatch);
				Tip("Measures the body and the face as the game draws them and evens out the face colour, "
					"so there is no visible line at the neck. Makeup stays.");
				changed |= Checkbox("Recolour makeup too (NPCs)", &v.recolorMakeup);
				Tip("Off: the face makeup (FaceGen tint: lipstick, eyeshadow, blush) keeps its own colours. "
					"On: its colours shift with the skin colour and saturation; its brightness stays. "
					"Only for NPCs: the player's makeup is made in game.");
				if (v.autoMatch) {
					changed |= Slider("Match strength", "##matchstrength", &v.matchStrength, 0.0f, 1.0f,
						"1 = full match. Lower it if the face loses too much of its own look.");
				}
			} else {
				changed |= Checkbox("Face follows body (experimental)", &v.faceFollows);
				Tip("The face uses the same colour maths as the body, so skin tone and colour change it too. "
					"FaceGen makeup and the baked face tint are not shown while this is on. Reset brings them back.");
			}
			changed |= Slider("Face tone (fine tune)", "##facetone", &v.faceTone, 0.0f, 2.0f,
				"Only the face. Use it when the face is still a bit lighter or darker than the neck.");
			changed |= ColorRow("Face colour (fine tune)", "##facecolor", v.faceColor,
				"Only the face. White = the same as the body.");

			SeparatorText("Light on the skin");
			changed |= Slider("Subsurface (warm glow through skin)", "##warmth", &v.warmth, 0.0f, 2.0f,
				"How much light glows through the skin (subsurface scattering). It makes very dark skin look brown: "
				"lower it for deep black skin. Shader effects like Advanced Skin add their own on top.");
			changed |= Slider("Rim light", "##rim", &v.rim, 0.0f, 2.0f,
				"The light edge around the body. Lower it for a deeper, darker look.");
			changed |= Slider("Gloss", "##gloss", &v.gloss, 0.0f, 3.0f,
				"Shine on the skin. Lower is more matte, higher is more oily.");
			changed |= ColorRow("Gloss colour", "##glosscolor", v.glossColor,
				"Colour of the shine. White = unchanged.");
			changed |= Slider("Shine size", "##shinesize", &v.shineSize, 0.25f, 3.0f,
				"Size of the shine spot (reflection of lights). Above 1 bigger and softer, below 1 smaller and sharper.");

			SeparatorText("Hair");
			changed |= Checkbox("Change hair", &v.hair);
			Tip("Hair, brows, beards and wigs that use the game's hair shader. Shader mode changes the hair colour; "
				"texture mode recolours the hair texture (strongest, like the skin).");
			if (v.hair) {
				changed |= Checkbox("Brows follow the hair", &v.browsFollow);
				Tip("Off: the brows keep their own colour.");
				SameLine();
				changed |= Checkbox("Beard follows the hair", &v.beardFollow);
				Tip("Off: beards and other facial hair keep their own colour.");
				changed |= Checkbox("Exact hair colour", &v.hairExact);
				Tip(v.mode == kTextureMode ?
						"The mod measures the hair texture and makes the hair as the game draws it exactly this colour (before light)." :
						"Shader mode: sets the hair colour close to this colour (the hair texture is not measured). Texture mode is exact.");
				if (v.hairExact) {
					Text("Hair colour (exact)");
					SetNextItemWidth(-1.0f);
					changed |= ColorEdit3("##hairtarget", v.hairTarget, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_PickerHueBar);
					Tip("Click the square for RGB, HSV and Hex.");
				}
				BeginDisabled(v.hairExact);
				changed |= Slider("Hair tone", "##hairtone", &v.hairTone, 0.0f, 2.0f, "Below 1 darker, above 1 lighter.");
				changed |= ColorRow("Hair colour", "##haircolor", v.hairColor, "Multiplies the hair colour. White = unchanged.");
				EndDisabled();
				if (PaletteSection(HairRef(v))) {
					changed = true;
				}
				changed |= Slider("Hair opacity", "##hairopacity", &v.hairOpacity, 0.0f, 1.0f,
					"1 = the full new hair colour, 0 = original.");
				if (v.mode == kTextureMode) {
					changed |= Slider("Hair contrast", "##haircontrast", &v.hairContrast, 0.2f, 3.0f,
						"Above 1 deepens the dark strands, below 1 makes the hair flatter.");
					changed |= Slider("Hair saturation", "##hairsaturation", &v.hairSaturation, 0.0f, 2.0f,
						"0 is grey hair, 1 is unchanged, above 1 is more colourful.");
					changed |= Slider("Hair: Smooth  <-  0  ->  Sharp", "##hairdetail", &v.hairDetail, -1.0f, 1.0f,
						"Below 0 softens the strands, above 0 makes them crisper.");
					if (std::fabs(v.hairDetail) > 0.001f) {
						changed |= Slider("Hair detail size", "##hairdetailsize", &v.hairDetailSize, 0.25f, 4.0f,
							"Which details smooth / sharp works on: 1 = fine strands, higher = bigger locks.");
					}
				}
				changed |= Slider("Hair gloss", "##hairgloss", &v.hairGloss, 0.0f, 3.0f, "Shine on the hair. Lower is more matte.");
				changed |= ColorRow("Hair gloss colour", "##hairglosscolor", v.hairGlossColor, "Colour of the shine. White = unchanged.");
				changed |= Slider("Hair shine size", "##hairshinesize", &v.hairShineSize, 0.25f, 3.0f,
					"Above 1 bigger and softer shine, below 1 smaller and sharper.");
			}

			MyLookSection(target);

			SeparatorText("Presets");
			if (PresetSection(v)) {
				changed = true;
			}

			if (changed) {
				SetValues(target.id, v);
				if (g_live) {
					Apply();
				}
			}

			Separator();
			if (Button("Apply all")) {
				Tex::ClearError();
				Apply(kAllParts);
			}
			Tip("Change body, face and hair.");
			SameLine();
			if (Button("Apply body")) {
				Tex::ClearError();
				Apply(kBody);
			}
			Tip("Change only the body (also hands and feet). Run it again if the body lost its colour.");
			SameLine();
			if (Button("Apply face")) {
				Tex::ClearError();
				Apply(kFace);
			}
			Tip("Change only the head. Run it again if the face did not follow.");
			SameLine();
			if (Button("Apply hair")) {
				Tex::ClearError();
				Apply(kHair);
			}
			Tip("Change only the hair (and brows / beard when they follow).");
			SameLine();
			if (Button("Reset")) {
				Reset();
			}
			Tip("Original skin and hair back, and this character is no longer remembered.");

			if (Checkbox("Keep (remember in this save)", &v.keep)) {
				SetValues(target.id, v);
			}
			Tip("Stores the settings of this character in your save (SKSE co-save). They come back after loading the save, "
				"a cell change or new armor. Game files are not changed.");
			SameLine();
			Checkbox("Live preview", &g_live);
			Tip("Apply while you move a slider. In texture mode the skin follows a moment later.");
			TextColored(kGrey, "Changed now: body %s, face %s, hair %s", v.body ? "on" : "off", v.face ? "on" : "off", v.hair ? "on" : "off");

			Separator();
			TextWrapped("%s", Status().c_str());
			if (v.mode == kTextureMode) {
				if (const int n = Tex::Pending(); n > 0) {
					TextColored(kGrey, "Making textures... (%d)", n);
				}
				if (const auto err = Tex::LastError(); !err.empty()) {
					PushStyleColor(ImGuiCol_Text, kWarn);
					TextWrapped("%s", err.c_str());
					PopStyleColor();
				}
			}
		}
	}

	void Register()
	{
		if (!SKSEMenuFramework::IsInstalled()) {
			logger::warn("SKSE Menu Framework is not installed: no menu");
			return;
		}
		SKSEMenuFramework::SetSection("FMPostRacemenu");
		SKSEMenuFramework::AddSectionItem("Skin & Hair", Render);
		logger::info("Menu registered");
	}
}
