# Architecture technique — PNDX RETRO

## 1. Choix de la pile graphique : SDL2 + Dear ImGui (`SDL_Renderer`)

Avant d'arrêter l'architecture, plusieurs piles ont été évaluées vis-à-vis des deux machines cibles (MacBook Air Apple M1 ARM64 et Acer Aspire 3 AMD A9-9420 / Radeon R5 / 8 Go RAM sous Xubuntu XFCE) :

| Critère | **SDL2 + Dear ImGui (Retenu)** | Qt 6 (Widgets / QML) | SDL3 (actuel) |
| :--- | :--- | :--- | :--- |
| Disponibilité apt Xubuntu/Debian | Native (`libsdl2-dev`) | Lourde (SDK > 1,5 Go) | Absente des dépôts LTS anciens |
| Accélération macOS | **Metal** natif via `SDL_Renderer` | Metal / OpenGL | Metal |
| Accélération Radeon R5 Linux | OpenGL Mesa + fallback software | OpenGL / RHI | OpenGL / Vulkan |
| Empreinte RAM au repos | ~20–30 Mo | ~120–250 Mo | ~25–35 Mo |
| Boucle d'émulation + manettes | Unifiée dans la même boucle SDL | Double boucle d'événements | Unifiée |
| Compatibilité matériel modeste | Excellente (rendu 60 FPS léger) | Plus lourde (QML/Chromium) | Bonne |

`SDL2` + `Dear ImGui` permet en outre de piloter toute l'interface à la **souris, au clavier et à la manette** (`ImGuiConfigFlags_NavEnableGamepad`) sans dépendance lourde.

---

## 2. Organisation modulaire

```text
src/
├── app/
│   ├── Application.hpp/.cpp   # Cycle de vie SDL2/ImGui, CLI (--version, --diagnostics, --smoke-ui)
│   └── Paths.hpp/.cpp         # Chemins natifs macOS (Application Support), Linux (XDG), Windows (APPDATA)
├── core/
│   ├── Logger.hpp/.cpp        # Journalisation thread-safe (fichier + buffer mémoire UI)
│   ├── Config.hpp/.cpp        # Persistance JSON atomique des préférences utilisateur
│   └── SystemCatalog.hpp/.cpp # Référentiel des 19 consoles, extensions, cores recommandés et métadonnées BIOS
├── emulation/
│   ├── LibretroTypes.hpp      # ABI C Libretro v1 autonome (sans code RetroArch)
│   ├── LibretroHost.hpp/.cpp  # Chargeur dynamique de cores (.dylib/.so/.dll) + callbacks vidéo/audio/input/states
│   └── CoreManager.hpp/.cpp   # Découverte et inspection réelle des cores Libretro installés localement
├── library/
│   ├── GameEntry.hpp          # Modèle d'entrée de jeu (métadonnées, favoris, historique)
│   └── GameLibrary.hpp/.cpp   # Scan de ROMs, recherche/filtres, persistance JSON, export/import sauvegardes
├── bios/
│   ├── Sha256.hpp/.cpp        # Implémentation SHA-256 pure C++20 (sans dépendance externe)
│   └── BiosManager.hpp/.cpp   # Audit et vérification SHA-256 du répertoire BIOS local
├── input/
│   └── InputManager.hpp/.cpp  # PNDX INPUT DETECTION (SDL2 GameController, hotplug, calibration, rumble)
├── optimizer/
│   ├── HardwareProbe.hpp/.cpp # Sonde CPU/RAM/OS/GPU/Température (sysctl macOS, /proc & /sys Linux)
│   └── SmartOptimizer.hpp/.cpp# PNDX SMART OPTIMIZER (profils ECO / BALANCED / MAX PERFORMANCE + compatibilité)
└── ui/
    ├── Theme.hpp/.cpp         # Identité visuelle PNDX RETRO + chargement police Accent/UTF-8
    └── MainUI.hpp/.cpp        # 7 sections : HOME, GAME LIBRARY, SYSTEMS, CONTROLLERS, BIOS, PERFORMANCE, SETTINGS
```

---

## 3. Hôte Libretro sans dépendance RetroArch

`LibretroHost` implémente l'ABI C `RETRO_API_VERSION = 1` directement sur les appels dynamiques OS (`dlopen`/`dlsym` sur macOS/Linux, `LoadLibrary`/`GetProcAddress` sur Windows).
Chaque core installé dans le répertoire des cores est inspecté via `retro_get_system_info` pour connaître son nom réel, sa version et ses extensions acceptées.

---

## 4. PNDX SMART OPTIMIZER

Le profil matériel est calculé à partir de la sonde système (`HardwareProbe`) :
- **`HardwareTier::Low`** (ex. AMD A9-9420 : 2 cœurs, fréquence modeste) : désactive automatiquement les shaders lourds et le *run-ahead* (`0` frame), active le `frameSkip` adaptatif en mode `ECO`, privilégie une latence audio sûre (`64 ms`) afin d'éviter les craquements audio.
- **`HardwareTier::Mid`** (4 cœurs / GPU intégré récent) : active `BALANCED` avec résolution 1x–2x selon le système et shaders légers optionnels.
- **`HardwareTier::High`** (ex. Apple Silicon M1/M2/M3/M4, ≥ 8 cœurs) : autorise la montée en résolution interne (2x en `BALANCED`, 3x en `MAX_PERFORMANCE`), shaders et `runAheadFrames = 1` lorsque stable.

---

## 5. PNDX INPUT DETECTION

S'appuie sur l'API `SDL_GameController` (qui exploite nativement `IOKit`/GCController sur macOS et `evdev`/HID sur Linux) :
- Hotplug à chaud sans redémarrage (`SDL_CONTROLLERDEVICEADDED` / `SDL_CONTROLLERDEVICEREMOVED`).
- Identification du constructeur (`Xbox`, `PlayStation`, `Nintendo`, `Generic`).
- Zone morte (`deadzone`) configurable et sauvegardée par contrôleur dans `controllers.json`.
- Test de vibration (`SDL_GameControllerRumble`) lorsque le contrôleur matériel le supporte.
