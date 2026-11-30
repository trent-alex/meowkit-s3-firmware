#include "signal_scope.h"

#include "../app_common/mk_tui.h"
#include "../../system/bluetooth_manager.h"
#include "../../ui/ui_wifi_bridge.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_gap_ble_api.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <atomic>
#include <cmath>

namespace {

using namespace signal_scope;
std::atomic<MOONCAKE::APPS::SignalScope*> s_scope{nullptr};
portMUX_TYPE s_bleMux = portMUX_INITIALIZER_UNLOCKED;
constexpr uint32_t SKY = 0x000000;
constexpr uint32_t PANEL = 0x101010;
constexpr uint32_t LINE = 0x777777;
constexpr uint32_t DIM = 0xB7B7B7;
constexpr uint32_t GOLD = 0xC8F000;
constexpr uint32_t PLANETS[4] = {0x4BE6EE, 0xFFB12C, 0xBC77F2, 0xC8F000};

esp_ble_scan_params_t scan_params()
{
    esp_ble_scan_params_t params{};
    params.scan_type = BLE_SCAN_TYPE_PASSIVE;
    params.own_addr_type = BLE_ADDR_TYPE_PUBLIC;
    params.scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL;
    params.scan_interval = 0x50;
    params.scan_window = 0x40;
    params.scan_duplicate = BLE_SCAN_DUPLICATE_DISABLE;
    return params;
}

void ble_gap(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param)
{
    auto* scope = s_scope.load();
    if (!scope || !param) return;
    if (event == ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT) {
        if (param->scan_param_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            if (esp_ble_gap_start_scanning(5) != ESP_OK) scope->setBleError();
        } else scope->setBleError();
    } else if (event == ESP_GAP_BLE_SCAN_START_COMPLETE_EVT) {
        if (param->scan_start_cmpl.status != ESP_BT_STATUS_SUCCESS) scope->setBleError();
    } else if (event == ESP_GAP_BLE_SCAN_RESULT_EVT) {
        if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT) {
            scope->recordBle(param->scan_rst.bda, param->scan_rst.rssi, millis(),
                             param->scan_rst.ble_adv,
                             size_t(param->scan_rst.adv_data_len) + param->scan_rst.scan_rsp_len);
        } else if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_CMPL_EVT) {
            if (esp_ble_gap_start_scanning(5) != ESP_OK) scope->setBleError();
        }
    }
}

void address_text(const Address& address, char out[18])
{
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
             address[0], address[1], address[2], address[3], address[4], address[5]);
}

const char* signal_name(const Signal& signal)
{
    if (signal.observation.name[0]) return signal.observation.name.data();
    return signal.radio == Radio::Wifi ? "Hidden access point" : "Unnamed BLE device";
}

template <typename LCD>
void chrome(LCD& lcd, const char* title, const char* right, const char* footer)
{
    lcd.fillScreen(SKY);
    lcd.drawFastHLine(0, 23, 320, LINE);
    lcd.drawFastHLine(0, 216, 320, LINE);
    lcd.setFont(&fonts::Font2);
    lcd.setTextColor(0xFFFFFF, SKY);
    lcd.setCursor(9, 5);
    lcd.print(title);
    lcd.setTextColor(GOLD, SKY);
    lcd.setCursor(185, 5);
    lcd.print(right);
    lcd.setTextColor(0xFFFFFF, SKY);
    lcd.setCursor(9, 222);
    lcd.print(footer);
}

template <typename LCD>
void draw_planet(LCD& lcd, const StarVisual& star, bool selected)
{
    const uint32_t color = PLANETS[star.hue];
    if (selected) {
        lcd.drawCircle(star.x, star.y, star.radius + 7, GOLD);
        lcd.drawFastHLine(star.x - star.radius - 10, star.y, 6, GOLD);
        lcd.drawFastHLine(star.x + star.radius + 5, star.y, 6, GOLD);
        lcd.drawFastVLine(star.x, star.y - star.radius - 10, 6, GOLD);
        lcd.drawFastVLine(star.x, star.y + star.radius + 5, 6, GOLD);
    }
    lcd.fillCircle(star.x, star.y, star.radius + 3, PANEL);
    lcd.fillCircle(star.x, star.y, star.radius, color);
    if (star.ring) {
        lcd.drawFastHLine(star.x - star.radius - 5, star.y, star.radius * 2 + 11, GOLD);
        lcd.drawFastHLine(star.x - star.radius - 3, star.y + 2, star.radius * 2 + 7, GOLD);
    }
    if (star.moon) lcd.fillCircle(star.x + star.radius + 8, star.y - star.radius - 5, 2, DIM);
}

