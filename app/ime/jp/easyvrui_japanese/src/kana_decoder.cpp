#include "kana_decoder.h"
#include "application_support.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <queue>
#include <set>
#include <tuple>

using namespace std;
using namespace japanese_ime_support;

kana_decoder::kana_decoder(const filesystem::path &resource_directory, const filesystem::path &user_directory) : history_path(user_directory / "selection.tsv")
{
    static_assert(sizeof(entry_t) == 16u);
    auto file = resource_directory / "dictionary.bin";
    ifstream stream(file, ios::binary);
    array<uint32_t, 4> header{};
    stream.read(reinterpret_cast<char *>(header.data()), sizeof(header));
    static constexpr uint32_t MAGIC = 0x3144504au;
    JAPANESE_IME_REQUIRE(stream && (header[0] == MAGIC), easyvrui::error_key_t::operation_failed, "load_dictionary");
    dimension = header[2];
    JAPANESE_IME_REQUIRE((dimension != 0u) && (dimension <= numeric_limits<uint16_t>::max()), easyvrui::error_key_t::operation_failed, "load_connection");
    size_t stride = (dimension + 7u) / 8u;
    size_t expected = (((sizeof(header) + (static_cast<size_t>(header[1]) * sizeof(entry_t))) + ((dimension * dimension) * sizeof(uint16_t))) + (dimension * stride)) + header[3];
    JAPANESE_IME_REQUIRE(filesystem::file_size(file) == expected, easyvrui::error_key_t::operation_failed, "load_dictionary_size");
    entry_list.resize(header[1]);
    matrix.resize(dimension * dimension);
    boundary_buffer.resize(dimension * stride);
    pool.resize(header[3]);
    stream.read(reinterpret_cast<char *>(entry_list.data()), static_cast<streamsize>(entry_list.size() * sizeof(entry_t)));
    stream.read(reinterpret_cast<char *>(matrix.data()), static_cast<streamsize>(matrix.size() * sizeof(uint16_t)));
    stream.read(reinterpret_cast<char *>(boundary_buffer.data()), static_cast<streamsize>(boundary_buffer.size()));
    stream.read(pool.data(), static_cast<streamsize>(pool.size()));
    JAPANESE_IME_REQUIRE((stream && !pool.empty()) && (pool.back() == '\0'), easyvrui::error_key_t::operation_failed, "load_dictionary_data");
    ifstream history(history_path, ios::binary);
    string line;
    uintmax_t complete_size = 0u;

    while(getline(history, line))
    {
        if(history.eof())
        {
            history.close();
            filesystem::resize_file(history_path, complete_size);
            break;
        }

        complete_size += line.size() + size_t{1u};
        history_count++;
        size_t tab = line.find('\t');

        if(tab != string::npos)
        {
            auto &selection = history_map[convert_str_to_u32str(line.substr(0u, tab))];
            selection.push_back(convert_str_to_u32str(line.substr(tab + 1u)));

            if(selection.size() > HISTORY_LIMIT)
            {
                selection.erase(selection.begin());
            }
        }
    }
}

string_view kana_decoder::get_string(uint32_t offset) const
{
    JAPANESE_IME_REQUIRE(offset < pool.size(), easyvrui::error_key_t::operation_failed, "dictionary_offset");
    return string_view(pool.data() + offset);
}

int32_t kana_decoder::get_cost(uint16_t right, uint16_t left) const
{
    JAPANESE_IME_REQUIRE((left < dimension) && (right < dimension), easyvrui::error_key_t::operation_failed, "connection_index");
    return matrix[(static_cast<size_t>(right) * dimension) + left];
}

bool kana_decoder::has_boundary(uint16_t right, uint16_t left) const
{
    size_t stride = (dimension + 7u) / 8u;
    return (boundary_buffer[(static_cast<size_t>(right) * stride) + (left / 8u)] & (1u << (left % 8u))) != 0u;
}

