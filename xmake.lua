-- FM-SkinTone - change one character's skin while you play (shader mode and texture mode)
includes("lib/commonlibsse-ng")

set_project("FM-SkinTone")
set_version("0.8.1")
set_license("MIT")
set_languages("c++23")

add_rules("mode.debug", "mode.releasedbg")

-- DirectXTex: decode, recolour and upload the skin textures in texture mode
add_requires("directxtex", { configs = { dx12 = false } })
-- nlohmann_json: Assignments.json, Palette.json
add_requires("nlohmann_json")

target("FM-SkinTone")
    add_rules("commonlibsse-ng.plugin", {
        name = "FM-SkinTone",
        author = "F-M3ga",
        description = "Darken, lighten or recolour the skin of the player or one selected NPC while you play. Nothing is saved to the game."
    })

    add_packages("directxtex", "nlohmann_json")
    add_syslinks("d3d11", "dxgi", "ole32")
    add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN", "_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS")
    add_files("*.cpp")
    add_headerfiles("*.h")
    add_includedirs(".")
    set_pcxxheader("pch.h")
