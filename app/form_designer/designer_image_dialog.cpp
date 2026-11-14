#include "designer_image_dialog.h"
#include "drawing_image.h"
#include "easyvr/common/error.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/image.h"
#include "easyvr/control/label.h"
#include "easyvr/dialog/file_open_dialog.h"
#include "easyvr/dialog/messagebox.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvr;

void designer_image_dialog::set_image(shared_ptr<const drawing_image> value, const u32string &data)
{
    u32string next_data(data);
    image_preview->set_source(value);
    encoded_data = move(next_data);
    auto width = value ? value->get_width() : uint64_t{0u};
    auto height = value ? value->get_height() : uint64_t{0u};
    label_dimension->set_text((((language.get_text(U"property_width") + U": ") + convert_str_to_u32str(to_string(width))) + U"\n") + ((language.get_text(U"property_height") + U": ") + convert_str_to_u32str(to_string(height))));
    accepted = false;
}

void designer_image_dialog::load_image(const filesystem::path &path)
{
    ifstream source(path, ios::binary | ios::ate);
    REQUIRE(source.is_open(), error_key_t::operation_failed, convert_u32str_to_str(path.u32string()));
    auto count = source.tellg();
    REQUIRE(count > streampos{0}, error_key_t::invalid_drawing_image);
    vector<uint8_t> data;
    REQUIRE((static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(data.max_size())) && (static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(numeric_limits<streamsize>::max())), error_key_t::invalid_drawing_image);
    data.resize(static_cast<size_t>(count));
    source.seekg(0, ios::beg);
    source.read(reinterpret_cast<char *>(data.data()), static_cast<streamsize>(data.size()));
    REQUIRE(source.good(), error_key_t::operation_failed, convert_u32str_to_str(path.u32string()));
    set_encoded_data(convert_str_to_u32str(encode_base64(data)));
}

void designer_image_dialog::restore_default_icon()
{
    auto value = get_default_icon();
    set_image(value, value ? convert_str_to_u32str(encode_base64(value->encode_ico())) : u32string{});
}

void designer_image_dialog::choose_image()
{
    if(image_picker)
    {
        return;
    }

    auto file_picker = make_shared<file_open_dialog>(U"choose_image_file");

    if(mode == designer_image_dialog_mode_t::icon)
    {
        file_picker->set_filter_list({file_filter_t{language.get_text(U"icon_file_filter"), {U"*.ico"}}});
    }
    else
    {
        file_picker->set_filter_list({file_filter_t{language.get_text(U"image_file_filter"), {U"*.png", U"*.jpg", U"*.jpeg", U"*.bmp", U"*.gif", U"*.tif", U"*.tiff", U"*.ico"}}, file_filter_t{language.get_text(U"all_file_filter"), {U"*"}}});
    }

    weak_ptr<control_base> weak_owner = weak_from_this();
    weak_ptr<file_open_dialog> weak_dialog = file_picker;

    file_picker->on_closed += [weak_owner, weak_dialog](control_base &, event_data_t &)
    {
        auto owner = dynamic_pointer_cast<designer_image_dialog>(weak_owner.lock());
        auto selected = weak_dialog.lock();

        if((!owner || !selected) || owner->get_closed())
        {
            return;
        }

        if(owner->image_picker == selected)
        {
            owner->image_picker.reset();
        }

        if(selected->get_selected_path().empty())
        {
            return;
        }

        try
        {
            owner->load_image(filesystem::path(convert_u32str_to_wstr(selected->get_selected_path())));
        }
        catch(const exception &failure)
        {
            messagebox::show(*owner, convert_str_to_u32str(get_error_message(failure)), owner->language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error);
        }
    };

    image_picker = file_picker;
    file_picker->show_dialog(*this);
}

