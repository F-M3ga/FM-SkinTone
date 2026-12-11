#include "SkinTone.h"
#include "TextureMode.h"

namespace FMST
{
	namespace
	{
		// ---------------------------------------------------------------- shared with the menu thread
		std::mutex g_lock;
		Target g_target;
		std::map<RE::FormID, Values> g_values;
		std::string g_status{ "Pick the player or an NPC." };

		std::atomic<bool> g_applyQueued{ false };

		void SetStatus(std::string a_text)
		{
			logger::info("{}", a_text);
			std::lock_guard lock(g_lock);
			g_status = std::move(a_text);
		}

		// ---------------------------------------------------------------- game thread only
		using Flag = RE::BSShaderProperty::EShaderPropertyFlag;
		using Feature = RE::BSShaderMaterial::Feature;
		using MatBase = RE::BSLightingShaderMaterialBase;
		using MatTint = RE::BSLightingShaderMaterialFacegenTint;

		// The skin values as they were before we changed them, per shader property.
		struct Original
		{
			RE::NiColor tint;
			bool hasTint{ false };
			RE::NiColor specularColor;
			float specular{ 1.0f };
			float rolloff{ 0.0f };
			float rim{ 0.0f };
			RE::BSShaderMaterial* ours{ nullptr };  // the material we put on the property

			// face only: the FaceGen material we swapped out (a copy, to put back on reset)
			bool swappedFace{ false };
			RE::BSShaderMaterial* faceMaterial{ nullptr };

			// texture mode
			int slot{ -1 };
			RE::NiPointer<RE::NiSourceTexture> origDiffuse;
			std::string diffusePath;
			bool requested{ false };
			Tex::Params lastParams;
			Tex::Match lastMatch;
		};
		std::map<RE::FormID, std::unordered_map<RE::BSLightingShaderProperty*, Original>> g_originals;
		std::map<RE::FormID, int> g_activeMode;  // the mode the character's current changes were made in

		struct Skin
		{
			RE::BSGeometry* geom{ nullptr };
			RE::BSLightingShaderProperty* lsp{ nullptr };
			bool isBody{ false };
		};

		template <class Fn>
		void Walk(RE::NiAVObject* a_obj, const Fn& a_fn, int a_depth = 0)
		{
			if (!a_obj || a_depth > 64) {
				return;
			}
			a_fn(a_obj);
			if (auto node = a_obj->AsNode()) {
				for (auto& child : node->GetChildren()) {
					Walk(child.get(), a_fn, a_depth + 1);
				}
			}
		}

		std::string NameOf(RE::Actor* a_actor)
		{
			const char* n = a_actor ? a_actor->GetName() : nullptr;
			if (n && *n) {
				return n;
			}
			return a_actor ? std::format("{:08X}", a_actor->GetFormID()) : std::string{};
		}

		float Clamp(float a_value, float a_min, float a_max)
		{
			if (!std::isfinite(a_value)) {
				return a_min;
			}
			return std::clamp(a_value, a_min, a_max);
		}

		Original Capture(MatBase* a_mat, bool a_hasTint, const RE::NiColor& a_tint)
		{
			Original o;
			o.hasTint = a_hasTint;
			o.tint = a_tint;
			o.specularColor = a_mat->specularColor;
			o.specular = a_mat->specularColorScale;
			o.rolloff = a_mat->subSurfaceLightRolloff;
			o.rim = a_mat->rimLightPower;
			return o;
		}

