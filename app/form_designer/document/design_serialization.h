#pragma once

#include "design_document.h"
#include "../design_property_map.h"
#include <json.hpp>
#include <easyvrui.h>
#include <string>

class design_serialization
{
    private:
        static void append_json(std::string &result, const nlohmann::json &value, size_t depth);

    public:
        static void validate_property_map(const design_node_t &node);
        static nlohmann::json encode_property(const design_property_value_t &value);
        static std::u32string get_tracking_mode_error(const nlohmann::json &value);
        static design_property_value_t decode_property(const nlohmann::json &value);
        static nlohmann::json encode_tree_node_list(const std::vector<design_tree_node_t> &value);
        static std::vector<design_tree_node_t> decode_tree_node_list(const nlohmann::json &value);
        static nlohmann::json encode_button_list(const std::vector<design_toolbar_button_t> &value);
        static std::vector<design_toolbar_button_t> decode_button_list(const nlohmann::json &value);
        static nlohmann::json encode_column_list(const std::vector<easyvrui::grid_column_t> &value);
        static std::vector<easyvrui::grid_column_t> decode_column_list(const nlohmann::json &value);
        static nlohmann::json encode_row_list(const std::vector<std::vector<easyvrui::grid_value_t>> &value);
        static std::vector<std::vector<easyvrui::grid_value_t>> decode_row_list(const nlohmann::json &value);
        static nlohmann::json encode_node(const design_node_t &node);
        static design_node_t decode_node(const nlohmann::json &value, size_t depth = 0u);
        static std::string format_json(const nlohmann::json &value);
};