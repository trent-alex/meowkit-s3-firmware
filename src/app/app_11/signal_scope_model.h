#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace signal_scope {

constexpr size_t MAX_WIFI = 24;
constexpr size_t MAX_BLE = 32;
constexpr size_t MAX_SIGNALS = MAX_WIFI + MAX_BLE;
constexpr size_t BEARING_BINS = 16;

enum class Radio : uint8_t { Wifi, Ble };
using Address = std::array<uint8_t, 6>;
using Name = std::array<char, 33>;

inline Name copied_name(const char* text)
{
    Name name{};
    if (!text) return name;
    size_t i = 0;
    while (i + 1 < name.size() && text[i]) { name[i] = text[i]; ++i; }
    return name;
}

inline Address copied_address(const uint8_t address[6])
{
    Address result{};
    if (address) for (size_t i = 0; i < result.size(); ++i) result[i] = address[i];
    return result;
}

struct Observation {
    Address address{};
    Name name{};
    int8_t rssi = -127;
    uint8_t channel = 0;
    uint32_t seen_ms = 0;
    bool valid = false;
};

using WifiTable = std::array<Observation, MAX_WIFI>;
using BleTable = std::array<Observation, MAX_BLE>;

inline WifiTable with_wifi_observation(WifiTable table, const uint8_t address[6],
                                       int8_t rssi, uint8_t channel,
                                       const char* name, uint32_t now_ms)
{
    if (!address) return table;
    const auto key = copied_address(address);
    size_t slot = table.size();
    for (size_t i = 0; i < table.size(); ++i) {
        if (table[i].valid && table[i].address == key) { slot = i; break; }
        if (!table[i].valid && slot == table.size()) slot = i;
    }
    if (slot == table.size()) {
        slot = 0;
        for (size_t i = 1; i < table.size(); ++i)
            if (table[i].rssi < table[slot].rssi) slot = i;
        if (rssi <= table[slot].rssi) return table;
    }
    table[slot] = {key, copied_name(name), rssi, channel, now_ms, true};
    return table;
}

inline BleTable with_ble_observation(BleTable table, const uint8_t address[6],
                                     int8_t rssi, uint32_t now_ms,
                                     const char* name = nullptr)
{
    if (!address) return table;
    const auto key = copied_address(address);
    size_t slot = table.size();
    for (size_t i = 0; i < table.size(); ++i) {
        if (table[i].valid && table[i].address == key) { slot = i; break; }
        if (!table[i].valid && slot == table.size()) slot = i;
    }
    if (slot == table.size()) {
        slot = 0;
        for (size_t i = 1; i < table.size(); ++i)
            if (uint32_t(now_ms - table[i].seen_ms) >
                uint32_t(now_ms - table[slot].seen_ms)) slot = i;
    }
    const Name observed_name = copied_name(name);
    const Name retained_name = table[slot].valid && table[slot].address == key
                                   ? table[slot].name : Name{};
    table[slot] = {key, observed_name[0] ? observed_name : retained_name,
                   rssi, 0, now_ms, true};
    return table;
}

inline Name ble_advertised_name(const uint8_t* data, size_t length)
{
    Name name{};
    if (!data) return name;
    for (size_t offset = 0; offset < length;) {
        const size_t field_length = data[offset];
        if (!field_length || offset + 1 + field_length > length) break;
        const uint8_t type = data[offset + 1];
        if (type == 0x09 || (type == 0x08 && !name[0])) {
            const size_t chars = field_length - 1 < name.size() - 1
                                     ? field_length - 1 : name.size() - 1;
            for (size_t i = 0; i < chars; ++i)
                name[i] = char(data[offset + 2 + i]);
            name[chars] = 0;
            if (type == 0x09) return name;
        }
        offset += field_length + 1;
    }
    return name;
}

inline bool is_fresh(const Observation& item, uint32_t now_ms, uint32_t ttl_ms)
{
    return item.valid && uint32_t(now_ms - item.seen_ms) <= ttl_ms;
}

struct Signal {
    Radio radio = Radio::Wifi;
    Observation observation{};
};

struct SignalList {
    std::array<Signal, MAX_SIGNALS> items{};
    size_t count = 0;
};

inline bool same_signal(const Signal& a, const Signal& b)
{
    return a.radio == b.radio &&
           a.observation.address == b.observation.address;
}

inline SignalList ranked_signals(const WifiTable& wifi, const BleTable& ble,
                                 uint32_t now_ms)
{
    SignalList list{};
    auto insert = [&](Radio radio, const Observation& observation) {
        size_t at = list.count++;
        while (at > 0 && list.items[at - 1].observation.rssi < observation.rssi) {
            list.items[at] = list.items[at - 1];
            --at;
        }
        list.items[at] = {radio, observation};
    };
    for (const auto& item : wifi) if (is_fresh(item, now_ms, 20000)) insert(Radio::Wifi, item);
    for (const auto& item : ble) if (is_fresh(item, now_ms, 10000)) insert(Radio::Ble, item);
    return list;
}

inline int selected_rank(const SignalList& list, const Signal* selected, int fallback)
{
    if (!list.count) return -1;
    if (selected) for (size_t i = 0; i < list.count; ++i)
        if (same_signal(list.items[i], *selected)) return int(i);
    if (fallback < 0) return 0;
    return fallback >= int(list.count) ? int(list.count - 1) : fallback;
}

