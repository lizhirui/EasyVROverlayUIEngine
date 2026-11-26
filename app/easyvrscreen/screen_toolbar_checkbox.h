#pragma once

#include <easyvrui/control/checkbox.h>
#include <string>

class screen_toolbar_checkbox : public easyvrui::checkbox
{
    private:
        static constexpr double MARK_SIZE = 20.0;
        static constexpr double MARK_MARGIN = 4.0;
        static constexpr double TEXT_GAP = 8.0;
        double density_scale = 1.0;

    protected:
        void render(easyvrui::render_context &context) const override;

    public:
        explicit screen_toolbar_checkbox(const std::u32string &name);
        static double get_horizontal_chrome();
        void set_density_scale(double value);
};