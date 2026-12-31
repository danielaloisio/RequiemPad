#pragma once
// Synthetic keyboard and mouse via SendInput.
#include <array>
#include <cstdint>

struct Action {
    enum class Kind : uint8_t { None, Key, MouseButton, Wheel, Modifier };
    Kind kind = Kind::None;
    int code = 0; // Key: scancode (| 0x100 if extended). MouseButton: 0..4. Wheel: +1/-1.
};

// Converts an INI name ("Space", "Mouse1", "WheelUp", "Modifier"...). false = unknown name.
bool parseAction(const char* name, Action& out);

class Output {
public:
    void beginFrame();                // clears the desired state
    void want(const Action& a);       // the action must be held this frame
    void commit();                    // sends only the differences
    void pulse(const Action& a);      // mouse wheel
    void moveMouse(int dx, int dy);
    void releaseAll();

private:
    static constexpr int kMouseBase = 0x200;
    static constexpr int kCount = kMouseBase + 5;
    void send(int id, bool down);
    std::array<bool, kCount> want_{};
    std::array<bool, kCount> held_{};
};