template <typename LCD>
void draw_sky(LCD& lcd, const SignalList& list, int rank,
              bool wifi_scanning, bool wifi_error, bool ble_active, bool ble_error)
{
    char count[32];
    snprintf(count, sizeof(count), "%d/%u signals", rank + 1, unsigned(list.count));
    chrome(lcd, "CONSTELLATION", count, "Swipe up/down   A/tap: info   B: scan");
    lcd.setTextColor(DIM, SKY);
    lcd.setCursor(9, 28);
    lcd.print("Positions are visual");
    lcd.fillCircle(160, 104, 2, DIM);
    for (size_t i = 0; i < list.count; ++i) {
        const auto star = star_visual(list.items[i]);
        draw_planet(lcd, star, int(i) == rank);
    }
    if (!list.count) {
        lcd.setTextColor(DIM, SKY);
        lcd.setCursor(43, 88);
        lcd.print(wifi_scanning ? "Scanning nearby signals..." : "No recent signals");
    } else if (rank >= 0) {
        const Signal& signal = list.items[size_t(rank)];
        lcd.fillRect(8, 167, 304, 43, PANEL);
        lcd.drawRect(8, 167, 304, 43, GOLD);
        lcd.setTextColor(GOLD, PANEL);
        lcd.setCursor(16, 173);
        lcd.printf("%d/%u  %s", rank + 1, unsigned(list.count), signal_name(signal));
        lcd.setTextColor(DIM, PANEL);
        lcd.setCursor(16, 191);
        lcd.printf("%s  %d dBm  %d%%", signal.radio == Radio::Wifi ? "WiFi" : "BLE",
                   signal.observation.rssi, strength_percent(signal.observation.rssi));
    }
    if (wifi_error || ble_error || !ble_active) {
        lcd.setTextColor(0xEEA65D, SKY);
        lcd.setCursor(9, 150);
        lcd.print(wifi_error ? "WiFi scan failed" : ble_error ? "BLE scan failed" : "BLE unavailable");
    }
}

template <typename LCD>
void draw_details(LCD& lcd, const Signal& signal, uint32_t now)
{
    chrome(lcd, "SIGNAL DETAILS", signal.radio == Radio::Wifi ? "WiFi AP" : "BLE device",
           "A: bearing    B: sky");
    const auto star = star_visual(signal);
    auto large = star;
    large.x = 52; large.y = 68; large.radius = 12;
    draw_planet(lcd, large, false);
    lcd.setFont(&fonts::Font2);
    lcd.setTextColor(GOLD, SKY);
    lcd.setCursor(83, 44);
    lcd.print(signal_name(signal));
    lcd.setTextColor(DIM, SKY);
    lcd.setCursor(83, 66);
    lcd.printf("%d dBm   %d%% strength", signal.observation.rssi,
               strength_percent(signal.observation.rssi));
    lcd.drawFastHLine(10, 100, 300, LINE);
    char address[18];
    address_text(signal.observation.address, address);
    lcd.setCursor(15, 113); lcd.printf("Address  %s", address);
    lcd.setCursor(15, 136);
    if (signal.radio == Radio::Wifi) lcd.printf("Channel  %u", signal.observation.channel);
    else lcd.print("Radio    Bluetooth LE");
    lcd.setCursor(15, 159);
    lcd.printf("Seen     %lu s ago", static_cast<unsigned long>((now - signal.observation.seen_ms) / 1000));
    lcd.setCursor(15, 187);
    lcd.print("Bearing is relative to start position");
}

