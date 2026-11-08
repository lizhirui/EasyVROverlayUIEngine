#include "translator_window.h"
#include "drawing_control.h"
#include "meter_control.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage_collection.h"
#include "easyvr/control/textbox.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

using namespace std;
using namespace easyvr;

u32string translator_window::create_multiline_sample() const
{
    u32string text;

    for(uint64_t index = 1u;index <= SAMPLE_LINE_COUNT;index++)
    {
        if(!text.empty())
        {
            text += U'\n';
        }

        text += U"Line ";

        if(index < TWO_DIGIT_BOUNDARY)
        {
            text += U'0';
        }

        text += convert_str_to_u32str(to_string(index));
        text += U" | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.";
    }

    return text;
}

shared_ptr<tabpage> translator_window::create_text_page()
{
    auto page_text = make_shared<tabpage>(U"page_text");
    auto textbox_unicode = make_shared<textbox>(U"textbox_unicode");
    textbox_unicode->set_rect(UNICODE_RECTANGLE);
    textbox_unicode->set_text(U"Graphemes: e\u0301 / \U0001f469\u200d\U0001f4bb");
    textbox_unicode->set_max_length(UNICODE_MAXIMUM_LENGTH);
    page_text->get_control_list().add(textbox_unicode);
    auto combobox_editable = make_shared<combobox>(U"combobox_editable");
    combobox_editable->set_rect(EDITABLE_RECTANGLE);
    combobox_editable->set_editable(true);
    combobox_editable->set_item_list({U"English", U"\u4e2d\u6587", U"\u65e5\u672c\u8a9e"});
    combobox_editable->set_text(U"Type a native value");
    page_text->get_control_list().add(combobox_editable);
    return page_text;
}

shared_ptr<tabpage> translator_window::create_custom_page()
{
    auto page_custom = make_shared<tabpage>(U"page_custom");
    auto meter_local = make_shared<meter_control>(U"meter_local");
    meter_local->set_rect(METER_RECTANGLE);
    page_custom->get_control_list().add(meter_local);
    auto drawing_local = make_shared<drawing_control>(U"drawing_local");
    drawing_local->set_rect(DRAWING_RECTANGLE);
    page_custom->get_control_list().add(drawing_local);
    return page_custom;
}

shared_ptr<tabpage> translator_window::create_scrolling_page()
{
    auto page_scrolling = make_shared<tabpage>(U"page_scrolling");
    auto label_scrolling = make_shared<label>(U"label_scrolling");
    label_scrolling->set_rect(SCROLL_LABEL_RECTANGLE);
    label_scrolling->set_text(U"Hover text or list, then move that hand's stick up / down.");
    page_scrolling->get_control_list().add(label_scrolling);
    auto textbox_multiline = make_shared<textbox>(U"textbox_multiline");
    textbox_multiline->set_rect(MULTILINE_RECTANGLE);
    textbox_multiline->set_multiline(true);
    textbox_multiline->set_horizontal_scrollbar_visible(true);
    textbox_multiline->set_vertical_scrollbar_visible(true);
    textbox_multiline->set_text(create_multiline_sample());
    page_scrolling->get_control_list().add(textbox_multiline);
    return page_scrolling;
}

void translator_window::listbox_entry_selection_changed(event_data_t &)
{
    label_status->set_text(U"Selected: " + listbox_entry->get_selected_item().value_or(U""));
}

void translator_window::combobox_frame_selection_changed(event_data_t &)
{
    if(!get_loaded())
    {
        return;
    }

    int64_t selected_index = combobox_frame->get_selected_index();

    if((selected_index < int64_t{0}) || (static_cast<uint64_t>(selected_index) >= static_cast<uint64_t>(FRAME_ORDER.size())))
    {
        return;
    }

    try
    {
        reparent(reference_object_t{FRAME_ORDER[static_cast<size_t>(selected_index)], 0u}, true);
        label_status->set_text(U"Frame changed; world pose preserved");
    }
    catch(const engine_error &error)
    {
        label_status->set_text(convert_str_to_u32str(error.what()));
        auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), get_reference_object().type);

        if(iterator != FRAME_ORDER.end())
        {
            combobox_frame->set_selected_index(static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
        }
    }
}

translator_window::translator_window(const u32string &name) : window(name)
{
    set_title(U"Translator / independent instance");
    set_rect(WINDOW_RECTANGLE);
    auto label_caption = make_shared<label>(U"label_caption");
    label_caption->set_rect(CAPTION_RECTANGLE);
    label_caption->set_text(U"Live tools / multi-window experiment");
    get_control_list().add(label_caption);
    auto textbox_text = make_shared<textbox>(U"textbox_text");
    textbox_text->set_rect(TEXT_RECTANGLE);
    textbox_text->set_text(U"Hello VR");
    get_control_list().add(textbox_text);
    auto label_frame = make_shared<label>(U"label_frame");
    label_frame->set_rect(FRAME_LABEL_RECTANGLE);
    label_frame->set_text(U"Reference frame");
    get_control_list().add(label_frame);
    combobox_frame = make_shared<combobox>(U"combobox_frame");
    combobox_frame->set_rect(FRAME_SELECTOR_RECTANGLE);
    combobox_frame->set_item_list({U"World", U"Left controller", U"Right controller", U"Head", U"Body"});
    get_control_list().add(combobox_frame);
    listbox_entry = make_shared<listbox>(U"listbox_entry");
    listbox_entry->set_rect(ENTRY_RECTANGLE);
    listbox_entry->set_item_list({U"Original text", U"Translation", U"Diagnostics", U"History", U"Session overview", U"Controller tracking", U"Window position", U"Window rotation", U"Reference object", U"Body calibration", U"Input routing", U"Keyboard layout", U"Input method", U"Font preview", U"Color preview", U"Drawing command", U"Frame timing", U"Connection state", U"Resource usage", U"Scroll boundary"});
    get_control_list().add(listbox_entry);
    auto button_dialog = make_shared<button>(U"button_dialog");
    button_dialog->set_rect(DIALOG_BUTTON_RECTANGLE);
    button_dialog->set_text(U"Open modal settings");
    get_control_list().add(button_dialog);
    auto button_duplicate = make_shared<button>(U"button_duplicate");
    button_duplicate->set_rect(DUPLICATE_BUTTON_RECTANGLE);
    button_duplicate->set_text(U"New instance");
    get_control_list().add(button_duplicate);
    label_status = make_shared<label>(U"label_status");
    label_status->set_rect(STATUS_RECTANGLE);
    label_status->set_text(U"Ready | both pointers have independent state");
    get_control_list().add(label_status);
    auto tab_local = make_shared<tabcontrol>(U"tab_local");
    tab_local->set_rect(TAB_RECTANGLE);
    tab_local->tabpage_list.add(create_text_page(), U"Native text editing");
    tab_local->tabpage_list.add(create_custom_page(), U"Custom drawing / input");
    tab_local->tabpage_list.add(create_scrolling_page(), U"Multiline / scrolling");
    get_control_list().add(tab_local);

    combobox_frame->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        combobox_frame_selection_changed(event);
    };

    listbox_entry->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        listbox_entry_selection_changed(event);
    };
}

void translator_window::select_reference_object(const reference_object_t &reference)
{
    auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), reference.type);
    combobox_frame->set_selected_index((iterator == FRAME_ORDER.end()) ? int64_t{0} : static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
    set_reference_object(reference);
}

void translator_window::set_status_text(const u32string &text)
{
    label_status->set_text(text);
}