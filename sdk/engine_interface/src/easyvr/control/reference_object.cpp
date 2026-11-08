#include "reference_object.h"
#include "common/error.h"
#include <cstdint>
#include <string>

namespace easyvr
{
    using namespace std;

    u32string get_reference_object_type_name(reference_object_type_t value)
    {
        switch(value)
        {
            case reference_object_type_t::world:
            {
                return U"world";
            }

            case reference_object_type_t::head:
            {
                return U"head";
            }

            case reference_object_type_t::body:
            {
                return U"body";
            }

            case reference_object_type_t::left:
            {
                return U"left";
            }

            case reference_object_type_t::right:
            {
                return U"right";
            }

            case reference_object_type_t::window:
            {
                return U"window";
            }

            case reference_object_type_t::input_ui:
            {
                return U"input_ui";
            }
        }

        return {};
    }

    reference_object_type_t parse_reference_object_type(const u32string &value)
    {
        if(value == U"world")
        {
            return reference_object_type_t::world;
        }

        if(value == U"head")
        {
            return reference_object_type_t::head;
        }

        if(value == U"body")
        {
            return reference_object_type_t::body;
        }

        if(value == U"input_ui")
        {
            return reference_object_type_t::input_ui;
        }

        if(value == U"left")
        {
            return reference_object_type_t::left;
        }

        if(value == U"right")
        {
            return reference_object_type_t::right;
        }

        fail(error_key_t::invalid_reference_object_type);
    }

    bool reference_object_t::is_window() const
    {
        return type == reference_object_type_t::window;
    }

    bool reference_object_t::operator==(const reference_object_t &other) const
    {
        return is_window() ? (other.is_window() && (window == other.window)) : ((!other.is_window()) && (type == other.type));
    }
}