template <typename LCD>
void draw_bearing(LCD& lcd, const Signal& signal, const BearingBins& bins,
                  float turn_degrees, bool imu_ready)
{
    char target[36];
    snprintf(target, sizeof(target), "%.13s", signal_name(signal));
    chrome(lcd, "BEARING", target, "Relative to start   A: restart   B: back");
    constexpr int cx = 107, cy = 121;
    for (int r : {24, 47, 69}) lcd.drawCircle(cx, cy, r, LINE);
    lcd.drawFastHLine(cx - 75, cy, 150, LINE);
    lcd.drawFastVLine(cx, cy - 76, 152, LINE);
    lcd.fillCircle(cx, cy, 3, 0xD9F2E6);
    lcd.setTextColor(DIM, SKY);
    lcd.setCursor(cx - 4, 30); lcd.print("0");
    lcd.setCursor(cx + 76, cy - 7); lcd.print("90");
    lcd.setCursor(cx - 9, 199); lcd.print("180");
    lcd.setCursor(5, cy - 7); lcd.print("270");
    int px[BEARING_BINS]{};
    int py[BEARING_BINS]{};
    bool present[BEARING_BINS]{};
    for (size_t i = 0; i < bins.size(); ++i) {
        const auto& bin = bins[i];
        if (!bin.count) continue;
        const int rssi = bin.rssi_sum / bin.count;
        const int radius = 24 + 44 * strength_percent(rssi) / 100;
        const float a = (float(i) + 0.5f) * 2.0f * 3.14159265f / bins.size();
        px[i] = cx + int(std::sin(a) * radius);
        py[i] = cy - int(std::cos(a) * radius);
        present[i] = true;
    }
    for (size_t i = 0; i < bins.size(); ++i)
        if (present[i] && present[(i + 1) % bins.size()])
            lcd.drawLine(px[i], py[i], px[(i + 1) % bins.size()],
                         py[(i + 1) % bins.size()], GOLD);
    for (size_t i = 0; i < bins.size(); ++i)
        if (present[i]) lcd.fillCircle(px[i], py[i], 2, GOLD);
    const auto estimate = estimate_bearing(bins, turn_degrees);
    if (estimate.ready) {
        const float a = estimate.signal_angle * 3.14159265f / 180.0f;
        const int x = cx + int(std::sin(a) * 70);
        const int y = cy - int(std::cos(a) * 70);
        lcd.drawLine(cx, cy, x, y, GOLD);
        lcd.fillCircle(x, y, 4, GOLD);
    }
    lcd.drawFastVLine(211, 28, 181, LINE);
    lcd.setCursor(220, 36);
    lcd.setTextColor(GOLD, SKY);
    lcd.print("TURN IN PLACE");
    lcd.setTextColor(0xD9F2E6, SKY);
    lcd.setCursor(220, 59); lcd.print("Kit flat to");
    lcd.setCursor(220, 75); lcd.print("your chest");
    lcd.setTextColor(DIM, SKY);
    lcd.setCursor(220, 105);
    lcd.printf("%d / 360", int(std::fmin(360.0f, std::fabs(turn_degrees))));
    lcd.fillRect(220, 125, 90, 5, LINE);
    lcd.fillRect(220, 125, int(90.0f * std::fmin(1.0f, std::fabs(turn_degrees) / 360.0f)), 5, GOLD);
    lcd.setCursor(220, 142);
    lcd.printf("%d/16 bins", estimate.covered_bins);
    lcd.setCursor(220, 163);
    if (!imu_ready) lcd.print("IMU missing");
    else if (estimate.ready) {
        lcd.setTextColor(GOLD, SKY);
        lcd.printf("~%03d deg", estimate.signal_angle);
        lcd.setTextColor(DIM, SKY);
        lcd.setCursor(220, 181);
        lcd.printf("dip %03d", estimate.dip_angle);
        lcd.setCursor(220, 197);
        lcd.printf("%d/%d dBm", estimate.peak_rssi, estimate.dip_rssi);
    } else lcd.print("Collecting...");
}

} // namespace

