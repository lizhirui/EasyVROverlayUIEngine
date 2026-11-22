#include "designer_image_dialog.h"
#include "application_support.h"
#include <easyvrui.h>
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
using namespace easyvrui;

void designer_image_dialog::set_image(shared_ptr<const drawing_image> value, const u32string &data)
{
    u32string next_data(data);
    image_preview->set_source(value);
    encoded_data = move(next_data);
    auto width = value ? value->get_width() : uint64_t{0u};
    auto height = value ? value->get_height() : uint64_t{0u};
    label_dimension->set_text((((language.get_text(U"property_width") + U": ") + form_designer_support::convert_str_to_u32str(to_string(width))) + U"\n") + ((language.get_text(U"property_height") + U": ") + form_designer_support::convert_str_to_u32str(to_string(height))));
    accepted = false;
}

void designer_image_dialog::load_image(const filesystem::path &path)
{
    ifstream source(path, ios::binary | ios::ate);
    FORM_DESIGNER_REQUIRE(source.is_open(), error_key_t::operation_failed, form_designer_support::convert_u32str_to_str(path.u32string()));
    auto count = source.tellg();
    FORM_DESIGNER_REQUIRE(count > streampos{0}, error_key_t::invalid_drawing_image);
    vector<uint8_t> data;
    FORM_DESIGNER_REQUIRE((static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(data.max_size())) && (static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(numeric_limits<streamsize>::max())), error_key_t::invalid_drawing_image);
    data.resize(static_cast<size_t>(count));
    source.seekg(0, ios::beg);
    source.read(reinterpret_cast<char *>(data.data()), static_cast<streamsize>(data.size()));
    FORM_DESIGNER_REQUIRE(source.good(), error_key_t::operation_failed, form_designer_support::convert_u32str_to_str(path.u32string()));
    set_encoded_data(form_designer_support::convert_str_to_u32str(form_designer_support::encode_base64(data)));
}

void designer_image_dialog::restore_default_icon()
{
    auto value = get_default_icon();
    set_image(value, value ? form_designer_support::convert_str_to_u32str(form_designer_support::encode_base64(value->encode_ico())) : u32string{});
}

void designer_image_dialog::choose_image()
{
    if(image_picker_open)
    {
        return;
    }

    auto retained = dynamic_pointer_cast<designer_image_dialog>(shared_from_this());
    uint64_t revision = image_picker_revision;
    vector<file_filter_t> filter_list;

    if(mode == designer_image_dialog_mode_t::icon)
    {
        filter_list = {file_filter_t{language.get_text(U"icon_file_filter"), {U"*.ico"}}};
    }
    else
    {
        filter_list = {file_filter_t{language.get_text(U"image_file_filter"), {U"*.png", U"*.jpg", U"*.jpeg", U"*.bmp", U"*.gif", U"*.tif", U"*.tiff", U"*.ico"}}, file_filter_t{language.get_text(U"all_file_filter"), {U"*"}}};
    }

    image_picker_open = true;

    try
    {
        auto selected = file_open_dialog({}, {}, {}, filter_list, 0u, false, {}, retained.get());
        retained->image_picker_open = false;

        if((selected.empty() || retained->get_closed()) || (retained->get_disposed() || (retained->image_picker_revision != revision)))
        {
            return;
        }

        error_code error;
        bool available = filesystem::is_regular_file(selected.front(), error);

        if((!available || (filesystem::file_size(selected.front(), error) == 0u)) || error)
        {
            messagebox(get_user_error_message("invalid_drawing_image"), retained->language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, retained.get());
            return;
        }

        retained->load_image(selected.front());
    }
    catch(const exception &failure)
    {
        retained->image_picker_open = false;

        if(!retained->get_closed() && !retained->get_disposed())
        {
            messagebox(retained->language.get_error_text(failure), retained->language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, retained.get());
        }
    }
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
        set_dialog_result(easyvrui::dialog_result_t::ok);
    }
    else if(action == U"cancel")
    {
        accepted = false;
        close();
    }
}

shared_ptr<button> designer_image_dialog::bind_action(const u32string &action)
{
    auto button_action = dynamic_pointer_cast<button>(get_control_list()[U"button_" + action].shared_from_this());
    button_action->set_text(language.get_text(action));

    button_action->on_click += [this, action](control_base &, event_args_t &)
    {
        execute_action(action);
    };

    return button_action;
}

void designer_image_dialog::update_mode()
{
    bool icon_mode = mode == designer_image_dialog_mode_t::icon;
    set_title(language.get_text(icon_mode ? U"icon_dialog_title" : U"image_dialog_title"));
    button_icon_default->set_visible(icon_mode);
    auto confirm = confirm_rectangle;
    auto cancel = cancel_rectangle;

    if(!icon_mode)
    {
        confirm.left = button_icon_default->get_rect().left;
        cancel.left = confirm_rectangle.left;
    }

    button_confirm->set_rect(confirm);
    button_cancel->set_rect(cancel);
}

designer_image_dialog::designer_image_dialog(const u32string &name) : designer_image_dialog_ui(name)
{
    bind_action(U"image_replace");
    bind_action(U"image_clear");
    bind_action(U"icon_default");
    bind_action(U"confirm");
    bind_action(U"cancel");
    confirm_rectangle = button_confirm->get_rect();
    cancel_rectangle = button_cancel->get_rect();
    update_mode();
    restore_default_icon();
}

designer_image_dialog::~designer_image_dialog()
{
    for(const auto &action : {button_image_replace, button_image_clear, button_icon_default, button_confirm, button_cancel})
    {
        action->on_click.clear();
    }
}

void designer_image_dialog::set_mode(designer_image_dialog_mode_t value)
{
    FORM_DESIGNER_REQUIRE((value == designer_image_dialog_mode_t::icon) || (value == designer_image_dialog_mode_t::image), error_key_t::property_type_mismatch, "image_dialog_mode");

    if(mode == value)
    {
        return;
    }

    image_picker_revision++;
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

    auto data = form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(value));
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