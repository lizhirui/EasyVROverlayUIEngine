#pragma once

#include "design_document.h"
#include "easyvr/common/value.h"
#include <string>

class design_serialization
{
    private:
        static void append_json(std::string &result, const easyvr::json &value, size_t depth);

    public:
        static easyvr::json encode_property(const easyvr::property_value &value);
        static easyvr::property_value decode_property(const easyvr::json &value);
        static easyvr::json encode_tree_node_list(const std::vector<easyvr::tree_node_t> &value);
        static std::vector<easyvr::tree_node_t> decode_tree_node_list(const easyvr::json &value);
        static easyvr::json encode_button_list(const std::vector<design_toolbar_button_t> &value);
        static std::vector<design_toolbar_button_t> decode_button_list(const easyvr::json &value);
        static easyvr::json encode_column_list(const std::vector<easyvr::grid_column_t> &value);
        static std::vector<easyvr::grid_column_t> decode_column_list(const easyvr::json &value);
        static easyvr::json encode_row_list(const std::vector<std::vector<easyvr::grid_value_t>> &value);
        static std::vector<std::vector<easyvr::grid_value_t>> decode_row_list(const easyvr::json &value);
        static easyvr::json encode_node(const design_node_t &node);
        static design_node_t decode_node(const easyvr::json &value, size_t depth = 0u);
        static std::string format_json(const easyvr::json &value);
};