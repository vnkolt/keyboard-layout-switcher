#include "backends/cinnamon/CinnamonLayoutManager.h"
#include "x11/HotkeyListener.h"

#include <csignal>
#include <cstdlib>
#include <getopt.h>
#include <iostream>
#include <string>

namespace
{
constexpr const char* kDefaultHotkey = "Super+space";

volatile std::sig_atomic_t running = 1;

void handleSignal(int)
{
    running = 0;
}

void printUsage(const char* program)
{
    std::cout
        << "Usage: " << program << " [OPTION]\n"
        << "Cycle keyboard layouts with a global hotkey (Cinnamon, X11).\n\n"
        << "  -k, --hotkey COMBO  listen for COMBO (default: "
        << kDefaultHotkey << ")\n"
        << "  -q, --quiet         suppress informational output while listening\n"
        << "  -n, --next          switch to the next layout once and exit\n"
        << "  -l, --list          list layouts and exit\n"
        << "  -h, --help          show this help\n\n"
        << "COMBO examples: Super+space, Ctrl+Alt+k, Shift+F12\n";
}

int listLayouts(IKeyboardLayoutManager& manager)
{
    const auto sources = manager.getInputSources();
    if (sources.empty())
    {
        std::cerr << "Error: " << manager.lastError() << '\n';
        return EXIT_FAILURE;
    }
    for (const InputSource& source : sources)
    {
        std::cout << (source.active ? "* " : "  ") << source.index << ": "
                  << source.name << " (" << source.id << ")\n";
    }
    return EXIT_SUCCESS;
}

int switchOnce(IKeyboardLayoutManager& manager)
{
    const auto next = manager.switchToNext();
    if (!next)
    {
        std::cerr << "Error: " << manager.lastError() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << next->name << '\n';
    return EXIT_SUCCESS;
}

int listen(IKeyboardLayoutManager& manager, const std::string& hotkeyText,
           bool quiet)
{
    std::string error;
    const auto hotkey = parseHotkey(hotkeyText, error);
    if (!hotkey)
    {
        std::cerr << "Error: " << error << '\n';
        return EXIT_FAILURE;
    }

    HotkeyListener listener;
    if (!listener.start(*hotkey, error))
    {
        std::cerr << "Error: " << hotkeyText << ": " << error << '\n';
        return EXIT_FAILURE;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    if (!quiet)
    {
        std::cout << "Listening for " << hotkeyText << " (Ctrl+C to quit)"
                  << std::endl;
    }

    const bool ok = listener.run(
        [&manager, quiet] {
            if (const auto next = manager.switchToNext())
            {
                if (!quiet)
                    std::cout << "-> " << next->name << std::endl;
            }
            else
                std::cerr << "Error: " << manager.lastError() << std::endl;
        },
        running, error);

    if (!ok)
    {
        std::cerr << "Error: " << error << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
} // namespace

int main(int argc, char** argv)
{
    enum class Mode { Listen, Next, List };
    Mode mode = Mode::Listen;
    std::string hotkey = kDefaultHotkey;
    bool quiet = false;

    const option longOptions[] = {
        {"hotkey", required_argument, nullptr, 'k'},
        {"quiet", no_argument, nullptr, 'q'},
        {"next", no_argument, nullptr, 'n'},
        {"list", no_argument, nullptr, 'l'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "k:qnlh", longOptions, nullptr)) != -1)
    {
        switch (opt)
        {
        case 'k': hotkey = optarg; break;
        case 'q': quiet = true; break;
        case 'n': mode = Mode::Next; break;
        case 'l': mode = Mode::List; break;
        case 'h': printUsage(argv[0]); return EXIT_SUCCESS;
        default: printUsage(argv[0]); return EXIT_FAILURE;
        }
    }
    if (optind != argc)
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }

    CinnamonLayoutManager manager;
    if (!manager.isConnected())
    {
        std::cerr << "Error: cannot connect to the session bus: "
                  << manager.lastError() << '\n';
        return EXIT_FAILURE;
    }

    switch (mode)
    {
    case Mode::List: return listLayouts(manager);
    case Mode::Next: return switchOnce(manager);
    case Mode::Listen: break;
    }
    return listen(manager, hotkey, quiet);
}
