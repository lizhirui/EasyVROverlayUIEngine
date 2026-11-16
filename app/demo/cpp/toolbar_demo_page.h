#pragma once

#include <easyvrui.h>
#include <cstdint>
#include <memory>
#include <vector>

class toolbar_demo_page
{
    private:
        struct event_subscription_t
        {
            std::weak_ptr<easyvrui::toolbar_button> item;
            uint64_t token = 0u;
        };

        static constexpr uint32_t INITIAL_COLOR = 0x4cb8ffffu;
        std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        std::weak_ptr<easyvrui::tabpage> page_reference;
        std::vector<event_subscription_t> subscription_list;

        void open_color_dialog();

    public:
        explicit toolbar_demo_page(const std::shared_ptr<easyvrui::tabpage> &page);
        ~toolbar_demo_page();
};