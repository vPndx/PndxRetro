#include "core/SystemCatalog.hpp"

#include <algorithm>
#include <cctype>

namespace pndx::core {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

const std::vector<SystemDefinition>& SystemCatalog::all() {
    static const std::vector<SystemDefinition> kSystems = {
        {
            "nes", "Nintendo Entertainment System", "NES", "Nintendo", 1983,
            {".nes", ".unf", ".fds"},
            {"mesen", "fceumm", "nestopia"},
            {
                {"disksys.rom", "Famicom Disk System BIOS (optionnel, jeux FDS uniquement)", false, ""}
            },
            HardwareDemand::Light,
            "Console 8-bit tres legere, ideale sur toute machine."
        },
        {
            "snes", "Super Nintendo", "SNES", "Nintendo", 1990,
            {".sfc", ".smc", ".fig", ".swc"},
            {"snes9x", "bsnes", "mesen-s"},
            {},
            HardwareDemand::Light,
            "Console 16-bit fluide avec Snes9x meme sur CPU modeste."
        },
        {
            "gb", "Game Boy", "GB", "Nintendo", 1989,
            {".gb"},
            {"gambatte", "sameboy", "mgba"},
            {
                {"gb_bios.bin", "Boot ROM Game Boy originale (optionnel)", false, ""}
            },
            HardwareDemand::Light,
            "Portable 8-bit tres peu gourmande."
        },
        {
            "gbc", "Game Boy Color", "GBC", "Nintendo", 1998,
            {".gbc"},
            {"gambatte", "sameboy", "mgba"},
            {
                {"gbc_bios.bin", "Boot ROM Game Boy Color (optionnel)", false, ""}
            },
            HardwareDemand::Light,
            "Portable 8-bit couleur fluide partout."
        },
        {
            "gba", "Game Boy Advance", "GBA", "Nintendo", 2001,
            {".gba"},
            {"mgba", "vba_next", "gpsp"},
            {
                {"gba_bios.bin", "BIOS officiel Game Boy Advance (optionnel pour mGBA)", false, ""}
            },
            HardwareDemand::Moderate,
            "Portable 32-bit fluide avec mGBA."
        },
        {
            "sms", "Sega Master System", "SMS", "Sega", 1985,
            {".sms"},
            {"genesis_plus_gx", "picodrive", "gearsystem"},
            {},
            HardwareDemand::Light,
            "Console 8-bit Sega tres legere."
        },
        {
            "megadrive", "Sega Mega Drive / Genesis", "Mega Drive", "Sega", 1988,
            {".md", ".gen", ".smd"},
            {"genesis_plus_gx", "picodrive", "blastem"},
            {},
            HardwareDemand::Light,
            "Console 16-bit Sega fluide avec Genesis Plus GX."
        },
        {
            "n64", "Nintendo 64", "N64", "Nintendo", 1996,
            {".n64", ".z64", ".v64"},
            {"mupen64plus_next", "parallel_n64"},
            {},
            HardwareDemand::Heavy,
            "Exige un GPU OpenGL/Metal correct; resolution 1x recommandee sur Radeon R5."
        },
        {
            "ps1", "PlayStation 1", "PS1", "Sony", 1994,
            {".cue", ".chd", ".pbp", ".m3u"},
            {"swanstation", "mednafen_psx_hw", "pcsx_rearmed"},
            {
                {"scph5501.bin", "BIOS PlayStation 1 (NTSC-U)", true, ""},
                {"scph5502.bin", "BIOS PlayStation 1 (PAL, optionnel)", false, ""}
            },
            HardwareDemand::Moderate,
            "Fluide en 1x sur CPU modeste (PCSX-ReARMed / SwanStation)."
        },
        {
            "ps2", "PlayStation 2", "PS2", "Sony", 2000,
            {".iso", ".cso"},
            {"pcsx2", "lrps2"},
            {
                {"ps2-0230a-20080220.bin", "BIOS PlayStation 2 (fourni par l'utilisateur)", true, ""}
            },
            HardwareDemand::VeryHeavy,
            "Tres exigeante: fluide sur Apple M1, limites importantes sur AMD A9-9420."
        },
        {
            "dreamcast", "Sega Dreamcast", "Dreamcast", "Sega", 1998,
            {".cdi", ".gdi"},
            {"flycast"},
            {
                {"dc_boot.bin", "BIOS Dreamcast (optionnel selon version Flycast)", false, ""},
                {"dc_flash.bin", "Flash Dreamcast (optionnel)", false, ""}
            },
            HardwareDemand::Heavy,
            "Demande une bonne bande passante GPU; compromis possibles sur Radeon R5."
        },
        {
            "gamecube", "Nintendo GameCube", "GameCube", "Nintendo", 2001,
            {".gcm", ".rvz", ".gcz"},
            {"dolphin"},
            {},
            HardwareDemand::VeryHeavy,
            "Tres exigeante: jouable sur Apple Silicon, fortement limitee sur AMD A9-9420."
        },
        {
            "wii", "Nintendo Wii", "Wii", "Nintendo", 2006,
            {".wbfs", ".wad"},
            {"dolphin"},
            {},
            HardwareDemand::VeryHeavy,
            "Tres exigeante: recommandee sur Apple Silicon ou CPU moderne."
        },
        {
            "mame", "MAME (Arcade)", "MAME", "MAMEdev", 1997,
            {".zip", ".7z"},
            {"mame", "mame2003_plus"},
            {},
            HardwareDemand::Moderate,
            "Performance variable selon les bornes (2D tres legere, 3D exigeante)."
        },
        {
            "fbneo", "FinalBurn Neo", "FBNeo", "FinalBurn", 2019,
            {".fba"},
            {"fbneo"},
            {
                {"neogeo.zip", "BIOS Neo Geo (pour jeux Neo Geo uniquement)", false, ""}
            },
            HardwareDemand::Moderate,
            "Optimise pour l'arcade 2D (CPS1/2/3, Neo Geo)."
        },
        {
            "dos", "MS-DOS", "DOS", "IBM / Microsoft", 1981,
            {".dosz", ".conf", ".exe", ".com", ".bat"},
            {"dosbox_pure", "dosbox_svn"},
            {},
            HardwareDemand::Light,
            "DOSBox Pure recommandé pour la gestion native des archives .dosz."
        },
        {
            "scummvm", "ScummVM", "ScummVM", "ScummVM Team", 2001,
            {".scummvm"},
            {"scummvm"},
            {},
            HardwareDemand::Light,
            "Moteur natif pour jeux d'aventure point-and-click."
        },
        {
            "c64", "Commodore 64", "C64", "Commodore", 1982,
            {".d64", ".t64", ".prg", ".crt"},
            {"vice_x64"},
            {},
            HardwareDemand::Light,
            "Micro-ordinateur 8-bit tres leger avec VICE."
        },
        {
            "amiga", "Commodore Amiga", "Amiga", "Commodore", 1985,
            {".adf", ".hdf", ".lha", ".ipf"},
            {"puae"},
            {
                {"kick34005.A500", "Kickstart 1.3 Amiga 500", true, ""},
                {"kick40068.A1200", "Kickstart 3.1 Amiga 1200 (optionnel)", false, ""}
            },
            HardwareDemand::Light,
            "Micro-ordinateur 16/32-bit; Kickstart fourni par l'utilisateur requis."
        }
    };
    return kSystems;
}

std::optional<SystemDefinition> SystemCatalog::findById(const std::string& id) {
    const std::string lower = toLowerAscii(id);
    for (const auto& sys : all()) {
        if (sys.id == lower) {
            return sys;
        }
    }
    return std::nullopt;
}

std::optional<SystemDefinition> SystemCatalog::findByExtension(const std::string& extension) {
    std::string ext = toLowerAscii(extension);
    if (!ext.empty() && ext.front() != '.') {
        ext.insert(ext.begin(), '.');
    }
    for (const auto& sys : all()) {
        for (const auto& candidate : sys.extensions) {
            if (candidate == ext) {
                return sys;
            }
        }
    }
    return std::nullopt;
}

std::string SystemCatalog::demandToString(HardwareDemand demand) {
    switch (demand) {
        case HardwareDemand::Light:     return "Leger";
        case HardwareDemand::Moderate:  return "Modere";
        case HardwareDemand::Heavy:     return "Exigeant";
        case HardwareDemand::VeryHeavy: return "Tres exigeant";
    }
    return "Inconnu";
}

} // namespace pndx::core
