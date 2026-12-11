-- FM-SkinTone - make one character's skin darker or lighter, for this session only
includes("lib/commonlibsse-ng")

set_project("FM-SkinTone")
set_version("0.1.0")
set_license("MIT")
set_languages("c++23")

add_rules("mode.debug", "mode.releasedbg")

target("FM-SkinTone")
    add_rules("commonlibsse-ng.plugin", {
        name = "FM-SkinTone",
        author = "F-M3ga",
        description = "Darken or lighten the skin of the player or one selected NPC, without touching textures. Nothing is saved."
    })

    add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN", "_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS")
    add_files("*.cpp")
    add_headerfiles("*.h")
    add_includedirs(".")
    set_pcxxheader("pch.h")
