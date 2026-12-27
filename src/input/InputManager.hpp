#pragma once

#include <SDL.h>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace pndx::input {

struct ControllerState {
    SDL_JoystickID instanceId = -1;
    std::string name;
    std::string guid;
    std::string brand; // Xbox, PlayStation, Nintendo, Generic
    bool hasRumble = false;
    float deadzone = 0.15f;

    // Normalized axes [-1.0, 1.0]
    float leftX = 0.0f;
    float leftY = 0.0f;
    float rightX = 0.0f;
    float rightY = 0.0f;
    float triggerLeft = 0.0f;
    float triggerRight = 0.0f;

    std::array<bool, SDL_CONTROLLER_BUTTON_MAX> buttons{};
};

/**
 * @brief PNDX INPUT DETECTION: SDL2 GameController hotplug, branding detection, calibration & rumble.
 */
class InputManager {
public:
    InputManager() = default;
    ~InputManager();

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    void initialize(const std::string& profilesFilePath = "");
    void shutdown();

    void handleSdlEvent(const SDL_Event& event);
    void poll();

    bool triggerRumble(SDL_JoystickID id, float lowFreq = 0.6f, float highFreq = 0.6f, uint32_t durationMs = 250);
    void setGlobalDeadzone(float deadzone);
    float globalDeadzone() const { return globalDeadzone_; }

    bool saveProfiles() const;
    bool loadProfiles();

    const std::vector<ControllerState>& controllers() const { return controllers_; }
    size_t connectedCount() const { return controllers_.size(); }

    static std::string detectBrand(const std::string& controllerName, SDL_GameController* controller);

private:
    void addControllerByDeviceIndex(int deviceIndex);
    void removeControllerByInstanceId(SDL_JoystickID id);
    float applyDeadzone(Sint16 rawValue, float deadzone) const;

    struct HandleRecord {
        SDL_GameController* handle = nullptr;
        SDL_JoystickID instanceId = -1;
    };

    std::string profilesFilePath_;
    float globalDeadzone_ = 0.15f;
    std::vector<HandleRecord> handles_;
    std::vector<ControllerState> controllers_;
    std::unordered_map<std::string, float> deadzoneByGuid_;
};

} // namespace pndx::input
