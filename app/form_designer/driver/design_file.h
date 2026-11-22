#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <span>
#include <vector>

class drawing_image;

class design_file
{
    private:
        static std::atomic<uint64_t> sequence;

        static std::filesystem::path get_temporary_path(const std::filesystem::path &path);

    public:
        static std::filesystem::path get_actual_path(const std::filesystem::path &path);
        static std::string read_text(const std::filesystem::path &path);
        static bool write_text(const std::filesystem::path &path, const std::string &text, bool replace = true);
        static bool write_data(const std::filesystem::path &path, std::span<const uint8_t> data, bool replace = true);
        static void move_text(const std::filesystem::path &source, const std::filesystem::path &target, const std::string &text);
        static std::vector<uint8_t> encode_bitmap(const drawing_image &image);
};