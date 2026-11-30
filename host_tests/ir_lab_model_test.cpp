#include "../src/app/app_12/ir_lab_model.h"
#include <cassert>
#include <cmath>

int main() {
    for (size_t label = 0; label < ir_lab::ClassCount; ++label) {
        const auto timings = ir_lab::demo_timings(label);
        const auto trace = ir_lab::infer_timings(timings.data(), timings.size());
        assert(trace.prediction == label);
        float total = 0;
        for (float value : trace.probability) total += value;
        assert(std::fabs(total - 1.0f) < 0.0001f);
    }
    const uint32_t oversized[] = {12000, 5000};
    const auto input = ir_lab::tensor_from_timings(oversized, 2);
    assert(input[0] == 1.0f && input[1] == 0.5f && input[2] == 0.0f);
    const auto empty = ir_lab::tensor_from_timings(nullptr, 16);
    assert(empty[0] == 0.0f);
}
