#pragma once

struct vec3_t
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    static bool is_equal(double left, double right);
    bool operator==(const vec3_t &other) const;
    vec3_t operator+(vec3_t b) const;
    vec3_t operator-(vec3_t b) const;
    vec3_t operator*(double scalar) const;
    double calculate_dot_product(vec3_t b) const;
    vec3_t calculate_cross_product(vec3_t b) const;
    double get_length() const;
    vec3_t get_normalized() const;
};