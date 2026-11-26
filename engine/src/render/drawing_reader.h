#pragma once

#include "command/drawing_command.h"
#include "common/value.h"
#include <json.hpp>
#include <string>
#include <string_view>

class drawing_reader
{
    private:
        enum class command_type_t
        {
            fill_rectangle,
            outline_rectangle,
            draw_line,
            draw_text,
            draw_rich_text,
            push_clip,
            pop_clip,
            fill_ellipse,
            outline_ellipse,
            fill_rounded_rectangle,
            outline_rounded_rectangle,
            draw_image,
            draw_screen,
            fill_path,
            outline_path
        };

        static const nlohmann::json &get_field(const nlohmann::json &value, std::string_view field);
        static const std::string &read_text(const nlohmann::json &value, std::string_view field);
        static bool read_boolean(const nlohmann::json &value, std::string_view field);
        static double read_coordinate(const nlohmann::json &value, std::string_view field);
        static double read_radius(const nlohmann::json &value, std::string_view field);
        static double read_thickness(const nlohmann::json &value);
        static uint32_t read_color(const nlohmann::json &value, std::string_view field = "color");
        static drawing_rectangle_t read_rectangle(const nlohmann::json &value);
        static drawing_ellipse_t read_ellipse(const nlohmann::json &value);
        static font_t read_font(const nlohmann::json &value);
        static std::vector<rich_text_t> read_rich_text_list(const nlohmann::json &value);
        static drawing_path_t read_path(const nlohmann::json &value);

    public:
        static drawing_command_list decode(const nlohmann::json &command_list);
};