		// a_face: also use the face-only tone and colour
		// a_tint: change the tint colour (shader mode); texture mode recolours the texture instead
		void Write(MatBase* a_mat, const Original& a_orig, const Values& a_v, bool a_face, bool a_tint)
		{
			if (a_orig.hasTint && a_mat->GetFeature() == Feature::kFaceGenRGBTint) {
				auto tint = static_cast<MatTint*>(a_mat);
				float tone = 1.0f;
				float col[3]{ 1.0f, 1.0f, 1.0f };
				if (a_tint) {
					tone = Clamp(a_v.tone, 0.0f, 2.0f) * (a_face ? Clamp(a_v.faceTone, 0.0f, 2.0f) : 1.0f);
					for (int c = 0; c < 3; ++c) {
						col[c] = a_v.color[c] * (a_face ? a_v.faceColor[c] : 1.0f);
					}
				}
				tint->tintColor.red = Clamp(a_orig.tint.red * tone * col[0], 0.0f, 2.0f);
				tint->tintColor.green = Clamp(a_orig.tint.green * tone * col[1], 0.0f, 2.0f);
				tint->tintColor.blue = Clamp(a_orig.tint.blue * tone * col[2], 0.0f, 2.0f);
			}
			a_mat->specularColor.red = Clamp(a_orig.specularColor.red * a_v.glossColor[0], 0.0f, 2.0f);
			a_mat->specularColor.green = Clamp(a_orig.specularColor.green * a_v.glossColor[1], 0.0f, 2.0f);
			a_mat->specularColor.blue = Clamp(a_orig.specularColor.blue * a_v.glossColor[2], 0.0f, 2.0f);
			a_mat->subSurfaceLightRolloff = a_orig.rolloff * Clamp(a_v.warmth, 0.0f, 2.0f);
			// a higher rim power gives a thinner rim, so less rim light = a higher power
			a_mat->rimLightPower = a_orig.rim / Clamp(a_v.rim, 0.05f, 2.0f);
			a_mat->specularColorScale = a_orig.specular * Clamp(a_v.gloss, 0.0f, 3.0f);
		}

