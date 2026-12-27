# PNDX RETRO

Plateforme d'émulation unifiée, modulaire, légère et multiplateforme écrite en **C++20**, dotée d'une interface dynamique inspirée du **menu PS4**, conçue pour fonctionner aussi bien sur **Apple Silicon (macOS ARM64)** que sur des configurations Linux modestes (**Acer Aspire 3 AMD A9-9420 / Radeon R5 sous Xubuntu x86_64**).

> **Version actuelle : v0.2.0**
> - Interface **PS4 Dynamic Home Menu** : fond animé bleu saphir, carrousel horizontal de tuiles, navigation clavier/manette/souris, sélecteur natif de dossier ROMs, et **Quick Menu PS4** coulissant en jeu (`ESC`).
> - Exécution temps réel in-app (`EmulatorRunner`) : vidéo `SDL_Texture` + support OpenGL 3.2 Core HW Render (`N64`/`Dreamcast`/`GameCube`/`Wii`), audio stéréo SDL2, manettes + clavier, sauvegardes automatiques `.srm` et Save States (slots 1–3).
> - Provisionnement complet des **16 cores Libretro officiels** couvrant les **19 systèmes** (via le bouton in-app **Installer tous les émulateurs** ou `scripts/provision_cores.py`).

---

## Prérequis et compilation

### macOS Apple Silicon (ARM64)

```bash
brew install cmake ninja pkg-config sdl2
cmake --preset macos-arm64-debug
cmake --build build/macos-arm64-debug
ctest --test-dir build/macos-arm64-debug --output-on-failure
python3 scripts/provision_cores.py --target macos-arm64 --output build/macos-arm64-debug/cores
```

Lancer l'application :
```bash
./build/macos-arm64-debug/pndx-retro
```

### Linux (Ubuntu / Xubuntu / Debian x86_64)

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config libsdl2-dev curl unzip
cmake --preset linux-x86_64-release
cmake --build build/linux-x86_64-release
ctest --test-dir build/linux-x86_64-release --output-on-failure
python3 scripts/provision_cores.py --target linux-x86_64 --output build/linux-x86_64-release/cores
./build/linux-x86_64-release/pndx-retro
```

---

## Les 16 cores Libretro provisionnés (19 systèmes)

| Systèmes | Core Libretro officiel | Remarque |
| :--- | :--- | :--- |
| NES | `fceumm` | Prêt dès ajout des ROMs |
| SNES | `snes9x` | Prêt dès ajout des ROMs |
| Game Boy / Game Boy Color | `gambatte` | Prêt dès ajout des ROMs |
| Game Boy Advance | `mgba` | Prêt dès ajout des ROMs |
| Master System / Mega Drive | `genesis_plus_gx` | Prêt dès ajout des ROMs |
| Nintendo 64 | `mupen64plus_next` | Rendu HW OpenGL 3.2 |
| PlayStation 1 | `pcsx_rearmed` | BIOS `scph5501.bin` recommandé |
| PlayStation 2 | `pcsx2` | BIOS PS2 requis (fourni par l'utilisateur) |
| Dreamcast | `flycast` | Rendu HW OpenGL 3.2 |
| GameCube / Wii | `dolphin` | Rendu HW OpenGL 3.2 |
| MAME (Arcade) | `mame2003_plus` | Prêt dès ajout des ROMs |
| FinalBurn Neo | `fbneo` | `neogeo.zip` si jeux Neo Geo |
| MS-DOS | `dosbox_pure` | Prêt dès ajout des jeux `.dosz`/`.exe` |
| ScummVM | `scummvm` | Prêt dès ajout des jeux `.scummvm` |
| Commodore 64 | `vice_x64` | Prêt dès ajout des disquettes |
| Commodore Amiga | `puae` | Kickstart requis (fourni par l'utilisateur) |

---

## Mentions légales

- PNDX RETRO ne contient, ne télécharge et ne distribue **aucune ROM**, **aucun jeu commercial** et **aucun fichier BIOS propriétaire**.
- Les cores open source sont téléchargés directement depuis les builds officiels Libretro (`buildbot.libretro.com`) lors de l'installation ou via `scripts/provision_cores.py`.