void designer_image_dialog::execute_action(const u32string &action)
{
    if(action == U"image_replace")
    {
        choose_image();
    }
    else if(action == U"image_clear")
    {
        set_image({}, {});
    }
    else if((action == U"icon_default") && (mode == designer_image_dialog_mode_t::icon))
    {
        restore_default_icon();
    }
    else if(action == U"confirm")
    {
        accepted = true;
        close("ok");
    }
    else if(action == U"cancel")
    {
        accepted = false;
        close();
    }
}

shared_ptr<button> designer_image_dialog::create_action(const u32string &action, uint64_t index)
{
    auto button_action = make_shared<button>(U"button_" + action);
    button_action->set_text(language.get_text(action));
    button_action->set_rect(rectangle_t{MARGIN + (index * (ACTION_WIDTH + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});

    button_action->on_click += [this, action](control_base &, event_data_t &)
    {
        execute_action(action);
    };

    get_control_list().add(button_action);
    return button_action;
}

void designer_image_dialog::update_mode()
{
    bool icon_mode = mode == designer_image_dialog_mode_t::icon;
    set_title(language.get_text(icon_mode ? U"icon_dialog_title" : U"image_dialog_title"));
    button_default->set_visible(icon_mode);
    uint64_t index = icon_mode ? uint64_t{3u} : uint64_t{2u};
    button_confirm->set_rect(rectangle_t{MARGIN + (index * (ACTION_WIDTH + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
    index++;
    button_cancel->set_rect(rectangle_t{MARGIN + (index * (ACTION_WIDTH + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
}

designer_image_dialog::designer_image_dialog(const u32string &name) : window(name)
{
    set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
    image_preview = make_shared<image>(U"image_preview");
    image_preview->set_rect(rectangle_t{MARGIN, PREVIEW_TOP, PREVIEW_SIZE, PREVIEW_SIZE});
    image_preview->set_stretch_mode(U"contain");
    get_control_list().add(image_preview);
    label_dimension = make_shared<label>(U"label_dimension");
    label_dimension->set_rect(rectangle_t{(MARGIN * uint64_t{2u}) + PREVIEW_SIZE, PREVIEW_TOP, WINDOW_WIDTH - ((MARGIN * uint64_t{3u}) + PREVIEW_SIZE), PREVIEW_SIZE});
    get_control_list().add(label_dimension);
    create_action(U"image_replace", 0u);
    create_action(U"image_clear", 1u);
    button_default = create_action(U"icon_default", 2u);
    button_confirm = create_action(U"confirm", 3u);
    button_cancel = create_action(U"cancel", 4u);
    update_mode();
    restore_default_icon();
}

designer_image_dialog::~designer_image_dialog()
{
    if(image_picker && !image_picker->get_closed())
    {
        image_picker->close();
    }
}

void designer_image_dialog::set_mode(designer_image_dialog_mode_t value)
{
    REQUIRE((value == designer_image_dialog_mode_t::icon) || (value == designer_image_dialog_mode_t::image), error_key_t::property_type_mismatch, "image_dialog_mode");

    if(mode == value)
    {
        return;
    }

    if(image_picker && !image_picker->get_closed())
    {
        image_picker->close();
    }

    mode = value;
    update_mode();

    if(mode == designer_image_dialog_mode_t::icon)
    {
        restore_default_icon();
    }
    else
    {
        set_image({}, {});
    }
}

designer_image_dialog_mode_t designer_image_dialog::get_mode() const
{
    return mode;
}

void designer_image_dialog::set_encoded_data(const u32string &value)
{
    if(value.empty())
    {
        set_image({}, {});
        return;
    }

    auto data = decode_base64(convert_u32str_to_str(value));
    auto image = (mode == designer_image_dialog_mode_t::icon) ? drawing_image::load_ico(data) : drawing_image::load_memory(data);
    set_image(move(image), value);
}

const u32string &designer_image_dialog::get_encoded_data() const
{
    return encoded_data;
}

bool designer_image_dialog::get_accepted() const
{
    return accepted;
}