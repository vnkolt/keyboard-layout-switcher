#include "CinnamonLayoutManager.h"

namespace
{
constexpr const char* kBusName = "org.Cinnamon";
constexpr const char* kObjectPath = "/org/Cinnamon";
constexpr const char* kInterface = "org.Cinnamon";
constexpr int kTimeoutMs = 2000;

// Signature of one entry returned by org.Cinnamon.GetInputSources.
// Discover it yourself with:
//   gdbus introspect --session --dest org.Cinnamon --object-path /org/Cinnamon
// Fields: type, id, index, display name, short name, 5 more strings we
// don't need, duplicate id, active.
constexpr const char* kSourceFormat = "(&s&si&s&s&s&s&s&s&sib)";
} // namespace

CinnamonLayoutManager::CinnamonLayoutManager()
{
    GError* error = nullptr;
    bus_ = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
    if (!bus_)
    {
        lastError_ = error->message;
        g_error_free(error);
    }
}

CinnamonLayoutManager::~CinnamonLayoutManager()
{
    g_clear_object(&bus_);
}

bool CinnamonLayoutManager::isConnected() const
{
    return bus_ != nullptr;
}

const std::string& CinnamonLayoutManager::lastError() const
{
    return lastError_;
}

GVariant* CinnamonLayoutManager::call(const char* method, GVariant* parameters,
                                      const GVariantType* replyType)
{
    if (!bus_)
    {
        return nullptr;
    }

    GError* error = nullptr;
    GVariant* reply = g_dbus_connection_call_sync(
        bus_, kBusName, kObjectPath, kInterface, method, parameters,
        replyType, G_DBUS_CALL_FLAGS_NONE, kTimeoutMs, nullptr, &error);
    if (!reply)
    {
        lastError_ = error->message;
        g_error_free(error);
    }
    return reply;
}

std::vector<InputSource> CinnamonLayoutManager::getInputSources()
{
    std::vector<InputSource> result;

    GVariant* reply = call("GetInputSources", nullptr,
                           G_VARIANT_TYPE("(a(ssisssssssib))"));
    if (!reply)
    {
        return result;
    }

    GVariant* array = g_variant_get_child_value(reply, 0);
    GVariantIter iter;
    g_variant_iter_init(&iter, array);

    GVariant* entry = nullptr;
    while ((entry = g_variant_iter_next_value(&iter)))
    {
        const gchar* id = nullptr;
        const gchar* name = nullptr;
        const gchar* shortName = nullptr;
        gint32 index = 0;
        gboolean active = FALSE;

        // nullptr = "skip this field". The &s strings point into `entry`,
        // so copy them before unref'ing it.
        g_variant_get(entry, kSourceFormat,
                      nullptr, &id, &index, &name, &shortName,
                      nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, &active);

        result.push_back({index, id, name, shortName, active != FALSE});
        g_variant_unref(entry);
    }

    g_variant_unref(array);
    g_variant_unref(reply);
    return result;
}

bool CinnamonLayoutManager::activate(int index)
{
    GVariant* reply = call("ActivateInputSourceIndex",
                           g_variant_new("(i)", index), nullptr);
    if (!reply)
    {
        return false;
    }
    g_variant_unref(reply);
    return true;
}

std::optional<InputSource> CinnamonLayoutManager::switchToNext()
{
    const std::vector<InputSource> sources = getInputSources();
    if (sources.empty())
    {
        if (lastError_.empty())
        {
            lastError_ = "no keyboard layouts configured";
        }
        return std::nullopt;
    }

    std::size_t current = 0;
    for (std::size_t i = 0; i < sources.size(); ++i)
    {
        if (sources[i].active)
        {
            current = i;
            break;
        }
    }

    const InputSource& next = sources[(current + 1) % sources.size()];
    if (!activate(next.index))
    {
        return std::nullopt;
    }
    return next;
}