namespace MOONCAKE::APPS {

SignalScope::SignalScope(DEVICES* device) : _device(device)
{
    setAppInfo().name = "Constellation";
}

void SignalScope::onOpen()
{
    _scene = Scene::Sky;
    _wifi = {}; _ble = {}; _signals = {}; _bearing = {};
    _rank = -1; _hasSelected = false; _turnDegrees = 0;
    _lastImuMs = _lastWifiScanMs = _lastDrawMs = 0;
    _wifiScanning = _wifiError = _bleError = _touchDown = _touchArmed = false;
    _bearingBleActive.store(false);
    _dirty = true;
    _canvas = new LGFX_Sprite(&_device->Lcd);
    if (_canvas) {
        _canvas->setColorDepth(16);
        if (!_canvas->createSprite(320, 240)) { delete _canvas; _canvas = nullptr; }
    }
    startBleScan();
    startWifiScan();
    draw();
}

void SignalScope::startWifiScan()
{
    if (_wifiScanning || ui_wifi_bridge_scan_task_active()) return;
    WiFi.mode(WIFI_STA);
    const bool targeted = _scene == Scene::Bearing && _focused.radio == Radio::Wifi;
    const int result = targeted
        ? WiFi.scanNetworks(true, false, false, 110, _focused.observation.channel,
                            nullptr, _focused.observation.address.data())
        : WiFi.scanNetworks(true, false, false, 110);
    _wifiScanning = result != WIFI_SCAN_FAILED;
    _wifiError = result == WIFI_SCAN_FAILED;
    if (_wifiError) _lastWifiScanMs = millis();
    _dirty = true;
}

void SignalScope::pollWifiScan()
{
    if (!_wifiScanning) return;
    const int result = WiFi.scanComplete();
    if (result == WIFI_SCAN_RUNNING) return;
    _wifiScanning = false;
    _lastWifiScanMs = millis();
    _wifiError = result == WIFI_SCAN_FAILED;
    if (result >= 0) {
        for (int i = 0; i < result; ++i) {
            const uint8_t* address = WiFi.BSSID(i);
            if (!address) continue;
            const int8_t rssi = int8_t(WiFi.RSSI(i));
            if (_scene == Scene::Bearing && _focused.radio == Radio::Wifi) {
                if (copied_address(address) == _focused.observation.address)
                    _bearing = with_bearing_sample(_bearing, int(_turnDegrees), rssi);
            } else {
                const String ssid = WiFi.SSID(i);
                _wifi = with_wifi_observation(_wifi, address, rssi,
                                              uint8_t(WiFi.channel(i)), ssid.c_str(), _lastWifiScanMs);
            }
        }
    }
    WiFi.scanDelete();
    _dirty = true;
}

void SignalScope::startBleScan()
{
    s_scope.store(this);
    _bleLease = bluetooth_manager::acquire(bluetooth_manager::Owner::Other,
                                           "Constellation", ble_gap, nullptr, nullptr);
    if (!_bleLease) { s_scope.store(nullptr); _dirty = true; return; }
    auto params = scan_params();
    if (esp_ble_gap_set_scan_params(&params) != ESP_OK) setBleError();
}

void SignalScope::stopBleScan()
{
    s_scope.store(nullptr);
    bluetooth_manager::release(_bleLease);
    _bleLease = 0;
}

void SignalScope::recordBle(const uint8_t address[6], int8_t rssi, uint32_t now_ms,
                            const uint8_t* advertisement, size_t length)
{
    const auto name = ble_advertised_name(advertisement, length);
    portENTER_CRITICAL(&s_bleMux);
    _ble = with_ble_observation(_ble, address, rssi, now_ms, name.data());
    if (_bearingBleActive.load() && _focused.radio == Radio::Ble &&
        copied_address(address) == _focused.observation.address)
        _bearing = with_bearing_sample(_bearing, _headingForBle.load(), rssi);
    portEXIT_CRITICAL(&s_bleMux);
}

void SignalScope::setBleError()
{
    portENTER_CRITICAL(&s_bleMux);
    _bleError = true;
    portEXIT_CRITICAL(&s_bleMux);
}

void SignalScope::updateSignals(uint32_t now)
{
    BleTable snapshot;
    portENTER_CRITICAL(&s_bleMux);
    snapshot = _ble;
    portEXIT_CRITICAL(&s_bleMux);
    _signals = ranked_signals(_wifi, snapshot, now);
    _rank = selected_rank(_signals, _hasSelected ? &_selected : nullptr, _rank);
    if (_rank >= 0) {
        _selected = _signals.items[size_t(_rank)];
        _hasSelected = true;
    } else _hasSelected = false;
}

void SignalScope::stepSignal(int step)
{
    _rank = stepped_rank(_rank, step, _signals.count);
    if (_rank >= 0) { _selected = _signals.items[size_t(_rank)]; _hasSelected = true; }
    _dirty = true;
}

void SignalScope::openDetails()
{
    if (_rank < 0) return;
    _focused = _signals.items[size_t(_rank)];
    _scene = Scene::Details;
    _dirty = true;
}

void SignalScope::startBearing()
{
    _bearingBleActive.store(false);
    portENTER_CRITICAL(&s_bleMux);
    _bearing = {};
    portEXIT_CRITICAL(&s_bleMux);
    _turnDegrees = 0;
    _headingForBle.store(0);
    _lastImuMs = millis();
    _scene = Scene::Bearing;
    _bearingBleActive.store(_focused.radio == Radio::Ble);
    if (_wifiScanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); _wifiScanning = false; }
    if (_focused.radio == Radio::Wifi) startWifiScan();
    _dirty = true;
}

void SignalScope::updateBearing(uint32_t now)
{
    const auto mask = _device->imu.update();
    if ((mask & IMU_Class::sensor_mask_accel) && (mask & IMU_Class::sensor_mask_gyro)) {
        const auto data = _device->imu.getImuData();
        const float dt = _lastImuMs ? float(now - _lastImuMs) / 1000.0f : 0;
        if (dt > 0 && dt < 0.2f)
            _turnDegrees += vertical_turn_rate(data.gyro.x, data.gyro.y, data.gyro.z,
                                                data.accel.x, data.accel.y, data.accel.z) * dt;
        _headingForBle.store(int(_turnDegrees));
    }
    _lastImuMs = now;
}

