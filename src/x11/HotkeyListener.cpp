#include "HotkeyListener.h"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sstream>
#include <vector>

namespace
{
// Lock-style modifiers that are "on" independently of what the user is
// pressing. X matches grabs on the *exact* modifier state, so we grab every
// combination of them, or the hotkey stops working when NumLock is on.
// (Mod2 is NumLock on virtually every layout; `xmodmap -pm` to check.)
const unsigned int kIgnoredModifiers[] = {
    0, LockMask, Mod2Mask, LockMask | Mod2Mask,
};

// Xlib reports errors asynchronously through a global callback, so we need
// a global flag to learn whether XGrabKey failed.
bool grabFailed = false;

int onGrabError(Display*, XErrorEvent* event)
{
    if (event->error_code == BadAccess)
    {
        grabFailed = true;
    }
    return 0;
}

std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}
} // namespace

std::optional<Hotkey> parseHotkey(const std::string& text, std::string& error)
{
    std::vector<std::string> parts;
    std::stringstream stream(text);
    for (std::string part; std::getline(stream, part, '+');)
    {
        parts.push_back(part);
    }
    if (parts.empty() || parts.back().empty())
    {
        error = "hotkey must end with a key, e.g. Super+space";
        return std::nullopt;
    }

    Hotkey hotkey{NoSymbol, 0};
    for (std::size_t i = 0; i + 1 < parts.size(); ++i)
    {
        const std::string mod = toLower(parts[i]);
        if (mod == "ctrl" || mod == "control" || mod == "primary")
            hotkey.modifiers |= ControlMask;
        else if (mod == "shift")
            hotkey.modifiers |= ShiftMask;
        else if (mod == "alt" || mod == "mod1")
            hotkey.modifiers |= Mod1Mask;
        else if (mod == "super" || mod == "win" || mod == "mod4")
            hotkey.modifiers |= Mod4Mask;
        else
        {
            error = "unknown modifier '" + parts[i] + "'";
            return std::nullopt;
        }
    }

    hotkey.keysym = XStringToKeysym(parts.back().c_str());
    if (hotkey.keysym == NoSymbol)
    {
        error = "unknown key '" + parts.back() + "' (use X keysym names "
                "like space, k, F12, Caps_Lock)";
        return std::nullopt;
    }
    return hotkey;
}

HotkeyListener::~HotkeyListener()
{
    if (display_)
    {
        ungrab();
        XCloseDisplay(display_);
    }
}

void HotkeyListener::ungrab()
{
    for (unsigned int extra : kIgnoredModifiers)
    {
        XUngrabKey(display_, keycode_, modifiers_ | extra, root_);
    }
    XSync(display_, False);
}

bool HotkeyListener::start(const Hotkey& hotkey, std::string& error)
{
    display_ = XOpenDisplay(nullptr);
    if (!display_)
    {
        error = "cannot open X display (is $DISPLAY set? Wayland is not "
                "supported)";
        return false;
    }
    root_ = DefaultRootWindow(display_);
    modifiers_ = hotkey.modifiers;
    keycode_ = XKeysymToKeycode(display_, hotkey.keysym);
    if (keycode_ == 0)
    {
        error = "this key does not exist on the current keyboard";
        return false;
    }

    // Holding a key normally produces Release/Press/Release/Press... pairs.
    // With "detectable auto-repeat" we only get repeated Press events, so we
    // can tell a real new press from a held key.
    XkbSetDetectableAutoRepeat(display_, True, nullptr);

    // XGrabKey always returns 1; a conflict (another program already owns
    // the combo) arrives later as a BadAccess error. XSync forces the round
    // trip so the error handler runs before we check the flag.
    // Caveat: Cinnamon's window manager (Muffin) grabs its shortcuts via
    // XInput2, which does NOT conflict with core grabs, so a combo bound in
    // Cinnamon's own Shortcuts settings won't be detected here.
    XSync(display_, False);
    grabFailed = false;
    XErrorHandler previous = XSetErrorHandler(onGrabError);
    for (unsigned int extra : kIgnoredModifiers)
    {
        XGrabKey(display_, keycode_, modifiers_ | extra, root_, False,
                 GrabModeAsync, GrabModeAsync);
    }
    XSync(display_, False);
    XSetErrorHandler(previous);

    if (grabFailed)
    {
        ungrab();
        error = "hotkey is already grabbed by another X client "
                "(another instance, xbindkeys, ...)";
        return false;
    }
    return true;
}

bool HotkeyListener::run(const std::function<void()>& onPress,
                         const volatile std::sig_atomic_t& running,
                         std::string& error)
{
    // Classic race: if a signal arrives after we check `running` but before
    // we go to sleep in poll(), we'd sleep forever. Fix: keep SIGINT/SIGTERM
    // blocked, and let ppoll() unblock them atomically only while sleeping.
    sigset_t blocked;
    sigset_t original;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGINT);
    sigaddset(&blocked, SIGTERM);
    sigprocmask(SIG_BLOCK, &blocked, &original);

    bool ok = true;
    bool keyDown = false;
    pollfd fd{ConnectionNumber(display_), POLLIN, 0};

    while (running)
    {
        // Drain everything Xlib has already read/buffered first: poll() only
        // sees data still in the socket.
        while (XPending(display_) > 0)
        {
            XEvent event;
            XNextEvent(display_, &event);
            if (event.xkey.keycode != keycode_)
            {
                continue;
            }
            if (event.type == KeyPress && !keyDown)
            {
                keyDown = true;
                onPress();
            }
            else if (event.type == KeyRelease)
            {
                keyDown = false;
            }
        }

        if (ppoll(&fd, 1, nullptr, &original) < 0 && errno != EINTR)
        {
            error = std::string("poll failed: ") + std::strerror(errno);
            ok = false;
            break;
        }
    }

    sigprocmask(SIG_SETMASK, &original, nullptr);
    return ok;
}