		std::string Lower(std::string a_text)
		{
			std::ranges::transform(a_text, a_text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return a_text;
		}

		// the file behind the material's diffuse texture
		std::string DiffusePath(MatBase* a_mat, RE::NiSourceTexture* a_tex)
		{
			if (a_tex && !Tex::IsSlotTexture(a_tex) && !a_tex->name.empty()) {
				return Tex::NormalizePath(a_tex->name.c_str());
			}
			if (a_mat->textureSet) {
				const char* p = a_mat->textureSet->GetTexturePath(RE::BSTextureSet::Texture::kDiffuse);
				if (p && *p) {
					return Tex::NormalizePath(p);
				}
			}
			return {};
		}

		// the face's FaceGen tint texture, if it comes from a file (NPCs; the player's is made in game)
		std::string FaceTintPath(MatBase* a_mat)
		{
			if (a_mat->GetFeature() != Feature::kFaceGen) {
				return {};
			}
			auto tex = static_cast<RE::BSLightingShaderMaterialFacegen*>(a_mat)->tintTexture.get();
			if (!tex || tex->name.empty()) {
				return {};
			}
			auto path = Lower(tex->name.c_str());
			if (!path.ends_with(".dds")) {
				return {};
			}
			return Tex::NormalizePath(tex->name.c_str());
		}

		// puts the original texture back and frees the slot
		void DropTexture(MatBase* a_mat, Original& a_orig)
		{
			if (a_orig.slot < 0) {
				return;
			}
			if (a_mat && a_orig.origDiffuse) {
				a_mat->diffuseTexture = a_orig.origDiffuse;
			}
			Tex::Release(a_orig.slot);
			a_orig.slot = -1;
			a_orig.requested = false;
		}

		// Our own copy of a material, so characters that share it keep theirs.
		// Copies are never freed on purpose: the engine may keep using them, and they are tiny.
		RE::BSShaderMaterial* PutCopy(RE::BSLightingShaderProperty* a_lsp, MatBase* a_mat)
		{
			auto copy = static_cast<MatBase*>(a_mat->Create());
			if (!copy) {
				return nullptr;
			}
			copy->CopyMembers(a_mat);
			a_lsp->SetMaterial(copy, true);
			return a_lsp->material;
		}

		// FaceGen face -> skin tint material with the face's own textures, so the face uses the
		// same tint maths as the body. The FaceGen tint (makeup, baked skin tone) is not used then.
		bool SwapFaceToTint(RE::BSLightingShaderProperty* a_lsp, MatBase* a_face, MatTint* a_bodyTemplate, Original& a_orig)
		{
			auto saved = static_cast<MatBase*>(a_face->Create());
			auto tint = static_cast<MatTint*>(a_bodyTemplate->Create());
			if (!saved || !tint) {
				return false;
			}
			saved->CopyMembers(a_face);    // FaceGen -> FaceGen: same type
			tint->CopyMembers(a_bodyTemplate);  // tint -> tint: same type

			// the face's own look
			tint->texCoordOffset[0] = a_face->texCoordOffset[0];
			tint->texCoordOffset[1] = a_face->texCoordOffset[1];
			tint->texCoordScale[0] = a_face->texCoordScale[0];
			tint->texCoordScale[1] = a_face->texCoordScale[1];
			tint->specularColor = a_face->specularColor;
			tint->diffuseTexture = a_face->diffuseTexture;
			tint->normalTexture = a_face->normalTexture;
			tint->rimSoftLightingTexture = a_face->rimSoftLightingTexture;
			tint->specularBackLightingTexture = a_face->specularBackLightingTexture;
			tint->textureSet = a_face->textureSet;
			tint->materialAlpha = a_face->materialAlpha;
			tint->refractionPower = a_face->refractionPower;
			tint->specularPower = a_face->specularPower;
			tint->specularColorScale = a_face->specularColorScale;
			tint->subSurfaceLightRolloff = a_face->subSurfaceLightRolloff;
			tint->rimLightPower = a_face->rimLightPower;

			a_lsp->SetMaterial(tint, true);
			if (!a_lsp->material) {
				return false;
			}
			a_lsp->flags.reset(Flag::kFace);
			a_lsp->flags.set(Flag::kFaceGenRGBTint);
			a_lsp->DoClearRenderPasses();

			a_orig.swappedFace = true;
			a_orig.faceMaterial = saved;
			a_orig.ours = a_lsp->material;
			return true;
		}

		void RestoreFace(RE::BSLightingShaderProperty* a_lsp, const Original& a_orig)
		{
			if (!a_orig.faceMaterial) {
				return;
			}
			a_lsp->SetMaterial(a_orig.faceMaterial, true);
			a_lsp->flags.reset(Flag::kFaceGenRGBTint);
			a_lsp->flags.set(Flag::kFace);
			a_lsp->DoClearRenderPasses();
		}

		RE::NiColor NpcTint(RE::Actor* a_actor)
		{
			RE::NiColor c{ 1.0f, 1.0f, 1.0f };
			if (auto npc = a_actor->GetActorBase()) {
				c.red = npc->bodyTintColor.red / 255.0f;
				c.green = npc->bodyTintColor.green / 255.0f;
				c.blue = npc->bodyTintColor.blue / 255.0f;
			}
			return c;
		}

		std::vector<Skin> FindSkins(RE::Actor* a_actor, const std::unordered_map<RE::BSLightingShaderProperty*, Original>& a_originals)
		{
			std::vector<RE::NiAVObject*> roots{ a_actor->Get3D(false) };
			if (a_actor == RE::PlayerCharacter::GetSingleton()) {
				roots.push_back(a_actor->Get3D(true));  // first person arms
			}

			std::vector<Skin> skins;
			for (auto root : roots) {
				Walk(root, [&](RE::NiAVObject* a_obj) {
					auto geom = a_obj->AsGeometry();
					if (!geom) {
						return;
					}
					auto lsp = netimmerse_cast<RE::BSLightingShaderProperty*>(geom->GetGeometryRuntimeData().shaderProperty.get());
					if (!lsp || !lsp->material) {
						return;
					}
					const auto feature = static_cast<MatBase*>(lsp->material)->GetFeature();
					auto it = a_originals.find(lsp);
					const bool ours = it != a_originals.end() && it->second.ours == lsp->material;
					const bool swappedFace = ours && it->second.swappedFace;
					if (feature == Feature::kFaceGenRGBTint && !swappedFace) {
						skins.push_back({ geom, lsp, true });
					} else if (feature == Feature::kFaceGen || swappedFace) {
						skins.push_back({ geom, lsp, false });
					}
				});
			}
			// bodies first: the face is matched to the body
			std::ranges::stable_partition(skins, [](const Skin& a_s) { return a_s.isBody; });
			return skins;
		}

		// changes the game rebuilt away (new 3D, armor change): free their texture slots
		void Prune(std::unordered_map<RE::BSLightingShaderProperty*, Original>& a_originals, const std::vector<Skin>& a_skins)
		{
			for (auto it = a_originals.begin(); it != a_originals.end();) {
				const bool seen = std::ranges::any_of(a_skins, [&](const Skin& a_s) { return a_s.lsp == it->first; });
				const bool live = seen && it->first->material == it->second.ours;
				if (!live) {
					if (it->second.slot >= 0) {
						Tex::Release(it->second.slot);
					}
					it = a_originals.erase(it);
				} else {
					++it;
				}
			}
		}

		void ResetActor(RE::Actor* a_actor, int& a_body, int& a_face)
		{
			auto& originals = g_originals[a_actor->GetFormID()];
			auto skins = FindSkins(a_actor, originals);
			Prune(originals, skins);
			for (auto& s : skins) {
				auto it = originals.find(s.lsp);
				if (it == originals.end()) {
					continue;  // the game already shows the original skin here
				}
				if (it->second.swappedFace) {
					RestoreFace(s.lsp, it->second);
				} else {
					auto mat = static_cast<MatBase*>(s.lsp->material);
					DropTexture(mat, it->second);
					Write(mat, it->second, Values{}, false, true);
				}
				(s.isBody ? a_body : a_face)++;
			}
			for (auto& [lsp, orig] : originals) {
				if (orig.slot >= 0) {
					Tex::Release(orig.slot);
				}
			}
			originals.clear();
			g_activeMode.erase(a_actor->GetFormID());
		}

		void RunShader(RE::Actor* a_actor, const Values& a_values)
		{
			auto& originals = g_originals[a_actor->GetFormID()];
			auto skins = FindSkins(a_actor, originals);
			Prune(originals, skins);

			// the body's original tint is what the face gets as well
			MatTint* bodyTemplate = nullptr;
			std::optional<RE::NiColor> bodyTint;
			for (auto& s : skins) {
				if (!s.isBody) {
					continue;
				}
				bodyTemplate = static_cast<MatTint*>(s.lsp->material);
				auto it = originals.find(s.lsp);
				bodyTint = it != originals.end() ? it->second.tint : bodyTemplate->tintColor;
				break;
			}
			const RE::NiColor faceTint = bodyTint ? *bodyTint : NpcTint(a_actor);

			int body = 0;
			int face = 0;
			int faceTinted = 0;
			for (auto& s : skins) {
				auto lsp = s.lsp;
				auto mat = static_cast<MatBase*>(lsp->material);
				auto it = originals.find(lsp);

				if (!s.isBody) {
					// face follows the body, or stops following it
					if (it != originals.end() && it->second.swappedFace && !a_values.faceFollows) {
						RestoreFace(lsp, it->second);
						originals.erase(it);
						it = originals.end();
						mat = static_cast<MatBase*>(lsp->material);
					}
					if (it == originals.end()) {
						Original orig = Capture(mat, true, faceTint);
						if (a_values.faceFollows && bodyTemplate) {
							if (!SwapFaceToTint(lsp, mat, bodyTemplate, orig)) {
								continue;
							}
						} else {
							orig.hasTint = false;
							orig.ours = PutCopy(lsp, mat);
							if (!orig.ours) {
								continue;
							}
						}
						it = originals.insert_or_assign(lsp, orig).first;
					}
					Write(static_cast<MatBase*>(lsp->material), it->second, a_values, true, true);
					face++;
					if (it->second.swappedFace) {
						faceTinted++;
					}
					continue;
				}

				if (it == originals.end()) {
					Original orig = Capture(mat, true, static_cast<MatTint*>(mat)->tintColor);
					orig.ours = PutCopy(lsp, mat);
					if (!orig.ours) {
						continue;
					}
					it = originals.insert_or_assign(lsp, orig).first;
				}
				Write(static_cast<MatBase*>(lsp->material), it->second, a_values, false, true);
				body++;
			}

			const auto name = NameOf(a_actor);
			if (body == 0 && face == 0) {
				SetStatus(std::format("{}: no skin found that this can change (custom skin shader, or not loaded).", name));
			} else if (a_values.faceFollows && faceTinted == 0 && face > 0) {
				SetStatus(std::format("{}: {} body parts changed. The face could not follow (no body skin found to copy from).", name, body));
			} else {
				SetStatus(std::format("{}: {} body parts and {} face parts changed{}.", name, body, face,
					faceTinted > 0 ? " (face uses the body colour)" : ""));
			}
		}

		void RunTexture(RE::Actor* a_actor, const Values& a_values)
		{
			auto& originals = g_originals[a_actor->GetFormID()];
			auto skins = FindSkins(a_actor, originals);
			Prune(originals, skins);

			Tex::Params bodyParams;
			bodyParams.tone = a_values.tone;
			bodyParams.contrast = a_values.contrast;
			bodyParams.saturation = a_values.saturation;
			std::copy_n(a_values.color, 3, bodyParams.color);

			Tex::Params faceParams = bodyParams;
			faceParams.tone *= a_values.faceTone;
			for (int c = 0; c < 3; ++c) {
				faceParams.color[c] *= a_values.faceColor[c];
			}

			// the body texture the face is matched to: the main body, not hands or feet
			Tex::Match match;
			int bestScore = -1;

			int body = 0;
			int face = 0;
			int failed = 0;
			for (auto& s : skins) {
				auto lsp = s.lsp;
				auto mat = static_cast<MatBase*>(lsp->material);
				auto it = originals.find(lsp);
				if (it == originals.end()) {
					const bool tinted = mat->GetFeature() == Feature::kFaceGenRGBTint;
					Original orig = Capture(mat, tinted, tinted ? static_cast<MatTint*>(mat)->tintColor : NpcTint(a_actor));
					orig.ours = PutCopy(lsp, mat);
					if (!orig.ours) {
						continue;
					}
					auto copy = static_cast<MatBase*>(orig.ours);
					orig.origDiffuse = copy->diffuseTexture;
					orig.diffusePath = DiffusePath(copy, copy->diffuseTexture.get());
					it = originals.insert_or_assign(lsp, orig).first;
				}
				auto& orig = it->second;
				mat = static_cast<MatBase*>(lsp->material);
				Write(mat, orig, a_values, !s.isBody, false);  // light values; the colour goes into the texture

				if (orig.diffusePath.empty()) {
					failed++;
					continue;
				}

				Tex::Match faceMatch;
				if (s.isBody) {
					const auto path = Lower(orig.diffusePath);
					const int score = path.contains("hand") || path.contains("feet") || path.contains("foot") ? 0 :
					                  path.contains("body")                                                    ? 2 :
					                                                                                             1;
					if (score > bestScore) {
						bestScore = score;
						match.bodyPath = orig.diffusePath;
						match.bodyParams = bodyParams;
						match.bodyTint[0] = orig.tint.red;
						match.bodyTint[1] = orig.tint.green;
						match.bodyTint[2] = orig.tint.blue;
					}
				} else if (a_values.autoMatch && bestScore >= 0) {
					faceMatch = match;
					faceMatch.on = true;
					faceMatch.strength = a_values.matchStrength;
					faceMatch.faceTintPath = FaceTintPath(mat);
					std::copy_n(match.bodyTint, 3, faceMatch.faceTintFallback);
				}

				const auto& params = s.isBody ? bodyParams : faceParams;
				if (!orig.requested || !(orig.lastParams == params) || !(orig.lastMatch == faceMatch)) {
					if (Tex::Request(lsp, orig.ours, orig.diffusePath, params, faceMatch, orig.slot)) {
						orig.requested = true;
						orig.lastParams = params;
						orig.lastMatch = faceMatch;
					} else {
						failed++;
						continue;
					}
				}
				(s.isBody ? body : face)++;
			}

			const auto name = NameOf(a_actor);
			if (body == 0 && face == 0) {
				SetStatus(std::format("{}: no skin texture could be changed. {}", name, Tex::LastError()));
			} else {
				SetStatus(std::format("{}: texture mode on {} body parts and {} face parts{}{}.", name, body, face,
					failed > 0 ? std::format(", {} skipped", failed) : std::string{},
					face > 0 && a_values.autoMatch && bestScore >= 0 ? ", face matched to body" : ""));
			}
		}

		// a_reset: put everything back as it was
		void Run(RE::Actor* a_actor, const Values& a_values, bool a_reset)
		{
			const auto id = a_actor->GetFormID();
			if (a_reset) {
				int body = 0;
				int face = 0;
				ResetActor(a_actor, body, face);
				SetStatus(std::format("{}: original skin back ({} body parts, {} face parts).", NameOf(a_actor), body, face));
				return;
			}

			// switching mode: start from the original skin
			if (auto it = g_activeMode.find(id); it != g_activeMode.end() && it->second != a_values.mode) {
				int body = 0;
				int face = 0;
				ResetActor(a_actor, body, face);
			}
			g_activeMode[id] = a_values.mode;

			if (a_values.mode == kTextureMode) {
				RunTexture(a_actor, a_values);
			} else {
				RunShader(a_actor, a_values);
			}
		}

		void QueueRun(bool a_reset)
		{
			auto task = SKSE::GetTaskInterface();
			if (!task) {
				return;
			}
			task->AddTask([a_reset]() {
				g_applyQueued = false;
				try {
					Target target;
					Values values;
					{
						std::lock_guard lock(g_lock);
						target = g_target;
						if (auto it = g_values.find(target.id); it != g_values.end()) {
							values = it->second;
						}
					}
					if (target.id == 0) {
						SetStatus("Pick the player or an NPC first.");
						return;
					}
					auto actor = RE::TESForm::LookupByID<RE::Actor>(target.id);
					if (!actor || !actor->Get3D(false)) {
						SetStatus(target.name + " is not loaded near you.");
						return;
					}
					Run(actor, values, a_reset);
				} catch (const std::exception& e) {
					SetStatus(std::string("Error: ") + e.what());
				} catch (...) {
					SetStatus("Unknown error while changing the skin.");
				}
			});
		}

		void SetTarget(RE::Actor* a_actor)
		{
			Target t;
			t.id = a_actor->GetFormID();
			t.name = NameOf(a_actor);
			{
				std::lock_guard lock(g_lock);
				g_target = t;
				g_values.try_emplace(t.id);
			}
			SetStatus("Selected: " + t.name);
		}
	}

