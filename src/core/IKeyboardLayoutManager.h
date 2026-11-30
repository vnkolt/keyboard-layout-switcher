#ifndef I_KEYBOARD_LAYOUT_MANAGER_H
#define I_KEYBOARD_LAYOUT_MANAGER_H

#include "inputSource.h"

#include <optional>
#include <string>
#include <vector>

// Desktop-independent interface. Each desktop environment (Cinnamon, GNOME,
// KDE, ...) gets its own backend, because each one owns the layout state.
class IKeyboardLayoutManager
{
public:
    virtual ~IKeyboardLayoutManager() = default;

    virtual bool isConnected() const = 0;

    virtual std::vector<InputSource> getInputSources() = 0;

    virtual bool activate(int index) = 0;

    // Activates the layout after the current one (wrapping around) and
    // returns it, or std::nullopt on failure.
    virtual std::optional<InputSource> switchToNext() = 0;

    // Human-readable description of the last failure.
    virtual const std::string& lastError() const = 0;
};

#endif
