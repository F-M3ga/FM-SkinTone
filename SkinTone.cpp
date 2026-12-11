#include "SkinTone.h"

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
		// The skin values as they were before we changed them, per shader property.
		struct Original
		{
			RE::NiColor tint;
			bool hasTint{ false };
			float specular{ 1.0f };
			float rolloff{ 0.0f };
			float rim{ 0.0f };
			RE::BSShaderMaterial* ours{ nullptr };  // the material copy we put on the property
		};
		std::map<RE::FormID, std::unordered_map<RE::BSLightingShaderProperty*, Original>> g_originals;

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

		void Write(RE::BSLightingShaderMaterialBase* a_mat, const Original& a_orig, const Values& a_v)
		{
			if (a_orig.hasTint) {
				auto tint = static_cast<RE::BSLightingShaderMaterialFacegenTint*>(a_mat);
				const float tone = Clamp(a_v.tone, 0.0f, 2.0f);
				tint->tintColor.red = Clamp(a_orig.tint.red * tone, 0.0f, 2.0f);
				tint->tintColor.green = Clamp(a_orig.tint.green * tone, 0.0f, 2.0f);
				tint->tintColor.blue = Clamp(a_orig.tint.blue * tone, 0.0f, 2.0f);
			}
			a_mat->subSurfaceLightRolloff = a_orig.rolloff * Clamp(a_v.warmth, 0.0f, 2.0f);
			// a higher rim power gives a thinner rim, so less rim light = a higher power
			a_mat->rimLightPower = a_orig.rim / Clamp(a_v.rim, 0.05f, 2.0f);
			a_mat->specularColorScale = a_orig.specular * Clamp(a_v.gloss, 0.0f, 3.0f);
		}

		// a_reset: only put original values back, do not take over new geometry
		void Run(RE::Actor* a_actor, const Values& a_values, bool a_reset)
		{
			auto& originals = g_originals[a_actor->GetFormID()];
			int body = 0;
			int head = 0;

			std::vector<RE::NiAVObject*> roots{ a_actor->Get3D(false) };
			if (a_actor == RE::PlayerCharacter::GetSingleton()) {
				roots.push_back(a_actor->Get3D(true));  // first person arms
			}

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
					auto mat = static_cast<RE::BSLightingShaderMaterialBase*>(lsp->material);
					const auto feature = mat->GetFeature();
					const bool isBody = feature == RE::BSShaderMaterial::Feature::kFaceGenRGBTint;  // body, hands, feet
					const bool isHead = feature == RE::BSShaderMaterial::Feature::kFaceGen;         // FaceGen head
					if (!isBody && !isHead) {
						return;
					}

					auto it = originals.find(lsp);
					if (it == originals.end() || it->second.ours != lsp->material) {
						if (a_reset) {
							return;  // not ours (anymore): the game already shows the original skin
						}
						Original orig;
						orig.hasTint = isBody;
						if (isBody) {
							orig.tint = static_cast<RE::BSLightingShaderMaterialFacegenTint*>(mat)->tintColor;
						}
						orig.specular = mat->specularColorScale;
						orig.rolloff = mat->subSurfaceLightRolloff;
						orig.rim = mat->rimLightPower;

						// Materials can be shared between characters: give this property its own copy,
						// so only this character changes. The copy is not freed on purpose: the engine
						// may keep using it, and a few bytes per press are harmless.
						auto copy = static_cast<RE::BSLightingShaderMaterialBase*>(mat->Create());
						if (!copy) {
							return;
						}
						copy->CopyMembers(mat);
						lsp->SetMaterial(copy, true);
						if (!lsp->material) {
							return;
						}
						orig.ours = lsp->material;
						it = originals.insert_or_assign(lsp, orig).first;
					}

					Write(static_cast<RE::BSLightingShaderMaterialBase*>(lsp->material), it->second, a_reset ? Values{} : a_values);
					(isBody ? body : head)++;
				});
			}

			if (a_reset) {
				originals.clear();
			}

			const auto name = NameOf(a_actor);
			if (body == 0 && head == 0) {
				SetStatus(std::format("{}: no skin found that this can change (custom skin shader, or not loaded).", name));
			} else if (a_reset) {
				SetStatus(std::format("{}: original skin back ({} body parts, {} head parts).", name, body, head));
			} else {
				SetStatus(std::format("{}: applied to {} body parts and {} head parts. Head darkness comes from FaceGen and does not change.", name, body, head));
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
			g_values[g_target.id] = Values{};
		}
		QueueRun(true);
	}

	std::string Status()
	{
		std::lock_guard lock(g_lock);
		return g_status;
	}
}
