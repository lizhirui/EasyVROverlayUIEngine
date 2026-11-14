#pragma once

#include "designer_language.h"
#include "easyvr/control/window.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace easyvr
{
    class button;
    class image;
    class label;
    class file_open_dialog;
}

class drawing_image;

enum class designer_image_dialog_mode_t
{
    icon,
    image
};

class designer_image_dialog : public easyvr::window
{
    private:
        static constexpr uint64_t WINDOW_WIDTH = 760u;
        static constexpr uint64_t WINDOW_HEIGHT = 500u;
        static constexpr uint64_t MARGIN = 36u;
        static constexpr uint64_t PREVIEW_TOP = 96u;
        static constexpr uint64_t PREVIEW_SIZE = 256u;
        static constexpr uint64_t ACTION_TOP = 402u;
        static constexpr uint64_t ACTION_WIDTH = 124u;
        static constexpr uint64_t ACTION_GAP = 16u;
        static constexpr uint64_t ACTION_HEIGHT = 44u;
        designer_language language;
        std::shared_ptr<easyvr::image> image_preview;
        std::shared_ptr<easyvr::label> label_dimension;
        std::shared_ptr<easyvr::button> button_default;
        std::shared_ptr<easyvr::button> button_confirm;
        std::shared_ptr<easyvr::button> button_cancel;
        std::shared_ptr<easyvr::file_open_dialog> image_picker;
        std::u32string encoded_data;
        designer_image_dialog_mode_t mode = designer_image_dialog_mode_t::icon;
        bool accepted = false;

        void set_image(std::shared_ptr<const drawing_image> value, const std::u32string &data);
        void load_image(const std::filesystem::path &path);
        void restore_default_icon();
        void choose_image();
        void execute_action(const std::u32string &action);
        std::shared_ptr<easyvr::button> create_action(const std::u32string &action, uint64_t index);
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