#include "python_rect.h"
#include "python_error.h"
#include "_internal/binding_support.h"
#include "easyvrui/control/control.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <cstdint>
#include <memory>

using namespace std;

python_rect::python_rect(const easyvrui::rectangle_t &value) : value(value)
{
}

python_rect::python_rect(easyvrui::control &owner) : owner(&owner), lifetime(easyvrui::binding_support::get_control_dispatch_token(owner))
{
}

easyvrui::rectangle_t python_rect::get_value() const
{
    if(owner == nullptr)
    {
        return value;
    }

    if(!lifetime.expired())
    {
        return owner->get_rect();
    }

    python_error::raise_error(pybind11::handle(PyExc_ReferenceError), "object_disposed");
}

void python_rect::set_value(const easyvrui::rectangle_t &next)
{
    if(owner == nullptr)
    {
        value = next;
        return;
    }

    if(!lifetime.expired())
    {
        owner->set_rect(next);
        return;
    }

    python_error::raise_error(pybind11::handle(PyExc_ReferenceError), "object_disposed");
}

uint64_t python_rect::get_left() const
{
    return get_value().left;
}

void python_rect::set_left(uint64_t coordinate)
{
    auto next = get_value();
    next.left = coordinate;
    set_value(next);
}

uint64_t python_rect::get_top() const
{
    return get_value().top;
}

void python_rect::set_top(uint64_t coordinate)
{
    auto next = get_value();
    next.top = coordinate;
    set_value(next);
}

uint64_t python_rect::get_width() const
{
    return get_value().width;
}

void python_rect::set_width(uint64_t size)
{
    auto next = get_value();
    next.width = size;
    set_value(next);
}

uint64_t python_rect::get_height() const
{
    return get_value().height;
}

void python_rect::set_height(uint64_t size)
{
    auto next = get_value();
    next.height = size;
    set_value(next);
}

bool python_rect::refers_to(const easyvrui::control &item) const
{
    return (owner == &item) && !lifetime.expired();
}