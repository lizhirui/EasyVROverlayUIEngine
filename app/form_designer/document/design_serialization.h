#pragma once

#include "design_document.h"
#include <easyvrui.h>
#include <string>

class design_serialization
{
    private:
        static void append_json(std::string &result, const easyvrui::json &value, size_t depth);

    public:
        static void validate_property_map(const design_node_t &node);
        static easyvrui::json encode_property(const easyvrui::property_value &value);
        static easyvrui::property_value decode_property(const easyvrui::json &value);
        static easyvrui::json encode_tree_node_list(const std::vector<easyvrui::tree_node_t> &value);
        static std::vector<easyvrui::tree_node_t> decode_tree_node_list(const easyvrui::json &value);
        static easyvrui::json encode_button_list(const std::vector<design_toolbar_button_t> &value);
        static std::vector<design_toolbar_button_t> decode_button_list(const easyvrui::json &value);
        static easyvrui::json encode_column_list(const std::vector<easyvrui::grid_column_t> &value);
        static std::vector<easyvrui::grid_column_t> decode_column_list(const easyvrui::json &value);
        static easyvrui::json encode_row_list(const std::vector<std::vector<easyvrui::grid_value_t>> &value);
        static std::vector<std::vector<easyvrui::grid_value_t>> decode_row_list(const easyvrui::json &value);
        static easyvrui::json encode_node(const design_node_t &node);
        static design_node_t decode_node(const easyvrui::json &value, size_t depth = 0u);
        static std::string format_json(const easyvrui::json &value);
};