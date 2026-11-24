#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

enum class desktop_text_key_t
{
    apps,
    add_app,
    remove_app,
    run_as_administrator,
    administrator_required,
    done,
    application_rejected,
    manifest_unavailable,
    manifest_invalid,
    manifest_launch_missing,
    manifest_already_added,
    refresh,
    online,
    offline,
    unknown,
    empty,
    ready,
    failed,
    unavailable,
    count
};

class desktop_language
{
    private:
        static constexpr std::array<std::string_view, static_cast<std::size_t>(desktop_text_key_t::count)> KEY_LIST{"apps", "add_app", "remove_app", "run_as_administrator", "administrator_required", "done", "application_rejected", "manifest_unavailable", "manifest_invalid", "manifest_launch_missing", "manifest_already_added", "refresh", "online", "offline", "unknown", "empty", "ready", "failed", "unavailable"};
        std::array<std::u32string, static_cast<std::size_t>(desktop_text_key_t::count)> text_list;

        static std::unordered_map<std::string, std::u32string> load_language_file(std::string_view code);

    public:
        desktop_language();
        const std::u32string &get_text(desktop_text_key_t key) const;
};