vector<conversion_segment_t> kana_decoder::decode_reading(const u32string &reading, size_t limit, vector<u32string> &candidate_list, uint16_t initial, uint16_t final) const
{
    struct node_t
    {
        size_t start;
        size_t end;
        uint16_t left;
        uint16_t right;
        int32_t cost;
        string_view surface;
        int64_t prefix;
        size_t parent;
    };

    vector<node_t> node_list{{0u, 0u, 0u, initial, 0, {}, 0, 0u}};
    vector<vector<size_t>> ending(reading.size() + 1u);
    ending.front().push_back(0u);

    auto append_node = [&](size_t start, size_t end, uint16_t left, uint16_t right, int32_t cost, string_view surface)
    {
        node_t node{start, end, left, right, cost, surface, numeric_limits<int64_t>::max(), 0u};

        for(size_t previous : ending[start])
        {
            const auto &parent = node_list[previous];
            int64_t score = (parent.prefix + get_cost(parent.right, left)) + cost;

            if(score < node.prefix)
            {
                node.prefix = score;
                node.parent = previous;
            }
        }

        ending[end].push_back(node_list.size());
        node_list.push_back(node);
    };

    vector<string> scalar_list;

    for(char32_t c : reading)
    {
        scalar_list.push_back(convert_u32str_to_str(u32string(1u, c)));
    }

    for(size_t start = 0u;start < reading.size();start++)
    {
        string key;
        auto first = entry_list.begin();

        for(size_t end = start;end < reading.size();end++)
        {
            key += scalar_list[end];

            first = lower_bound(first, entry_list.end(), key, [this](const entry_t &entry, const string &value)
            {
                return get_string(entry.reading) < value;
            });

            if((first == entry_list.end()) || !get_string(first->reading).starts_with(key))
            {
                break;
            }

            while((first != entry_list.end()) && (get_string(first->reading) == key))
            {
                auto surface = get_string(first->surface);
                int32_t cost = first->cost;
                // Directional motion followed by a conjugation of てくる.
                static constexpr int32_t MOTION_COLLOCATION_BONUS = 1600;

                if(surface == "行っ")
                {
                    u32string_view suffix((reading.data() + end) + 1u, (reading.size() - end) - 1u);

                    if((suffix.starts_with(U"てき") || suffix.starts_with(U"てくる")) || suffix.starts_with(U"てこ"))
                    {
                        cost -= MOTION_COLLOCATION_BONUS;
                    }
                }

                append_node(start, end + 1u, first->left, first->right, cost, surface);
                first++;
            }
        }

        static constexpr int32_t UNKNOWN_COST = 20000;
        append_node(start, start + 1u, 0u, 0u, UNKNOWN_COST, scalar_list[start]);
    }

    if(reading.empty())
    {
        return {};
    }

    // EOS has no surface and uses the following segment's left context.
    ending.emplace_back();
    append_node(reading.size(), reading.size() + 1u, final, 0u, 0, {});
    vector<size_t> path;

    for(size_t id = node_list.back().parent;id != 0u;id = node_list[id].parent)
    {
        path.push_back(id);
    }

    vector<conversion_segment_t> result;

    for(auto it = path.rbegin();it != path.rend();it++)
    {
        const auto &node = node_list[*it];

        if(result.empty() || has_boundary(result.back().right, node.left))
        {
            result.push_back({{}, {}, node.left, node.right, false});
        }

        auto &segment = result.back();
        segment.right = node.right;
        segment.reading.append(reading, node.start, node.end - node.start);
        segment.text += convert_str_to_u32str(string(node.surface));
    }

    if(limit == 0u)
    {
        return result;
    }

    // Reverse A*: prefix is the exact Viterbi cost from BOS to this node.

    struct path_t
    {
        size_t id;
        size_t next;
        int64_t suffix;
    };

    vector<path_t> trace{{node_list.size() - 1u, 0u, 0}};
    using queue_item_t = pair<int64_t, size_t>;
    priority_queue<queue_item_t, vector<queue_item_t>, greater<queue_item_t>> agenda;
    agenda.emplace(node_list.back().prefix, 0u);
    set<u32string> seen;
    static constexpr size_t EXPANSION_LIMIT = 1024u;
    static constexpr size_t TRACE_LIMIT = 65536u;

    for(size_t step = 0u;(!agenda.empty() && (step < EXPANSION_LIMIT)) && (candidate_list.size() < limit);step++)
    {
        size_t pointer = agenda.top().second;
        agenda.pop();
        const auto current = trace[pointer];
        const auto &node = node_list[current.id];

        if(current.id == 0u)
        {
            string text;

            for(size_t i = current.next;i != 0u;i = trace[i].next)
            {
                text += node_list[trace[i].id].surface;
            }

            auto surface = convert_str_to_u32str(text);

            if(seen.insert(surface).second)
            {
                candidate_list.push_back(move(surface));
            }

            continue;
        }

        for(size_t previous : ending[node.start])
        {
            const auto &parent = node_list[previous];
            int64_t suffix = (current.suffix + node.cost) + get_cost(parent.right, node.left);

            if(trace.size() >= TRACE_LIMIT)
            {
                break;
            }

            agenda.emplace(parent.prefix + suffix, trace.size());
            trace.push_back({previous, pointer, suffix});
        }
    }

    return result;
}

