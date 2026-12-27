#include "input/InputManager.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace pndx::input {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string guidToString(SDL_JoystickGUID guid) {
    char buf[64]{};
    SDL_JoystickGetGUIDString(guid, buf, sizeof(buf));
    return std::string(buf);
}

} // namespace

InputManager::~InputManager() {
    shutdown();
}

void InputManager::initialize(const std::string& profilesFilePath) {
    profilesFilePath_ = profilesFilePath;
    loadProfiles();

    if ((SDL_WasInit(SDL_INIT_GAMECONTROLLER) & SDL_INIT_GAMECONTROLLER) == 0) {
        SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC);
    }

    const int numJoysticks = SDL_NumJoysticks();
    for (int i = 0; i < numJoysticks; ++i) {
        if (SDL_IsGameController(i)) {
            addControllerByDeviceIndex(i);
        }
    }
}

void InputManager::shutdown() {
    for (auto& rec : handles_) {
        if (rec.handle) {
            SDL_GameControllerClose(rec.handle);
        }
    }
    handles_.clear();
    controllers_.clear();
}

void InputManager::handleSdlEvent(const SDL_Event& event) {
    if (event.type == SDL_CONTROLLERDEVICEADDED) {
        addControllerByDeviceIndex(event.cdevice.which);
    } else if (event.type == SDL_CONTROLLERDEVICEREMOVED) {
        removeControllerByInstanceId(event.cdevice.which);
    }
}

void InputManager::poll() {
    for (size_t i = 0; i < handles_.size() && i < controllers_.size(); ++i) {
        SDL_GameController* gc = handles_[i].handle;
        if (!gc) continue;

        auto& st = controllers_[i];
        const float dz = st.deadzone;

        st.leftX = applyDeadzone(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX), dz);
        st.leftY = applyDeadzone(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY), dz);
        st.rightX = applyDeadzone(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_RIGHTX), dz);
        st.rightY = applyDeadzone(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_RIGHTY), dz);

        st.triggerLeft = static_cast<float>(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT)) / 32767.0f;
        st.triggerRight = static_cast<float>(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) / 32767.0f;

        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b) {
            st.buttons[static_cast<size_t>(b)] =
                (SDL_GameControllerGetButton(gc, static_cast<SDL_GameControllerButton>(b)) == 1);
        }
    }
}

bool InputManager::triggerRumble(SDL_JoystickID id, float lowFreq, float highFreq, uint32_t durationMs) {
    for (const auto& rec : handles_) {
        if (rec.instanceId == id && rec.handle) {
            const Uint16 low = static_cast<Uint16>(std::clamp(lowFreq, 0.0f, 1.0f) * 65535.0f);
            const Uint16 high = static_cast<Uint16>(std::clamp(highFreq, 0.0f, 1.0f) * 65535.0f);
            return SDL_GameControllerRumble(rec.handle, low, high, durationMs) == 0;
        }
    }
    return false;
}

void InputManager::setGlobalDeadzone(float deadzone) {
    globalDeadzone_ = std::clamp(deadzone, 0.0f, 0.5f);
    for (auto& st : controllers_) {
        st.deadzone = globalDeadzone_;
        deadzoneByGuid_[st.guid] = globalDeadzone_;
    }
}