inline int stepped_rank(int current, int step, size_t count)
{
    if (!count) return -1;
    const int base = current < 0 ? 0 : current;
    return (base + step % int(count) + int(count)) % int(count);
}

inline int strength_percent(int rssi)
{
    const int percent = (rssi + 95) * 100 / 60;
    return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

struct StarVisual { int x; int y; int radius; uint8_t hue; bool ring; bool moon; };

inline StarVisual star_visual(const Signal& signal)
{
    static constexpr int8_t dx[16] = {100, 92, 71, 38, 0, -38, -71, -92,
                                      -100, -92, -71, -38, 0, 38, 71, 92};
    static constexpr int8_t dy[16] = {0, 38, 71, 92, 100, 92, 71, 38,
                                      0, -38, -71, -92, -100, -92, -71, -38};
    uint32_t hash = signal.radio == Radio::Wifi ? 2166136261u : 334214467u;
    for (uint8_t b : signal.observation.address) hash = (hash ^ b) * 16777619u;
    const int strength = strength_percent(signal.observation.rssi);
    const int distance = 58 - 43 * strength / 100;
    const int slot = int(hash & 15u);
    return {160 + distance * dx[slot] / 100,
            100 + distance * dy[slot] / 100,
            2 + strength * 5 / 100,
            uint8_t((hash >> 5) & 3u),
            ((hash >> 8) & 7u) == 0u,
            ((hash >> 12) & 7u) == 0u};
}

inline int hit_signal(const SignalList& list, int x, int y)
{
    int best = -1;
    int best_d2 = 15 * 15 + 1;
    for (size_t i = 0; i < list.count; ++i) {
        const auto star = star_visual(list.items[i]);
        const int dx = x - star.x, dy = y - star.y;
        const int d2 = dx * dx + dy * dy;
        if (d2 < best_d2) { best_d2 = d2; best = int(i); }
    }
    return best;
}

// Positive means next (upward swipe), negative means previous.
inline int swipe_step(int start_x, int start_y, int end_x, int end_y)
{
    const int dx = end_x - start_x, dy = end_y - start_y;
    if (dx < -60 || dx > 60) return 0;
    if (dy <= -28) return 1;
    if (dy >= 28) return -1;
    return 0;
}

inline int normalized_angle(int degrees)
{
    int result = degrees % 360;
    return result < 0 ? result + 360 : result;
}

inline int opposite_angle(int degrees) { return normalized_angle(degrees + 180); }

inline float vertical_turn_rate(float gx, float gy, float gz,
                                float ax, float ay, float az)
{
    const float norm = std::sqrt(ax * ax + ay * ay + az * az);
    return norm < 0.5f ? 0.0f : (gx * ax + gy * ay + gz * az) / norm;
}

struct BearingBin { int32_t rssi_sum = 0; int32_t angle_sum = 0; uint16_t count = 0; };
using BearingBins = std::array<BearingBin, BEARING_BINS>;

inline BearingBins with_bearing_sample(BearingBins bins, int angle, int rssi)
{
    const int normalized = normalized_angle(angle);
    auto& bin = bins[size_t(normalized * int(BEARING_BINS) / 360)];
    if (bin.count < 1000) {
        bin.rssi_sum += rssi;
        bin.angle_sum += normalized;
        ++bin.count;
    }
    return bins;
}

struct BearingEstimate {
    bool ready = false;
    int dip_angle = 0;
    int signal_angle = 0;
    int dip_rssi = -127;
    int peak_rssi = -127;
    int covered_bins = 0;
};

inline BearingEstimate estimate_bearing(const BearingBins& bins, float turn_degrees)
{
    BearingEstimate result{};
    int weakest = 127, strongest = -127, weakest_index = -1;
    int gap = 0, longest_gap = 0;
    for (size_t i = 0; i < bins.size() * 2; ++i) {
        const auto& bin = bins[i % bins.size()];
        if (!bin.count) {
            if (++gap > longest_gap) longest_gap = gap;
            continue;
        }
        gap = 0;
        if (i >= bins.size()) continue;
        ++result.covered_bins;
        const int mean = bin.rssi_sum / bin.count;
        if (mean < weakest) { weakest = mean; weakest_index = int(i); }
        if (mean > strongest) strongest = mean;
    }
    if (weakest_index < 0) return result;
    result.dip_rssi = weakest;
    result.peak_rssi = strongest;
    result.dip_angle = bins[size_t(weakest_index)].angle_sum /
                       bins[size_t(weakest_index)].count;
    result.signal_angle = opposite_angle(result.dip_angle);
    const auto& before = bins[(size_t(weakest_index) + bins.size() - 1) % bins.size()];
    const auto& after = bins[(size_t(weakest_index) + 1) % bins.size()];
    const int dip_threshold = strongest - (strongest - weakest) / 2;
    const bool supported_dip =
        (before.count && before.rssi_sum / before.count <= dip_threshold) ||
        (after.count && after.rssi_sum / after.count <= dip_threshold);
    result.ready = std::fabs(turn_degrees) >= 330.0f &&
                   result.covered_bins >= 12 && longest_gap <= 2 &&
                   strongest - weakest >= 8 && supported_dip;
    return result;
}

} // namespace signal_scope
