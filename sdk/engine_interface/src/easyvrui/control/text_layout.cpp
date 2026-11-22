#include "text_layout.h"
#include <algorithm>

namespace easyvrui
{
    using namespace std;

    void build_text_line_list(const u32string &text, bool multiline, optional<double> wrap_width, const vector<uint64_t> &boundary_list, const function<double(const u32string &)> &measure, vector<text_line_t> &line_list)
    {
        line_list.clear();
        size_t start = 0u;

        for(size_t end = 0u;end <= text.size();end++)
        {
            if((end != text.size()) && (!multiline || (text[end] != U'\n')))
            {
                continue;
            }

            if(!wrap_width || (start == end))
            {
                line_list.push_back(text_line_t{start, end, measure(text.substr(start, end - start))});
            }
            else
            {
                auto first = lower_bound(boundary_list.begin(), boundary_list.end(), static_cast<uint64_t>(start));
                auto last = lower_bound(first, boundary_list.end(), static_cast<uint64_t>(end));

                while(first < last)
                {
                    start = static_cast<size_t>(*first);

                    auto get_width = [&](ptrdiff_t count)
                    {
                        return measure(text.substr(start, static_cast<size_t>(first[count]) - start));
                    };

                    ptrdiff_t remaining = last - first;
                    ptrdiff_t fit = 1;
                    double width = get_width(fit);

                    if(width <= (*wrap_width))
                    {
                        ptrdiff_t limit = min(remaining, fit + min(fit, remaining - fit));

                        while(limit > fit)
                        {
                            double next_width = get_width(limit);

                            if(next_width > (*wrap_width))
                            {
                                break;
                            }

                            fit = limit;
                            width = next_width;
                            limit = fit + min(fit, remaining - fit);
                        }

                        while((limit - fit) > 1)
                        {
                            ptrdiff_t middle = fit + ((limit - fit) / 2);
                            double next_width = get_width(middle);

                            if(next_width <= (*wrap_width))
                            {
                                fit = middle;
                                width = next_width;
                            }
                            else
                            {
                                limit = middle;
                            }
                        }
                    }

                    first += fit;
                    line_list.push_back(text_line_t{start, static_cast<size_t>(*first), width});
                }
            }

            start = end + size_t{1u};
        }
    }

    double get_text_alignment_offset(double space, horizontal_alignment_t alignment)
    {
        if(alignment == horizontal_alignment_t::right)
        {
            return space;
        }

        return (alignment == horizontal_alignment_t::center) ? (space * 0.5) : 0.0;
    }

    double get_text_alignment_offset(double space, vertical_alignment_t alignment)
    {
        if(alignment == vertical_alignment_t::bottom)
        {
            return space;
        }

        return (alignment == vertical_alignment_t::center) ? (space * 0.5) : 0.0;
    }
}