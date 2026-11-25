#include "file_save_dialog_window.h"
#include "core/ui_runtime.h"
#include "easyvrui/common/require.h"
#include "messagebox_window.h"
#include "localization/language_pack.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace easyvrui
{
    file_save_dialog_window::file_save_dialog_window(const std::u32string &name) : file_dialog_window(name, language_pack::get_current().get_text(U"dialog_save_title"), language_pack::get_current().get_text(U"dialog_save"))
    {
        closing_subscription = on_closing.add([this](control_base &, cancel_event_args_t &)
        {
            reset_file_choice();
        });

        hidden_subscription = on_hidden.add([this](control_base &, event_args_t &)
        {
            reset_file_choice();
        });

        disposed_subscription = on_disposed.add([this](control_base &, event_args_t &)
        {
            reset_file_choice();
        });
    }

    file_save_dialog_window::~file_save_dialog_window()
    {
        overwrite_lifetime.reset();
        on_closing.remove(closing_subscription);
        on_hidden.remove(hidden_subscription);
        on_disposed.remove(disposed_subscription);

        if(overwrite_dialog && get_has_runtime())
        {
            overwrite_dialog->on_closed.clear();
            overwrite_dialog->close();
        }
    }

    void file_save_dialog_window::overwrite_dialog_closed(const std::shared_ptr<messagebox_window> &confirmation)
    {
        if(overwrite_dialog != confirmation)
        {
            return;
        }

        bool approved = confirmation->get_result_enum() == dialog_result_t::yes;
        overwrite_dialog.reset();

        if(((!approved || !get_visible()) || get_closed()) || get_disposed())
        {
            reset_file_choice();
            return;
        }

        overwrite_approved = true;
        confirm_file_choice();
    }

    void file_save_dialog_window::show_overwrite_confirmation(const std::filesystem::path &value)
    {
        auto confirmation = std::make_shared<messagebox_window>(U"file_overwrite_confirmation");
        confirmation->set_title(language_pack::get_current().get_text(U"dialog_save_title"));
        confirmation->set_message((convert_wstr_to_u32str(value.filename().wstring()) + U"\n") + language_pack::get_current().get_text(U"dialog_confirm_replace"));
        confirmation->set_button_set(messagebox_button_set_t::yes_no_cancel);
        confirmation->set_icon(messagebox_icon_t::warning);
        std::weak_ptr<messagebox_window> weak_dialog = confirmation;
        std::weak_ptr<uint8_t> lifetime = overwrite_lifetime;

        confirmation->on_closed += [this, weak_dialog, lifetime](control_base &, event_args_t &)
        {
            auto current = weak_dialog.lock();

            if(!lifetime.expired() && current)
            {
                overwrite_dialog_closed(current);
            }
        };

        overwrite_dialog = confirmation;

        try
        {
            get_runtime().begin_dialog(*confirmation, this);
        }
        catch(...)
        {
            reset_file_choice();
            throw;
        }
    }

    bool file_save_dialog_window::accept_file_path(const std::filesystem::path &value)
    {
        if(overwrite_dialog)
        {
            return false;
        }

        std::error_code error;
        bool exists = std::filesystem::exists(value, error);

        if(error)
        {
            reset_file_choice();
            show_dialog_error(language_pack::get_current().get_text(U"dialog_destination_unavailable"));
            return false;
        }

        if(exists && !std::filesystem::is_regular_file(value, error))
        {
            reset_file_choice();
            show_dialog_error(language_pack::get_current().get_text(U"dialog_destination_not_file"));
            return false;
        }

        if(error)
        {
            reset_file_choice();
            show_dialog_error(language_pack::get_current().get_text(U"dialog_destination_unavailable"));
            return false;
        }

        if(exists && confirm_overwrite)
        {
            auto write_time = std::filesystem::last_write_time(value, error);
            uintmax_t size = error ? uintmax_t{0u} : std::filesystem::file_size(value, error);

            if(error)
            {
                reset_file_choice();
                show_dialog_error(language_pack::get_current().get_text(U"dialog_destination_unavailable"));
                return false;
            }

            if((!overwrite_approved || (overwrite_candidate != value)) || ((overwrite_write_time != write_time) || (overwrite_size != size)))
            {
                overwrite_approved = false;
                overwrite_candidate = value;
                overwrite_write_time = write_time;
                overwrite_size = size;
                show_overwrite_confirmation(value);
                return false;
            }
        }

        reset_file_choice();
        return true;
    }

    void file_save_dialog_window::reset_file_choice()
    {
        overwrite_candidate.clear();
        overwrite_approved = false;
        auto confirmation = std::move(overwrite_dialog);

        if(confirmation && !confirmation->get_closed())
        {
            confirmation->close();
        }
    }

    bool file_save_dialog_window::get_confirm_overwrite() const
    {
        return confirm_overwrite;
    }

    void file_save_dialog_window::set_confirm_overwrite(bool value)
    {
        confirm_overwrite = value;
        reset_file_choice();
    }

    std::filesystem::path file_save_dialog_window::prepare_file_path(const std::filesystem::path &value) const
    {
        if(value.empty() || value.has_extension())
        {
            return value;
        }

        std::u32string extension = default_extension;

        if(extension.empty() && !get_filter_list().empty())
        {
            for(const auto &pattern : get_filter_list()[get_filter_index()].pattern_list)
            {
                if((pattern.starts_with(U"*.")) && (pattern.find_first_of(U"*?", 1u) == std::u32string::npos))
                {
                    extension = pattern.substr(2u);
                    break;
                }
            }
        }

        auto result = value;

        if(!extension.empty())
        {
            result += L"." + convert_u32str_to_wstr(extension);
        }

        return result;
    }

    const std::u32string &file_save_dialog_window::get_default_extension() const
    {
        return default_extension;
    }

    void file_save_dialog_window::set_default_extension(const std::u32string &value)
    {
        std::u32string extension = value.starts_with(U".") ? value.substr(1u) : value;
        REQUIRE(((extension.find(U'\0') == std::u32string::npos) && (extension.find_first_of(U"/\\:*?\"<>| ") == std::u32string::npos)) && (extension.empty() || (extension.back() != U'.')), error_key_t::candidate_string_sequence);
        default_extension = extension;
        reset_file_choice();
    }
}