void kana_decoder::append_homophone(const u32string &reading, uint16_t initial, uint16_t final, vector<u32string> &candidate_list) const
{
    string key = convert_u32str_to_str(reading);

    auto first = lower_bound(entry_list.begin(), entry_list.end(), key, [this](const entry_t &entry, const string &value)
    {
        return get_string(entry.reading) < value;
    });

    vector<pair<int32_t, string_view>> option_list;

    while((first != entry_list.end()) && (get_string(first->reading) == key))
    {
        option_list.emplace_back((get_cost(initial, first->left) + first->cost) + get_cost(first->right, final), get_string(first->surface));
        first++;
    }

    sort(option_list.begin(), option_list.end());
    set<u32string> seen(candidate_list.begin(), candidate_list.end());

    for(const auto &[cost, surface] : option_list)
    {
        auto text = convert_str_to_u32str(string(surface));

        if(seen.insert(text).second)
        {
            candidate_list.push_back(move(text));
        }
    }
}

void kana_decoder::append_prediction(const u32string &reading, vector<u32string> &candidate_list) const
{
    if(reading.empty())
    {
        return;
    }

    string prefix = convert_u32str_to_str(reading);

    auto first = upper_bound(entry_list.begin(), entry_list.end(), prefix, [this](const string &key, const entry_t &entry)
    {
        return key < get_string(entry.reading);
    });

    // All UTF-8 continuations sort below 0xff. The interval contains only longer readings.
    string upper = prefix;
    upper.push_back(static_cast<char>(0xffu));

    auto last = lower_bound(first, entry_list.end(), upper, [this](const entry_t &entry, const string &key)
    {
        return get_string(entry.reading) < key;
    });

    static constexpr size_t BLOCK_SIZE = 128u;
    static constexpr size_t PREDICTION_COUNT = 3u;
    vector<pair<int32_t, string_view>> suggestion_list;
    set<string> excluded;

    for(const auto &text : candidate_list)
    {
        excluded.insert(convert_u32str_to_str(text));
    }

    size_t start = static_cast<size_t>(first - entry_list.begin());
    size_t end = static_cast<size_t>(last - entry_list.begin());

    while(start < end)
    {
        bool full_block = ((start % BLOCK_SIZE) == 0u) && ((end - start) >= BLOCK_SIZE);
        size_t count = full_block ? BLOCK_SIZE : size_t{1u};

        for(size_t index = 0u;index < count;index++)
        {
            size_t offset = full_block ? entry_list[start + index].prediction_offset : size_t{0u};
            JAPANESE_IME_REQUIRE(offset < count, easyvrui::error_key_t::operation_failed, "prediction_offset");
            const auto &entry = entry_list[start + offset];
            int32_t score = (get_cost(0u, entry.left) + entry.cost) + get_cost(entry.right, 0u);

            if((suggestion_list.size() == PREDICTION_COUNT) && (score >= suggestion_list.back().first))
            {
                // The compiler stores this block's entry indices in ascending BOS-to-EOS cost order.
                break;
            }

            auto surface = get_string(entry.surface);

            if(excluded.contains(string(surface)))
            {
                continue;
            }

            auto duplicate = find_if(suggestion_list.begin(), suggestion_list.end(), [surface](const auto &item)
            {
                return item.second == surface;
            });

            if(duplicate != suggestion_list.end())
            {
                duplicate->first = min(duplicate->first, score);
            }
            else
            {
                suggestion_list.emplace_back(score, surface);
            }

            sort(suggestion_list.begin(), suggestion_list.end());

            if(suggestion_list.size() > PREDICTION_COUNT)
            {
                suggestion_list.pop_back();
            }
        }

        start += count;
    }

    auto position = candidate_list.begin() + static_cast<ptrdiff_t>(min(size_t{1u}, candidate_list.size()));

    for(const auto &[cost, surface] : suggestion_list)
    {
        position = candidate_list.insert(position, convert_str_to_u32str(string(surface)));
        position++;
    }
}

