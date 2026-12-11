#include "UI.h"
#include "SkinTone.h"

#include "SKSEMenuFramework.h"

namespace FMST::UI
{
	namespace
	{
		using namespace ImGuiMCP;

		const ImVec4 kGrey{ 0.65f, 0.65f, 0.65f, 1.0f };

		bool g_live{ true };

		void Tip(const char* a_text)
		{
			if (IsItemHovered()) {
				SetTooltip("%s", a_text);
			}
		}

		bool Slider(const char* a_label, float* a_value, float a_min, float a_max, const char* a_tip)
		{
			bool changed = SliderFloat(a_label, a_value, a_min, a_max, "%.2f");
			Tip(a_tip);
			return changed;
		}

		void __stdcall Render()
		{
			TextWrapped("Make the skin of the player or one NPC darker or lighter. Textures are not touched and nothing is saved: "
						"after loading a save, a cell change or new armor the skin is back to normal. Press Apply again if you want it back.");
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
			Separator();

			auto v = GetValues(target.id);
			bool changed = false;
			changed |= Slider("Skin tone", &v.tone, 0.0f, 2.0f,
				"Below 1 darker, above 1 lighter. 0 is the darkest the skin texture allows (body, hands and feet).");
			changed |= Slider("Warmth (glow through skin)", &v.warmth, 0.0f, 2.0f,
				"The warm soft light that makes very dark skin look brown. Lower it for deep black skin.");
			changed |= Slider("Rim light", &v.rim, 0.0f, 2.0f,
				"The light edge around the body. Lower it for a deeper, darker look.");
			changed |= Slider("Gloss", &v.gloss, 0.0f, 3.0f,
				"Shine on the skin. Lower is more matte, higher is more oily.");
			if (changed) {
				SetValues(target.id, v);
				if (g_live) {
					Apply();
				}
			}

			Spacing();
			if (Button("Apply")) {
				Apply();
			}
			SameLine();
			if (Button("Reset to original")) {
				Reset();
			}
			SameLine();
			Checkbox("Live preview", &g_live);
			Tip("Apply while you move a slider.");

			Separator();
			TextWrapped("%s", Status().c_str());
			TextColored(kGrey, "The face keeps its own colour (FaceGen). Warmth, rim light and gloss also work on the face.");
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
