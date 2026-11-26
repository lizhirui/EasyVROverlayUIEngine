#include "color_dialog_window.h"
#include "control/button.h"
#include "control/combobox.h"
#include "control/control.h"
#include "control/container_control.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/numericupdown.h"
#include "drawing_image.h"
#include "localization/language_pack.h"
#include "render/render_context.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    class color_dialog_window::color_surface : public container_control
    {
        private:
            static constexpr uint64_t IMAGE_EXTENT = 256u;
            static constexpr size_t PIXEL_BYTE_COUNT = 4u;
            static constexpr double MARKER_RADIUS = 6.0;
            static constexpr uint32_t MARKER_DARK = 0x000000ffu;
            static constexpr uint32_t MARKER_LIGHT = 0xffffffffu;
            color_dialog_window *owner;
            surface_type_t mode;
            mutable shared_ptr<drawing_image> image;
            mutable double cached_hue = -1.0;
            mutable uint32_t cached_rgb = 0u;
            bool dragging = false;
            u32string drag_hand;
            class gradient_layer;
            shared_ptr<gradient_layer> layer;

            bool get_is_preview() const
            {
                return (mode == surface_type_t::new_preview) || (mode == surface_type_t::old_preview);
            }

            void update_from_pointer(control_input_event_args_t &event)
            {
                if((!owner || get_is_preview()) || (!event.has_local_position || !event.has_local_position))
                {
                    return;
                }

                double width = static_cast<double>(get_rect().width);
                double height = static_cast<double>(get_rect().height);

                if((width <= 1.0) || (height <= 1.0))
                {
                    return;
                }

                double x = clamp(event.x / (width - 1.0), 0.0, 1.0);
                double y = clamp(event.y / (height - 1.0), 0.0, 1.0);

                if(mode == surface_type_t::alpha)
                {
                    auto alpha = static_cast<uint32_t>(round((1.0 - y) * static_cast<double>(CHANNEL_MASK)));
                    owner->set_color((owner->color & ~CHANNEL_MASK) | alpha);
                }
                else
                {
                    auto next = owner->hsv;

                    if(mode == surface_type_t::saturation)
                    {
                        next.saturation = x;
                        next.brightness = 1.0 - y;
                    }
                    else
                    {
                        next.hue = (1.0 - y) * HUE_PERIOD;
                    }

                    owner->apply_hsv(next);
                }
            }

            void refresh_image() const
            {
                uint32_t rgb = owner->color & ~CHANNEL_MASK;

                if(image && (((mode == surface_type_t::hue) || ((mode == surface_type_t::saturation) && (cached_hue == owner->hsv.hue))) || ((mode == surface_type_t::alpha) && (cached_rgb == rgb))))
                {
                    return;
                }

                uint64_t width = (mode == surface_type_t::saturation) ? IMAGE_EXTENT : uint64_t{1u};
                uint64_t height = IMAGE_EXTENT;
                vector<uint8_t> pixel_data(static_cast<size_t>(width * height) * PIXEL_BYTE_COUNT);

                for(uint64_t y = 0u;y < height;y++)
                {
                    double vertical = 1.0 - (static_cast<double>(y) / static_cast<double>(height - uint64_t{1u}));

                    for(uint64_t x = 0u;x < width;x++)
                    {
                        uint32_t pixel = 0u;

                        if(mode == surface_type_t::saturation)
                        {
                            pixel = convert_to_rgba(hsv_t{owner->hsv.hue, static_cast<double>(x) / static_cast<double>(width - uint64_t{1u}), vertical}, CHANNEL_MASK);
                        }
                        else if(mode == surface_type_t::hue)
                        {
                            pixel = convert_to_rgba(hsv_t{vertical * HUE_PERIOD, 1.0, 1.0}, CHANNEL_MASK);
                        }
                        else
                        {
                            pixel = rgb | static_cast<uint32_t>(round(vertical * static_cast<double>(CHANNEL_MASK)));
                        }

                        size_t offset = static_cast<size_t>((y * width) + x) * PIXEL_BYTE_COUNT;
                        pixel_data[offset] = static_cast<uint8_t>(pixel >> RED_SHIFT);
                        pixel_data[offset + size_t{1u}] = static_cast<uint8_t>(pixel >> GREEN_SHIFT);
                        pixel_data[offset + size_t{2u}] = static_cast<uint8_t>(pixel >> BLUE_SHIFT);
                        pixel_data[offset + size_t{3u}] = static_cast<uint8_t>(pixel);
                    }
                }

                image = make_shared<drawing_image>(width, height, move(pixel_data));
                cached_hue = owner->hsv.hue;
                cached_rgb = rgb;
            }

            void handle_input(control_input_event_args_t &event)
            {
                control::process_input(event);

                if((!owner || !get_enabled()) || !get_visible())
                {
                    dragging = false;
                    return;
                }

                if((event.type == control_input_type_t::pointer_down) && !dragging)
                {
                    dragging = true;
                    drag_hand = event.hand;
                    update_from_pointer(event);
                }
                else if((event.type == control_input_type_t::pointer_move) && (dragging && (event.hand == drag_hand)))
                {
                    update_from_pointer(event);
                }
                else if((event.type == control_input_type_t::pointer_up) && (dragging && (event.hand == drag_hand)))
                {
                    if(!event.cancelled)
                    {
                        update_from_pointer(event);
                    }

                    dragging = false;
                }
                else if(event.type == control_input_type_t::focus_out)
                {
                    dragging = false;
                }
            }

            class gradient_layer : public control
            {
                private:
                    color_surface *surface;

                protected:
                    void process_input(control_input_event_args_t &event) override
                    {
                        if(surface)
                        {
                            surface->handle_input(event);
                        }
                    }

                public:
                    explicit gradient_layer(color_surface &value) : control(U"control_gradient"), surface(&value)
                    {
                    }

                    void detach_surface()
                    {
                        surface = nullptr;
                    }

                    void render(render_context &context) const override
                    {
                        if(!surface || !surface->owner)
                        {
                            return;
                        }

                        auto rectangle = context.get_rectangle(*this);

                        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
                        {
                            return;
                        }

                        context.push_clip(rectangle);

                        if(!surface->get_is_preview())
                        {
                            surface->refresh_image();
                            context.draw_image(*surface->image, rectangle);
                        }

                        context.pop_clip();
                        context.outline(rectangle, MARKER_DARK);
                    }
            };

        protected:
            void process_input(control_input_event_args_t &event) override
            {
                handle_input(event);
            }

        public:
            color_surface(const u32string &name, color_dialog_window &dialog, surface_type_t selected_mode) : container_control(name, U"color_surface"), owner(&dialog), mode(selected_mode), layer(make_shared<gradient_layer>(*this))
            {
                get_control_list().add(layer);
                set_rect(get_rect());
            }

            ~color_surface() override
            {
                layer->detach_surface();
            }

            void set_rect(const rectangle_t &value) override
            {
                container_control::set_rect(value);
                layer->set_rect({0u, 0u, value.width, value.height});
            }

            void detach_owner()
            {
                owner = nullptr;
                dragging = false;
            }

            bool is_focusable() const override
            {
                return !get_is_preview();
            }

            void render(render_context &context) const override
            {
                if(owner && ((mode == surface_type_t::alpha) || get_is_preview()))
                {
                    auto rectangle = context.get_rectangle(*this);
                    render_checker(context, rectangle.left, rectangle.top, rectangle.width, rectangle.height);
                }
            }

            void render_overlay(render_context &context) const override
            {
                if(!owner)
                {
                    return;
                }

                auto rectangle = context.get_rectangle(*this);

                if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
                {
                    return;
                }

                context.push_clip(rectangle);

                if(get_is_preview())
                {
                    context.fill(rectangle, (mode == surface_type_t::old_preview) ? owner->original_color : owner->color);
                }
                else if(mode == surface_type_t::saturation)
                {
                    double x = rectangle.left + (owner->hsv.saturation * (rectangle.width - 1.0));
                    double y = rectangle.top + ((1.0 - owner->hsv.brightness) * (rectangle.height - 1.0));
                    context.draw_circle(x, y, MARKER_RADIUS, MARKER_DARK, 3.0);
                    context.draw_circle(x, y, MARKER_RADIUS, MARKER_LIGHT, 1.0);
                }
                else
                {
                    double fraction = (mode == surface_type_t::hue) ? (owner->hsv.hue / HUE_PERIOD) : (static_cast<double>(owner->color & CHANNEL_MASK) / static_cast<double>(CHANNEL_MASK));
                    double y = rectangle.top + ((1.0 - fraction) * (rectangle.height - 1.0));
                    context.draw_line(rectangle.left, y, rectangle.left + rectangle.width, y, MARKER_DARK, 5.0);
                    context.draw_line(rectangle.left, y, rectangle.left + rectangle.width, y, MARKER_LIGHT, 2.0);
                }

                context.pop_clip();
                context.outline(rectangle, MARKER_DARK);
            }
    };

    color_dialog_window::hsv_t color_dialog_window::convert_to_hsv(uint32_t value, double previous_hue)
    {
        double red = static_cast<double>((value >> RED_SHIFT) & CHANNEL_MASK) / static_cast<double>(CHANNEL_MASK);
        double green = static_cast<double>((value >> GREEN_SHIFT) & CHANNEL_MASK) / static_cast<double>(CHANNEL_MASK);
        double blue = static_cast<double>((value >> BLUE_SHIFT) & CHANNEL_MASK) / static_cast<double>(CHANNEL_MASK);
        double maximum = max({red, green, blue});
        double minimum = min({red, green, blue});
        double delta = maximum - minimum;
        hsv_t result{previous_hue, 0.0, maximum};

        if(maximum > numeric_limits<double>::epsilon())
        {
            result.saturation = delta / maximum;
        }

        if(delta > numeric_limits<double>::epsilon())
        {
            if(maximum == red)
            {
                result.hue = HUE_SECTOR * fmod((green - blue) / delta, 6.0);
            }
            else if(maximum == green)
            {
                result.hue = HUE_SECTOR * (((blue - red) / delta) + 2.0);
            }
            else
            {
                result.hue = HUE_SECTOR * (((red - green) / delta) + 4.0);
            }

            if(result.hue < 0.0)
            {
                result.hue += HUE_PERIOD;
            }
        }

        return result;
    }

    uint32_t color_dialog_window::convert_to_rgba(const hsv_t &value, uint32_t alpha)
    {
        double hue = fmod(value.hue, HUE_PERIOD) / HUE_SECTOR;
        double chroma = value.brightness * value.saturation;
        double secondary = chroma * (1.0 - abs(fmod(hue, 2.0) - 1.0));
        double minimum = value.brightness - chroma;
        array<double, 3u> rgb{};

        if(hue < 1.0)
        {
            rgb = {chroma, secondary, 0.0};
        }
        else if(hue < 2.0)
        {
            rgb = {secondary, chroma, 0.0};
        }
        else if(hue < 3.0)
        {
            rgb = {0.0, chroma, secondary};
        }
        else if(hue < 4.0)
        {
            rgb = {0.0, secondary, chroma};
        }
        else if(hue < 5.0)
        {
            rgb = {secondary, 0.0, chroma};
        }
        else
        {
            rgb = {chroma, 0.0, secondary};
        }

        auto channel = [&](size_t index)
        {
            return static_cast<uint32_t>(round(clamp(rgb[index] + minimum, 0.0, 1.0) * static_cast<double>(CHANNEL_MASK)));
        };

        return (((channel(0u) << RED_SHIFT) | (channel(1u) << GREEN_SHIFT)) | (channel(2u) << BLUE_SHIFT)) | (alpha & CHANNEL_MASK);
    }

    void color_dialog_window::render_checker(render_context &context, double left, double top, double width, double height)
    {
        context.push_clip(render_rectangle_t{left, top, width, height});

        for(double y = 0.0;y < height;y += PREVIEW_TILE_SIZE)
        {
            for(double x = 0.0;x < width;x += PREVIEW_TILE_SIZE)
            {
                bool dark = ((static_cast<size_t>(x / PREVIEW_TILE_SIZE) + static_cast<size_t>(y / PREVIEW_TILE_SIZE)) % size_t{2u}) != 0u;
                context.fill(render_rectangle_t{left + x, top + y, PREVIEW_TILE_SIZE, PREVIEW_TILE_SIZE}, dark ? PREVIEW_DARK : PREVIEW_LIGHT);
            }
        }

        context.pop_clip();
    }

    void color_dialog_window::refresh_channel_editor()
    {
        synchronizing = true;
        rgb_editor_list[0u]->set_value(static_cast<double>((color >> RED_SHIFT) & CHANNEL_MASK));
        rgb_editor_list[1u]->set_value(static_cast<double>((color >> GREEN_SHIFT) & CHANNEL_MASK));
        rgb_editor_list[2u]->set_value(static_cast<double>((color >> BLUE_SHIFT) & CHANNEL_MASK));
        rgb_editor_list[3u]->set_value(static_cast<double>(color & CHANNEL_MASK));
        hsv_editor_list[0u]->set_value(hsv.hue);
        hsv_editor_list[1u]->set_value(hsv.saturation * PERCENT_MAXIMUM);
        hsv_editor_list[2u]->set_value(hsv.brightness * PERCENT_MAXIMUM);
        synchronizing = false;
    }

    void color_dialog_window::apply_hsv(const hsv_t &value)
    {
        hsv = value;
        color = convert_to_rgba(hsv, color & CHANNEL_MASK);
        refresh_channel_editor();
        saturation_surface->invalidate();
        hue_surface->invalidate();
        alpha_surface->invalidate();
        invalidate();
    }

    void color_dialog_window::rgb_editor_value_changed()
    {
        if(synchronizing)
        {
            return;
        }

        uint32_t red = static_cast<uint32_t>(round(rgb_editor_list[0u]->get_value()));
        uint32_t green = static_cast<uint32_t>(round(rgb_editor_list[1u]->get_value()));
        uint32_t blue = static_cast<uint32_t>(round(rgb_editor_list[2u]->get_value()));
        uint32_t alpha = static_cast<uint32_t>(round(rgb_editor_list[3u]->get_value()));
        set_color((((red << RED_SHIFT) | (green << GREEN_SHIFT)) | (blue << BLUE_SHIFT)) | alpha);
    }

    void color_dialog_window::hsv_editor_value_changed()
    {
        if(synchronizing)
        {
            return;
        }

        apply_hsv(hsv_t{hsv_editor_list[0u]->get_value(), hsv_editor_list[1u]->get_value() / PERCENT_MAXIMUM, hsv_editor_list[2u]->get_value() / PERCENT_MAXIMUM});
    }

    void color_dialog_window::mode_input_selection_changed()
    {
        bool show_hsv = mode_input->get_selected_index() == 1;

        for(size_t index = 0u;index < hsv_editor_list.size();index++)
        {
            hsv_editor_list[index]->set_visible(show_hsv);
            hsv_label_list[index]->set_visible(show_hsv);
            rgb_editor_list[index]->set_visible(!show_hsv);
            rgb_label_list[index]->set_visible(!show_hsv);
        }
    }

    void color_dialog_window::button_default_click()
    {
        set_color(default_color);
    }

    void color_dialog_window::button_ok_click()
    {
        accepted = true;

        if(!complete(dialog_result_t::ok))
        {
            accepted = false;
        }
    }

    void color_dialog_window::button_cancel_click()
    {
        close();
    }

    color_dialog_window::color_dialog_window(const u32string &name) : dialog_window(name)
    {
        synchronizing = true;
        auto &language = language_pack::get_current();
        set_title(language.get_text(U"dialog_color_title"));
        set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
        saturation_surface = make_shared<color_surface>(U"color_surface_saturation_field", *this, surface_type_t::saturation);
        saturation_surface->set_rect(COLOR_FIELD_RECT);
        get_control_list().add(saturation_surface);
        hue_surface = make_shared<color_surface>(U"color_surface_hue_strip", *this, surface_type_t::hue);
        hue_surface->set_rect(HUE_STRIP_RECT);
        get_control_list().add(hue_surface);
        alpha_surface = make_shared<color_surface>(U"color_surface_alpha_strip", *this, surface_type_t::alpha);
        alpha_surface->set_rect(ALPHA_STRIP_RECT);
        get_control_list().add(alpha_surface);
        new_preview_surface = make_shared<color_surface>(U"color_surface_new_color_preview", *this, surface_type_t::new_preview);
        new_preview_surface->set_rect(NEW_PREVIEW_RECT);
        get_control_list().add(new_preview_surface);
        old_preview_surface = make_shared<color_surface>(U"color_surface_old_color_preview", *this, surface_type_t::old_preview);
        old_preview_surface->set_rect(OLD_PREVIEW_RECT);
        get_control_list().add(old_preview_surface);
        static constexpr array<const char32_t *, 4u> RGB_NAME_LIST{U"red", U"green", U"blue", U"alpha"};
        static constexpr array<const char32_t *, 3u> HSV_NAME_LIST{U"hue", U"saturation", U"brightness"};

        auto add_label = [&](const u32string &name, const u32string &key, rectangle_t rectangle)
        {
            auto item = make_shared<label>(name);
            item->set_rect(rectangle);
            item->set_text(language.get_text(key));
            get_control_list().add(item);
            return item;
        };

        for(size_t index = 0u;index < rgb_editor_list.size();index++)
        {
            uint64_t top = EDITOR_TOP + (static_cast<uint64_t>(index) * EDITOR_STRIDE);
            auto item = make_shared<numericupdown>(U"numericupdown_" + u32string(RGB_NAME_LIST[index]));
            item->set_rect({EDITOR_LEFT, top, EDITOR_WIDTH, EDITOR_HEIGHT});
            item->set_maximum(static_cast<double>(CHANNEL_MASK));
            item->set_decimal_places(0u);
            item->set_step(1.0);
            rgb_editor_list[index] = item;
            get_control_list().add(item);
            rgb_label_list[index] = add_label(U"label_" + u32string(RGB_NAME_LIST[index]), U"dialog_color_" + u32string(RGB_NAME_LIST[index]), {VALUE_LABEL_LEFT, top, VALUE_LABEL_WIDTH, EDITOR_HEIGHT});

            item->on_value_changed += [this](control_base &, event_args_t &)
            {
                rgb_editor_value_changed();
            };
        }

        for(size_t index = 0u;index < hsv_editor_list.size();index++)
        {
            uint64_t top = EDITOR_TOP + (static_cast<uint64_t>(index) * EDITOR_STRIDE);
            auto item = make_shared<numericupdown>(U"numericupdown_" + u32string(HSV_NAME_LIST[index]));
            item->set_rect({EDITOR_LEFT, top, EDITOR_WIDTH, EDITOR_HEIGHT});
            item->set_maximum((index == 0u) ? HUE_PERIOD : PERCENT_MAXIMUM);
            item->set_decimal_places(1u);
            item->set_step(1.0);
            hsv_editor_list[index] = item;
            get_control_list().add(item);
            hsv_label_list[index] = add_label(U"label_" + u32string(HSV_NAME_LIST[index]), U"dialog_color_" + u32string(HSV_NAME_LIST[index]), {VALUE_LABEL_LEFT, top, VALUE_LABEL_WIDTH, EDITOR_HEIGHT});

            item->on_value_changed += [this](control_base &, event_args_t &)
            {
                hsv_editor_value_changed();
            };
        }

        add_label(U"label_new_color", U"dialog_color_new", NEW_LABEL_RECT);
        add_label(U"label_old_color", U"dialog_color_old", OLD_LABEL_RECT);
        add_label(U"label_color_field", U"dialog_color_field", FIELD_LABEL_RECT);
        auto hue_caption = add_label(U"label_hue_caption", U"dialog_color_hue_short", HUE_LABEL_RECT);
        auto alpha_caption = add_label(U"label_alpha_caption", U"dialog_color_alpha_short", ALPHA_LABEL_RECT);

        for(const auto &caption : {hue_caption, alpha_caption})
        {
            caption->set_horizontal_alignment(horizontal_alignment_t::center);
        }

        mode_input = make_shared<combobox>(U"combobox_color_mode");
        mode_input->set_rect(MODE_RECT);
        mode_input->get_item_list().assign({language.get_text(U"dialog_color_rgb_mode"), language.get_text(U"dialog_color_hsv_mode")});
        mode_input->set_selected_index(0);
        get_control_list().add(mode_input);

        mode_input->on_selected_index_changed += [this](control_base &, event_args_t &)
        {
            mode_input_selection_changed();
        };

        auto add_button = [&](const u32string &name, const u32string &key, uint64_t left)
        {
            auto item = make_shared<button>(name);
            item->set_rect({left, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
            item->set_text(language.get_text(key));
            get_control_list().add(item);
            return item;
        };

        button_default = add_button(U"button_default", U"dialog_color_default", ACTION_LEFT);
        button_ok = add_button(U"button_ok", U"dialog_ok", (ACTION_LEFT + ACTION_WIDTH) + ACTION_GAP);
        button_cancel = add_button(U"button_cancel", U"dialog_cancel", ACTION_LEFT + ((ACTION_WIDTH + ACTION_GAP) * 2u));

        button_default->on_click += [this](control_base &, event_args_t &)
        {
            button_default_click();
        };

        button_ok->on_click += [this](control_base &, event_args_t &)
        {
            button_ok_click();
        };

        button_cancel->on_click += [this](control_base &, event_args_t &)
        {
            button_cancel_click();
        };

        on_load += [this](control_base &, event_args_t &)
        {
            accepted = false;
            original_color = color;
        };

        on_closed += [this](control_base &, event_args_t &)
        {
            if(!accepted)
            {
                set_color(original_color);
            }
        };

        refresh_channel_editor();
        mode_input_selection_changed();
    }

    color_dialog_window::~color_dialog_window()
    {
        on_load.clear();
        on_closed.clear();
        saturation_surface->detach_owner();
        hue_surface->detach_owner();
        alpha_surface->detach_owner();
        new_preview_surface->detach_owner();
        old_preview_surface->detach_owner();

        for(const auto &item : rgb_editor_list)
        {
            item->on_value_changed.clear();
        }

        for(const auto &item : hsv_editor_list)
        {
            item->on_value_changed.clear();
        }

        mode_input->on_selected_index_changed.clear();
        button_default->on_click.clear();
        button_ok->on_click.clear();
        button_cancel->on_click.clear();
    }

    uint32_t color_dialog_window::get_color() const
    {
        return color;
    }

    void color_dialog_window::set_color(uint32_t value)
    {
        if(color == value)
        {
            return;
        }

        bool rgb_changed = (color & ~CHANNEL_MASK) != (value & ~CHANNEL_MASK);
        color = value;

        if(rgb_changed)
        {
            hsv = convert_to_hsv(color, hsv.hue);
        }

        refresh_channel_editor();
        saturation_surface->invalidate();
        hue_surface->invalidate();
        alpha_surface->invalidate();
        invalidate();
    }

    uint32_t color_dialog_window::get_default_color() const
    {
        return default_color;
    }

    void color_dialog_window::set_default_color(uint32_t value)
    {
        default_color = value;
    }

    bool color_dialog_window::get_accepted() const
    {
        return accepted;
    }

    void color_dialog_window::show()
    {
        original_color = color;
        accepted = false;
        dialog_window::show();
    }

    dialog_result_t color_dialog_window::show_dialog(window &owner_window)
    {
        accepted = false;
        original_color = color;
        return dialog_window::show_dialog(owner_window);
    }

    void color_dialog_window::render(render_context &context) const
    {
        dialog_window::render(context);
    }
}