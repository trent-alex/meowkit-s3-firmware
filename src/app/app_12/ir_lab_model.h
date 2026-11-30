#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "ir_lab_weights.h"

namespace ir_lab {

constexpr size_t InputCount = 16;
constexpr size_t HiddenCount = 8;
constexpr size_t ClassCount = 3;
using Durations = std::array<uint32_t, InputCount>;
using Input = std::array<float, InputCount>;

struct Trace {
    Input input{};
    std::array<float, HiddenCount> hidden{};
    std::array<float, ClassCount> logits{};
    std::array<float, ClassCount> probability{};
    size_t prediction = 0;
};

inline const char* class_name(size_t index) {
    constexpr const char* Names[ClassCount] = {"NEC-like", "Sony-like", "Other"};
    return index < ClassCount ? Names[index] : "Unknown";
}

inline Input tensor_from_timings(const uint32_t* durations, size_t count) {
    Input values{};
    if (!durations) return values;
    for (size_t i = 0; i < InputCount && i < count; ++i)
        values[i] = float(durations[i] > 10000 ? 10000 : durations[i]) / 10000.0f;
    return values;
}

inline Trace infer(const Input& input) {
    Trace trace{};
    trace.input = input;
    for (size_t unit = 0; unit < HiddenCount; ++unit) {
        float sum = weights::b1[unit];
        for (size_t i = 0; i < InputCount; ++i)
            sum += weights::w1[unit][i] * input[i];
        trace.hidden[unit] = std::tanh(sum);
    }
    float peak = -1e30f;
    for (size_t klass = 0; klass < ClassCount; ++klass) {
        float sum = weights::b2[klass];
        for (size_t unit = 0; unit < HiddenCount; ++unit)
            sum += weights::w2[klass][unit] * trace.hidden[unit];
        trace.logits[klass] = sum;
        if (sum > peak) peak = sum;
    }
    float total = 0;
    for (size_t klass = 0; klass < ClassCount; ++klass) {
        trace.probability[klass] = std::exp(trace.logits[klass] - peak);
        total += trace.probability[klass];
    }
    for (auto& value : trace.probability) value /= total;
    for (size_t klass = 1; klass < ClassCount; ++klass)
        if (trace.probability[klass] > trace.probability[trace.prediction]) trace.prediction = klass;
    return trace;
}

inline Trace infer_timings(const uint32_t* durations, size_t count) {
    return infer(tensor_from_timings(durations, count));
}

inline Durations demo_timings(size_t index) {
    constexpr Durations Demos[ClassCount] = {
        {9000, 4500, 560, 560, 560, 1690, 560, 560, 560, 1690, 560, 1690, 560, 560, 560, 1690},
        {2400, 600, 600, 600, 1200, 600, 600, 600, 1200, 600, 1200, 600, 600, 600, 1200, 600},
        {870, 1810, 2310, 750, 1450, 2900, 1020, 740, 3250, 810, 540, 2100, 1310, 500, 2800, 960},
    };
    return Demos[index < ClassCount ? index : 2];
}

} // namespace ir_lab