bool InputManager::saveProfiles() const {
    if (profilesFilePath_.empty()) {
        return false;
    }
    try {
        std::error_code ec;
        fs::path target(profilesFilePath_);
        if (target.has_parent_path()) {
            fs::create_directories(target.parent_path(), ec);
        }

        nlohmann::json profiles = nlohmann::json::object();
        for (const auto& [guid, dz] : deadzoneByGuid_) {
            profiles[guid] = {{"deadzone", dz}};
        }

        nlohmann::json root{
            {"globalDeadzone", globalDeadzone_},
            {"profiles", profiles}
        };

        std::ofstream out(target);
        if (!out.is_open()) return false;
        out << root.dump(2) << '\n';
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool InputManager::loadProfiles() {
    std::error_code ec;
    if (profilesFilePath_.empty() || !fs::exists(profilesFilePath_, ec)) {
        return false;
    }
    try {
        std::ifstream in(profilesFilePath_);
        if (!in.is_open()) return false;
        nlohmann::json j;
        in >> j;
        if (j.contains("globalDeadzone") && j["globalDeadzone"].is_number()) {
            globalDeadzone_ = std::clamp(j["globalDeadzone"].get<float>(), 0.0f, 0.5f);
        }
        if (j.contains("profiles") && j["profiles"].is_object()) {
            for (auto it = j["profiles"].begin(); it != j["profiles"].end(); ++it) {
                if (it.value().contains("deadzone") && it.value()["deadzone"].is_number()) {
                    deadzoneByGuid_[it.key()] = std::clamp(it.value()["deadzone"].get<float>(), 0.0f, 0.5f);
                }
            }
        }
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

std::string InputManager::detectBrand(const std::string& controllerName, SDL_GameController* controller) {
    if (controller) {
        switch (SDL_GameControllerGetType(controller)) {
            case SDL_CONTROLLER_TYPE_XBOX360:
            case SDL_CONTROLLER_TYPE_XBOXONE:
                return "Xbox";
            case SDL_CONTROLLER_TYPE_PS3:
            case SDL_CONTROLLER_TYPE_PS4:
            case SDL_CONTROLLER_TYPE_PS5:
                return "PlayStation";
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
                return "Nintendo";
            default:
                break;
        }
    }
    const std::string lower = toLowerAscii(controllerName);
    if (lower.find("xbox") != std::string::npos || lower.find("xinput") != std::string::npos) {
        return "Xbox";
    }
    if (lower.find("dualsense") != std::string::npos || lower.find("dualshock") != std::string::npos ||
        lower.find("playstation") != std::string::npos || lower.find("ps4") != std::string::npos ||
        lower.find("ps5") != std::string::npos) {
        return "PlayStation";
    }
    if (lower.find("nintendo") != std::string::npos || lower.find("switch") != std::string::npos ||
        lower.find("pro controller") != std::string::npos || lower.find("joy-con") != std::string::npos) {
        return "Nintendo";
    }
    return "Generique";
}

void InputManager::addControllerByDeviceIndex(int deviceIndex) {
    if (!SDL_IsGameController(deviceIndex)) {
        return;
    }
    SDL_GameController* gc = SDL_GameControllerOpen(deviceIndex);
    if (!gc) {
        return;
    }
    SDL_Joystick* joy = SDL_GameControllerGetJoystick(gc);
    const SDL_JoystickID instId = SDL_JoystickInstanceID(joy);

    for (const auto& rec : handles_) {
        if (rec.instanceId == instId) {
            SDL_GameControllerClose(gc);
            return;
        }
    }

    ControllerState st;
    st.instanceId = instId;
    st.name = SDL_GameControllerName(gc) ? SDL_GameControllerName(gc) : "Manette";
    st.guid = guidToString(SDL_JoystickGetGUID(joy));
    st.brand = detectBrand(st.name, gc);
    st.hasRumble = (SDL_GameControllerHasRumble(gc) == SDL_TRUE);
    st.deadzone = deadzoneByGuid_.count(st.guid) ? deadzoneByGuid_[st.guid] : globalDeadzone_;

    handles_.push_back({gc, instId});
    controllers_.push_back(st);

    core::Logger::instance().info(
        "Input",
        "Manette connectee: " + st.name + " (" + st.brand + ", GUID=" + st.guid + ")"
    );
}

void InputManager::removeControllerByInstanceId(SDL_JoystickID id) {
    for (size_t i = 0; i < handles_.size(); ++i) {
        if (handles_[i].instanceId == id) {
            if (handles_[i].handle) {
                SDL_GameControllerClose(handles_[i].handle);
            }
            core::Logger::instance().info(
                "Input",
                "Manette deconnectee: " + controllers_[i].name
            );
            handles_.erase(handles_.begin() + static_cast<ptrdiff_t>(i));
            controllers_.erase(controllers_.begin() + static_cast<ptrdiff_t>(i));
            return;
        }
    }
}

float InputManager::applyDeadzone(Sint16 rawValue, float deadzone) const {
    const float normalized = static_cast<float>(rawValue) / 32767.0f;
    if (std::fabs(normalized) < deadzone) {
        return 0.0f;
    }
    return std::clamp(normalized, -1.0f, 1.0f);
}

} // namespace pndx::input
