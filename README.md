# PNDX RETRO

Plateforme d'émulation unifiée, modulaire, légère et multiplateforme écrite en **C++20**, conçue pour fonctionner aussi bien sur **Apple Silicon (macOS ARM64)** que sur des configurations Linux modestes (**Acer Aspire 3 AMD A9-9420 / Radeon R5 sous Xubuntu x86_64**).

> **État actuel : v0.1.0 (Phases 1 & 2 + fondations réelles Phase 3)**
> L'application compile nativement, détecte le matériel, exécute les profils **PNDX SMART OPTIMIZER**, scanne les jeux et BIOS localement, détecte les manettes en temps réel via SDL2, inspecte les cores Libretro installés et charge dynamiquement l'ABI Libretro v1 (validé par test d'intégration). Voir la section [État réel des fonctionnalités](#état-réel-des-fonctionnalités) pour ce qui reste à finaliser avant la V1.0.

---

## Architecture rapide

- **Cœur natif** : C++20 (`src/core`, `src/emulation`, `src/library`, `src/bios`, `src/input`, `src/optimizer`)
- **Couche graphique & entrées** : `SDL2` (`Metal` sur macOS, `OpenGL`/logiciel sur Xubuntu) + `Dear ImGui v1.91.8` (`imgui_impl_sdl2` + `imgui_impl_sdlrenderer2`)
- **Émulation** : Hôte **Libretro ABI v1** (`dlopen`/`dlsym` POSIX et `LoadLibrary` Windows) sans dépendre de l'interface RetroArch
- **Compilation** : `CMake` + `Ninja` + presets (`CMakePresets.json`)
- **Tests** : `CTest` (4 suites unitaires et d'intégration, incluant un vrai core Libretro de test compilé dynamiquement)

Documentation détaillée :
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- [docs/ROADMAP.md](docs/ROADMAP.md)

---

## Prérequis et compilation

### macOS Apple Silicon (ARM64)

```bash
brew install cmake ninja pkg-config sdl2
cmake --preset macos-arm64-debug
cmake --build build/macos-arm64-debug
ctest --test-dir build/macos-arm64-debug --output-on-failure
```

Lancer l'application :
```bash
./build/macos-arm64-debug/pndx-retro
```

Options CLI utiles :
```bash
./build/macos-arm64-debug/pndx-retro --version
./build/macos-arm64-debug/pndx-retro --diagnostics
```

### Linux (Ubuntu / Xubuntu / Debian x86_64)

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config libsdl2-dev
cmake --preset linux-x86_64-release
cmake --build build/linux-x86_64-release
ctest --test-dir build/linux-x86_64-release --output-on-failure
./build/linux-x86_64-release/pndx-retro
```

---

## État réel des fonctionnalités

| Module / Fonctionnalité | État actuel (v0.1.0) | Détails honnêtes |
| :--- | :---: | :--- |
| Catalogue des 19 systèmes | **Opérationnel** | NES, SNES, GB, GBC, GBA, SMS, Mega Drive, N64, PS1, PS2, Dreamcast, GameCube, Wii, MAME, FBNeo, DOS, ScummVM, C64, Amiga |
| PNDX SMART OPTIMIZER | **Opérationnel** | Sonde CPU/RAM/OS/GPU/Température + profils `ECO`, `BALANCED`, `MAX PERFORMANCE` + matrice de compatibilité matérielle |
| PNDX INPUT DETECTION | **Opérationnel** | Détection USB/Bluetooth SDL2, hotplug, Xbox/PS/Nintendo/Générique, clavier/souris, calibration deadzone, test vibrations |
| Game Library | **Opérationnel** | Scan récursif des dossiers ROM, détection par extension, recherche, filtres, favoris, persistance JSON, export/import sauvegardes |
| BIOS Manager | **Opérationnel** | Vérification locale + calcul SHA-256 réel des fichiers présents vs requis (aucun BIOS fourni) |
| Hôte Libretro (`LibretroHost` / `CoreManager`) | **Fondation validée** | Chargement dynamique `.dylib`/`.so`, inspection des cores installés, exécution frame & save states testés sur core Libretro C ; **runner vidéo/audio plein écran in-app prévu en Phase 3** |
| Téléchargement de jaquettes & mises à jour auto | **Planifié** | Prévu en Phases 3 et 5 (les jaquettes ne sont pas encore récupérées en ligne) |
| Packages `.deb`, AppImage, `.dmg` | **Planifié** | Compilation CI macOS ARM64 & Linux x86_64 active ; installateurs prévus en Phase 5 |

---

## Mentions légales

- PNDX RETRO ne contient, ne télécharge et ne distribue **aucune ROM**, **aucun jeu commercial** et **aucun fichier BIOS propriétaire**.
- Les utilisateurs doivent fournir légalement leurs propres copies de jeux et fichiers BIOS nécessaires à leurs émulateurs/cores.
- Les logos et noms de consoles cités restent la propriété de leurs détenteurs respectifs.