void SignalScope::input()
{
    const bool touched = _device->ctp.isTouched();
    int x = _touchLastX, y = _touchLastY;
    if (touched) {
        _device->ctp.getPos(x, y);
        _touchLastX = x; _touchLastY = y;
    }
    if (!_touchArmed) {
        if (!touched) _touchArmed = true;
        _touchDown = false;
    } else {
        if (touched && !_touchDown) { _touchX = x; _touchY = y; }
        if (!touched && _touchDown) {
            const int step = swipe_step(_touchX, _touchY, x, y);
            if (_scene == Scene::Sky && step) stepSignal(step);
            else if (_scene == Scene::Sky) {
                const int hit = hit_signal(_signals, x, y);
                if (hit >= 0) {
                    _rank = hit; _selected = _signals.items[size_t(hit)];
                    _hasSelected = true; openDetails();
                }
            } else if (step == 0 && y >= 216 && _scene == Scene::Details) {
                if (x < 160) startBearing();
                else { _scene = Scene::Sky; _dirty = true; }
            } else if (step == 0 && y >= 216 && _scene == Scene::Bearing) {
                if (x < 160) startBearing();
                else {
                    _bearingBleActive.store(false);
                    _scene = Scene::Details;
                    if (_wifiScanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); _wifiScanning = false; }
                    _dirty = true;
                }
            }
        }
        _touchDown = touched;
    }
    if (_scene == Scene::Sky) {
        if (_device->button.Up.pressed()) stepSignal(1);
        if (_device->button.Down.pressed()) stepSignal(-1);
        if (_device->button.A.pressed()) openDetails();
        if (_device->button.B.pressed()) {
            if (_wifiScanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); _wifiScanning = false; }
            _wifi = {};
            portENTER_CRITICAL(&s_bleMux); _ble = {}; portEXIT_CRITICAL(&s_bleMux);
            startWifiScan(); _dirty = true;
        }
    } else if (_scene == Scene::Details) {
        if (_device->button.A.pressed()) startBearing();
        if (_device->button.B.pressed()) { _scene = Scene::Sky; _dirty = true; }
    } else {
        if (_device->button.A.pressed()) startBearing();
        if (_device->button.B.pressed()) {
            _bearingBleActive.store(false);
            _scene = Scene::Details;
            if (_wifiScanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); _wifiScanning = false; }
            _dirty = true;
        }
    }
}

void SignalScope::onRunning()
{
    const uint32_t now = millis();
    pollWifiScan();
    if (_scene == Scene::Sky) updateSignals(now);
    if (_scene == Scene::Bearing) updateBearing(now);
    input();
    if (!_wifiScanning && !ui_wifi_bridge_scan_task_active() &&
        now - _lastWifiScanMs >= (_scene == Scene::Bearing && _focused.radio == Radio::Wifi ? 250u : 8000u) &&
        !(_scene == Scene::Bearing && _focused.radio == Radio::Ble))
        startWifiScan();
    if (_dirty || now - _lastDrawMs >= 350) draw();
    delay(5);
}

void SignalScope::draw()
{
    const uint32_t now = millis();
    BleTable bleSnapshot;
    BearingBins bearingSnapshot;
    bool bleError;
    portENTER_CRITICAL(&s_bleMux);
    bleSnapshot = _ble;
    bearingSnapshot = _bearing;
    bleError = _bleError;
    portEXIT_CRITICAL(&s_bleMux);
    (void)bleSnapshot;
    auto render = [&](auto& lcd) {
        switch (_scene) {
        case Scene::Sky:
            draw_sky(lcd, _signals, _rank, _wifiScanning, _wifiError,
                     _bleLease != 0 && bluetooth_manager::enabled(), bleError);
            break;
        case Scene::Details: draw_details(lcd, _focused, now); break;
        case Scene::Bearing:
            draw_bearing(lcd, _focused, bearingSnapshot, _turnDegrees, _device->imu.isEnabled());
            break;
        }
    };
    if (_canvas) { render(*_canvas); _canvas->pushSprite(&_device->Lcd, 0, 0); }
    else render(_device->Lcd);
    _lastDrawMs = now;
    _dirty = false;
}

void SignalScope::onClose()
{
    _bearingBleActive.store(false);
    if (_wifiScanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); _wifiScanning = false; }
    stopBleScan();
    delete _canvas;
    _canvas = nullptr;
    _device->Lcd.fillScreen(TFT_BLACK);
}

} // namespace MOONCAKE::APPS
