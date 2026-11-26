#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <span>
#include <vector>

class drawing_image;

struct design_file_metadata_t
{
    uint64_t last_write_time = 0u;
    uint64_t file_size = 0u;
    bool exists = false;

    bool operator==(const design_file_metadata_t &) const = default;
};

struct design_file_fingerprint_t
{
    design_file_metadata_t metadata;
    uint64_t hash = 0u;

    bool operator==(const design_file_fingerprint_t &) const = default;
};

struct design_file_snapshot_t
{
    design_file_fingerprint_t fingerprint;
    std::string text;
};

class design_file
{
    private:
        static std::atomic<uint64_t> sequence;

        static std::filesystem::path get_temporary_path(const std::filesystem::path &path);
        static uint64_t hash_data(std::span<const uint8_t> data);
        static void verify_fingerprint(const std::filesystem::path &path, const design_file_fingerprint_t *expected);

    public:
        static std::filesystem::path get_actual_path(const std::filesystem::path &path);
        static bool is_same_path(const std::filesystem::path &first, const std::filesystem::path &second);
        static design_file_metadata_t get_metadata(const std::filesystem::path &path);
        static std::optional<design_file_snapshot_t> inspect_file(const std::filesystem::path &path, const std::optional<design_file_fingerprint_t> &previous, bool debounce);
        static std::string read_text(const std::filesystem::path &path);
        static bool write_text(const std::filesystem::path &path, const std::string &text, bool replace = true, design_file_fingerprint_t *fingerprint = nullptr, const design_file_fingerprint_t *expected = nullptr);
        static bool write_data(const std::filesystem::path &path, std::span<const uint8_t> data, bool replace = true, design_file_fingerprint_t *fingerprint = nullptr, const design_file_fingerprint_t *expected = nullptr);
        static void move_text(const std::filesystem::path &source, const std::filesystem::path &target, const std::string &text, design_file_fingerprint_t *fingerprint = nullptr, const design_file_fingerprint_t *expected = nullptr);
        static std::vector<uint8_t> encode_bitmap(const drawing_image &image);
};