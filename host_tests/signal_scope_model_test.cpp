#include "../src/app/app_11/signal_scope_model.h"

#include <cassert>
#include <cmath>

int main()
{
    using namespace signal_scope;
    const uint8_t wifi_address[6] = {1, 2, 3, 4, 5, 6};
    const uint8_t ble_address[6] = {6, 5, 4, 3, 2, 1};
    WifiTable wifi{};
    BleTable ble{};
    wifi = with_wifi_observation(wifi, wifi_address, -45, 6, "Guest_WiFi", 1000);
    wifi = with_wifi_observation(wifi, wifi_address, -55, 6, "Guest_WiFi", 2000);
    ble = with_ble_observation(ble, ble_address, -70, 2000, "Tag");
    assert(wifi[0].rssi == -55 && !wifi[1].valid);
    assert(ble[0].name[0] == 'T');
    auto signals = ranked_signals(wifi, ble, 2000);
    assert(signals.count == 2 && signals.items[0].radio == Radio::Wifi);
    assert(selected_rank(signals, &signals.items[1], 0) == 1);
    assert(stepped_rank(1, 1, 2) == 0);
    assert(stepped_rank(0, -1, 2) == 1);
    const auto near = star_visual(signals.items[0]);
    auto weaker = signals.items[0];
    weaker.observation.rssi = -90;
    const auto far = star_visual(weaker);
    const int near_r2 = (near.x - 160) * (near.x - 160) + (near.y - 100) * (near.y - 100);
    const int far_r2 = (far.x - 160) * (far.x - 160) + (far.y - 100) * (far.y - 100);
    assert(near_r2 < far_r2 && near.radius > far.radius);
    assert(hit_signal(signals, near.x, near.y) == 0);
    assert(swipe_step(120, 170, 122, 100) == 1);
    assert(swipe_step(120, 100, 122, 170) == -1);
    assert(swipe_step(120, 100, 122, 115) == 0);
    assert(ranked_signals(wifi, ble, 22001).count == 0);

    const uint8_t advertisement[] = {4, 0x09, 'C', 'a', 't'};
    assert(ble_advertised_name(advertisement, sizeof(advertisement))[0] == 'C');
    assert(opposite_angle(210) == 30);
    assert(std::fabs(vertical_turn_rate(0, 0, 90, 0, 0, 1) - 90) < 0.01f);
    BearingBins bins{};
    for (int angle = 0; angle < 360; angle += 22) {
        const int rssi = angle == 198 || angle == 220 ? -67 : -48;
        bins = with_bearing_sample(bins, angle, rssi);
    }
    const auto estimate = estimate_bearing(bins, 360);
    assert(estimate.ready);
    assert(estimate.signal_angle >= 15 && estimate.signal_angle <= 55);
    assert(!estimate_bearing(bins, 180).ready);
    BearingBins isolated{};
    for (int angle = 0; angle < 360; angle += 22)
        isolated = with_bearing_sample(isolated, angle, angle == 198 ? -67 : -48);
    assert(!estimate_bearing(isolated, 360).ready);
}