void kana_decoder::rank_candidate(const u32string &reading, vector<u32string> &candidate_list) const
{
    auto found = history_map.find(reading);

    if(found == history_map.end())
    {
        return;
    }

    const auto &history = found->second;
    map<u32string, size_t> weight;

    for(size_t i = 0u;i < history.size();i++)
    {
        weight[history[i]] += i + 1u;
    }

    // One recent choice can resolve a close homophone. Repetition can lift a word by up to one page.
    static constexpr size_t MAXIMUM_RANK_BOOST = 9u;
    map<u32string, int64_t> rank;

    for(size_t index = 0u;index < candidate_list.size();index++)
    {
        const auto &text = candidate_list[index];
        size_t bonus = min(MAXIMUM_RANK_BOOST, weight[text] * size_t{2u});
        rank[text] = static_cast<int64_t>(index) - static_cast<int64_t>(bonus);
    }

    stable_sort(candidate_list.begin(), candidate_list.end(), [&](const auto &left, const auto &right)
    {
        return rank.at(left) < rank.at(right);
    });
}

void kana_decoder::compact_history()
{
    static constexpr size_t COMPACTION_INTERVAL = 512u;

    if((history_count < COMPACTION_INTERVAL) || ((history_count % COMPACTION_INTERVAL) != 0u))
    {
        return;
    }

    auto temporary = history_path;
    temporary += ".tmp";
    ofstream stream(temporary, ios::binary | ios::trunc);
    size_t count = 0u;

    for(const auto &[reading, selection] : history_map)
    {
        for(const auto &text : selection)
        {
            (((stream << convert_u32str_to_str(reading)) << '\t') << convert_u32str_to_str(text)) << '\n';
            count++;
        }
    }

    stream.close();

    if(stream)
    {
        error_code error;
        filesystem::rename(temporary, history_path, error);

        if(!error)
        {
            history_count = count;
        }
    }
}

void kana_decoder::learn_candidate(const u32string &reading, const u32string &text)
{
    if((reading.find_first_of(U"\r\n\t") != u32string::npos) || (text.find_first_of(U"\r\n\t") != u32string::npos))
    {
        return;
    }

    auto &selection = history_map[reading];
    selection.push_back(text);

    if(selection.size() > HISTORY_LIMIT)
    {
        selection.erase(selection.begin());
    }

    filesystem::create_directories(history_path.parent_path());
    ofstream stream(history_path, ios::binary | ios::app);
    (((stream << convert_u32str_to_str(reading)) << '\t') << convert_u32str_to_str(text)) << '\n';
    stream.close();
    JAPANESE_IME_REQUIRE(stream, easyvrui::error_key_t::operation_failed, "save_selection");
    history_count++;
    compact_history();
}