#pragma once

class fill_rectangle_command;
class outline_rectangle_command;
class draw_line_command;
class draw_text_command;
class draw_rich_text_command;
class push_clip_command;
class fill_ellipse_command;
class outline_ellipse_command;
class fill_rounded_rectangle_command;
class outline_rounded_rectangle_command;
class draw_image_command;
class draw_screen_command;
class fill_path_command;
class outline_path_command;

class drawing_context
{
    public:
        virtual ~drawing_context();
        virtual void fill_rectangle(const fill_rectangle_command &command) = 0;
        virtual void outline_rectangle(const outline_rectangle_command &command) = 0;
        virtual void draw_line(const draw_line_command &command) = 0;
        virtual void draw_text(const draw_text_command &command) = 0;
        virtual void draw_rich_text(const draw_rich_text_command &command) = 0;
        virtual void push_clip(const push_clip_command &command) = 0;
        virtual void pop_clip() = 0;
        virtual void fill_ellipse(const fill_ellipse_command &command) = 0;
        virtual void outline_ellipse(const outline_ellipse_command &command) = 0;
        virtual void fill_rounded_rectangle(const fill_rounded_rectangle_command &command) = 0;
        virtual void outline_rounded_rectangle(const outline_rounded_rectangle_command &command) = 0;
        virtual void draw_image(const draw_image_command &command) = 0;
        virtual void draw_screen(const draw_screen_command &command) = 0;
        virtual void fill_path(const fill_path_command &command) = 0;
        virtual void outline_path(const outline_path_command &command) = 0;
};