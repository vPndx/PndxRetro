# Feuille de route — PNDX RETRO

## Phase 1 — Analyse (Terminée)
- Audit matériel MacBook Air Apple M1 (ARM64, macOS, 8 Go RAM) et profil de référence Linux Acer Aspire 3 (AMD A9-9420, Xubuntu x86_64).
- Choix de l'architecture C++20 + CMake + SDL2 + Dear ImGui + ABI Libretro v1.

## Phase 2 — Fondations (Terminée — v0.1.0)
- Build system CMake + Ninja + `CMakePresets.json` (macOS ARM64 & Linux x86_64).
- Logger thread-safe, gestion des chemins multiplateformes, configuration JSON.
- Interface complète PNDX RETRO avec les 7 vues reliées aux modules réels.
- Suite de tests automatisés `CTest` (incluant un core Libretro de test en C).
- Pipeline GitHub Actions (`macos-14` ARM64 et `ubuntu-24.04` x86_64).

## Phase 3 — Fonctionnalités d'émulation avancées (En cours / Prochaine étape)
- [x] Catalogue des 19 systèmes, scan Game Library, BIOS Manager SHA-256, PNDX INPUT DETECTION, inspection de cores Libretro.
- [ ] Boucle d'exécution temps réel in-app (rendu texture `SDL_Texture` + sortie audio `SDL_AudioDeviceID` + forwarding complet des entrées manette/clavier vers `retro_input_state_t`).
- [ ] Sauvegardes rapides (Save States avec vignettes) et menu overlay en jeu (Pause, Reset, Screenshot, Fast-Forward).
- [ ] Remapping interactif touche par touche et profils par console.
- [ ] Gestionnaire de jaquettes locales (et scraper optionnel non intrusif).

## Phase 4 — Optimisation matérielle avancée
- [ ] Benchmarks temps réel et calibration auto sur l'Acer Aspire 3 (AMD A9-9420 / Radeon R5 sous Xubuntu).
- [ ] Profils d'optimisation spécialisés par core (N64, PS1, Dreamcast, Dolphin, PCSX2).
- [ ] Shaders légers GLSL/Metal optimisés GPU intégrés.

## Phase 5 — Distribution & V1.0
- [ ] Bundle macOS `.app` signé/installable (`.dmg`).
- [ ] Paquet `.deb` Ubuntu/Xubuntu/Debian et `AppImage` x86_64.
- [ ] Support natif Windows x86_64 (MSVC / MinGW).
- [ ] Publication de la première release V1.0 sur GitHub.
