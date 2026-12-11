#include "UI.h"
#include "Presets.h"
#include "SkinTone.h"
#include "TextureMode.h"

#include "SKSEMenuFramework.h"

namespace FMST::UI
{
	namespace
	{
		using namespace ImGuiMCP;

		const ImVec4 kGrey{ 0.65f, 0.65f, 0.65f, 1.0f };
		const ImVec4 kWarn{ 1.0f, 0.75f, 0.3f, 1.0f };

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
			if (!g_presetMessage.empty()) {
				TextColored(kGrey, "%s", g_presetMessage.c_str());
			}
			return loaded;
		}

		void __stdcall Render()
		{
			TextWrapped("Change the skin of the player or one NPC. Nothing is saved in your save or in game files: "
						"after loading a save, a cell change or new armor the skin is back to normal. "
						"Load a preset and press Apply to get it back.");
			Spacing();

			if (Button("Player")) {
				PickPlayer();
			}
			SameLine();
			if (Button("Console selection")) {
				PickConsole();
			}
			Tip("Open the console (~), click an NPC, close the console, then press this.");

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
			changed |= RadioButton("Shader (fast)", &v.mode, kShaderMode);
			Tip("Changes the skin shader values. Light and instant, but the darkest it gets is limited by the texture.");
			SameLine();
			changed |= RadioButton("Texture (strongest)", &v.mode, kTextureMode);
			Tip("Makes a recoloured copy of the skin textures in memory while you play. Can go fully black and keeps makeup. "
				"Takes a moment per change and uses more video memory.");

			SeparatorText("Skin");
			changed |= Slider("Skin tone", "##tone", &v.tone, 0.0f, 2.0f,
				v.mode == kTextureMode ? "Below 1 darker, above 1 lighter. 0 is fully black." :
										 "Below 1 darker, above 1 lighter. 0 is the darkest the skin texture allows.");
			changed |= ColorRow("Skin colour", "##color", v.color,
				"Multiplies the skin colour. White = unchanged. Try a dark warm or cool tint.");
			if (v.mode == kTextureMode) {
				changed |= Slider("Contrast", "##contrast", &v.contrast, 0.2f, 3.0f,
					"Above 1 makes the dark parts deeper while light parts stay. Below 1 makes the skin flatter.");
				changed |= Slider("Saturation", "##saturation", &v.saturation, 0.0f, 2.0f,
					"0 is grey skin, 1 is unchanged, above 1 is more colourful. Lower it if dark skin looks too red or brown.");
			}

			SeparatorText("Face");
			if (v.mode == kTextureMode) {
				changed |= Checkbox("Match face to body (auto)", &v.autoMatch);
				Tip("Measures the body and the face as the game draws them and evens out the face colour, "
					"so there is no visible line at the neck. Makeup stays.");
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
			changed |= Slider("Warmth (glow through skin)", "##warmth", &v.warmth, 0.0f, 2.0f,
				"The warm soft light that makes very dark skin look brown. Lower it for deep black skin.");
			changed |= Slider("Rim light", "##rim", &v.rim, 0.0f, 2.0f,
				"The light edge around the body. Lower it for a deeper, darker look.");
			changed |= Slider("Gloss", "##gloss", &v.gloss, 0.0f, 3.0f,
				"Shine on the skin. Lower is more matte, higher is more oily.");
			changed |= ColorRow("Gloss colour", "##glosscolor", v.glossColor,
				"Colour of the shine. White = unchanged.");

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
			if (Button("Apply")) {
				Tex::ClearError();
				Apply();
			}
			SameLine();
			if (Button("Reset to original")) {
				Reset();
			}
			SameLine();
			Checkbox("Live preview", &g_live);
			Tip("Apply while you move a slider. In texture mode the skin follows a moment later.");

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
		SKSEMenuFramework::SetSection("FM-SkinTone");
		SKSEMenuFramework::AddSectionItem("Skin Tone", Render);
		logger::info("Menu registered");
	}
}