	void PickPlayer()
	{
		if (auto task = SKSE::GetTaskInterface()) {
			task->AddTask([]() {
				if (auto player = RE::PlayerCharacter::GetSingleton()) {
					SetTarget(player);
				}
			});
		}
	}

	void PickConsole()
	{
		if (auto task = SKSE::GetTaskInterface()) {
			task->AddTask([]() {
				auto ref = RE::Console::GetSelectedRef();
				auto actor = ref ? ref->As<RE::Actor>() : nullptr;
				if (!actor) {
					SetStatus("No NPC selected. Open the console (~), click an NPC, close the console and try again.");
					return;
				}
				SetTarget(actor);
			});
		}
	}

	Target GetTarget()
	{
		std::lock_guard lock(g_lock);
		return g_target;
	}

	Values GetValues(RE::FormID a_id)
	{
		std::lock_guard lock(g_lock);
		if (auto it = g_values.find(a_id); it != g_values.end()) {
			return it->second;
		}
		return {};
	}

	void SetValues(RE::FormID a_id, const Values& a_values)
	{
		std::lock_guard lock(g_lock);
		g_values[a_id] = a_values;
	}

	void Apply()
	{
		// while dragging a slider the menu calls this every frame: keep one task in the queue
		if (!g_applyQueued.exchange(true)) {
			QueueRun(false);
		}
	}

	void Reset()
	{
		{
			std::lock_guard lock(g_lock);
			auto& v = g_values[g_target.id];
			const int mode = v.mode;
			v = Values{};
			v.mode = mode;
		}
		QueueRun(true);
	}

	std::string Status()
	{
		std::lock_guard lock(g_lock);
		return g_status;
	}
}
