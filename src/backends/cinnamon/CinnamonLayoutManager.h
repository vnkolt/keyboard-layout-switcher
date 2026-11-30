#ifndef CINNAMON_LAYOUT_MANAGER_H
#define CINNAMON_LAYOUT_MANAGER_H

#include "../../core/IKeyboardLayoutManager.h"

#include <gio/gio.h>

// Talks to Cinnamon over D-Bus (org.Cinnamon on the session bus).
//
// Why not XkbLockGroup() or GSettings? Since Cinnamon 6.x the shell owns the
// layout state: it reverts raw XKB group changes within milliseconds, and it
// does not watch the "current" GSettings key. Asking Cinnamon itself is the
// only way that sticks and keeps the panel indicator in sync.
class CinnamonLayoutManager : public IKeyboardLayoutManager
{
public:
    CinnamonLayoutManager();
    ~CinnamonLayoutManager() override;

    CinnamonLayoutManager(const CinnamonLayoutManager&) = delete;
    CinnamonLayoutManager& operator=(const CinnamonLayoutManager&) = delete;

    bool isConnected() const override;
    std::vector<InputSource> getInputSources() override;
    bool activate(int index) override;
    std::optional<InputSource> switchToNext() override;
    const std::string& lastError() const override;

private:
    // Synchronous method call; returns a new reference or nullptr (and sets
    // lastError_). The caller must g_variant_unref() the result.
    GVariant* call(const char* method, GVariant* parameters,
                   const GVariantType* replyType);

    GDBusConnection* bus_ = nullptr;
    std::string lastError_;
};

#endif
