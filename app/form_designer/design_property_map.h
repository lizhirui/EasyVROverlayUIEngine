#pragma once

#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <optional>
#include <set>
#include <source_location>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

using design_property_value_t = std::variant<std::monostate, std::u32string, uint32_t, uint64_t, int32_t, int64_t, double, bool, std::vector<uint32_t>, std::vector<uint64_t>, std::vector<int32_t>, std::vector<int64_t>, std::vector<double>, std::vector<std::u32string>, std::list<uint32_t>, std::list<std::u32string>, easyvrui::font_t, easyvrui::rectangle_t, easyvrui::vec3_t, easyvrui::reference_object_t, easyvrui::tab_position_t, std::set<easyvrui::reference_object_t>, easyvrui::grid_selection_mode_t, easyvrui::startup_position_t, std::vector<easyvrui::rich_text_t>, std::optional<easyvrui::datetime_t>>;

class design_property_map
{
    private:
        using map_type = std::unordered_map<std::u32string, design_property_value_t, easyvrui::u32string_hash, std::equal_to<>>;
        map_type value_map;

        [[noreturn]] static void report_type_mismatch(std::u32string_view key, const std::source_location &location);

    public:
        bool contains(std::u32string_view key) const;
        bool is_empty() const;
        size_t get_size() const;
        const design_property_value_t &get_value(std::u32string_view key) const;
        void insert(std::u32string key, design_property_value_t value);
        const map_type &get_item_list() const;
        bool remove(std::u32string_view key);

        template <typename value_type>
        const value_type &get_property(std::u32string_view key) const
        {
            auto value = std::get_if<value_type>(&get_value(key));

            if(!value)
            {
                report_type_mismatch(key, std::source_location::current());
            }

            return *value;
        }
};