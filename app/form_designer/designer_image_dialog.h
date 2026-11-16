#pragma once

#include "designer_image_dialog_ui.h"
#include "designer_language.h"
#include <easyvrui.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace easyvrui
{
    class button;
    class image;
    class label;
}

class drawing_image;

enum class designer_image_dialog_mode_t
{
    icon,
    image
};

class designer_image_dialog : public designer_image_dialog_ui
{
    private:
        designer_language language;
        easyvrui::rectangle_t confirm_rectangle;
        easyvrui::rectangle_t cancel_rectangle;
        std::u32string encoded_data;
        designer_image_dialog_mode_t mode = designer_image_dialog_mode_t::icon;
        bool image_picker_open = false;
        uint64_t image_picker_revision = 0u;
        bool accepted = false;

        void set_image(std::shared_ptr<const drawing_image> value, const std::u32string &data);
        void load_image(const std::filesystem::path &path);
        void restore_default_icon();
        void choose_image();
        void execute_action(const std::u32string &action);
        std::shared_ptr<easyvrui::button> bind_action(const std::u32string &action);
        void update_mode();

    public:
        explicit designer_image_dialog(const std::u32string &name);
        ~designer_image_dialog() override;
        virtual void set_mode(designer_image_dialog_mode_t value);
        virtual designer_image_dialog_mode_t get_mode() const;
        virtual void set_encoded_data(const std::u32string &value);
        virtual const std::u32string &get_encoded_data() const;
        virtual bool get_accepted() const;
};