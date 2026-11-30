#ifndef HOTKEY_LISTENER_H
#define HOTKEY_LISTENER_H

#include <csignal>
#include <functional>
#include <optional>
#include <string>

// Forward declaration so this header doesn't drag in <X11/Xlib.h>, whose
// macros (None, Bool, Status, Success, ...) tend to collide with other code.
struct _XDisplay;

struct Hotkey
{
    unsigned long keysym;   // X KeySym, e.g. XK_space
    unsigned int modifiers; // ControlMask | Mod4Mask | ...
};

// Parses "Super+space", "Ctrl+Alt+k", "Shift+F12", ...
// Modifier names are case-insensitive; the key is an X keysym name
// (see /usr/include/X11/keysymdef.h, drop the "XK_" prefix).
std::optional<Hotkey> parseHotkey(const std::string& text, std::string& error);

// Grabs a global hotkey on the X root window and reports presses.
class HotkeyListener
{
public:
    HotkeyListener() = default;
    ~HotkeyListener();

    HotkeyListener(const HotkeyListener&) = delete;
    HotkeyListener& operator=(const HotkeyListener&) = delete;

    bool start(const Hotkey& hotkey, std::string& error);

    // Blocks, calling onPress() once per key press (auto-repeat is ignored),
    // until `running` becomes 0. SIGINT/SIGTERM are handled race-free.
    bool run(const std::function<void()>& onPress,
             const volatile std::sig_atomic_t& running, std::string& error);

private:
    void ungrab();

    _XDisplay* display_ = nullptr;
    unsigned long root_ = 0;
    unsigned int keycode_ = 0;
    unsigned int modifiers_ = 0;
};

#endif
