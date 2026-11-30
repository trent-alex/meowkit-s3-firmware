#pragma once

#include <mooncake.h>
#include <atomic>
#include "../../bsp/devices.h"
#include "signal_scope_model.h"

namespace MOONCAKE::APPS {

class SignalScope : public mooncake::AppAbility {
public:
    explicit SignalScope(DEVICES* device);
    void onOpen() override;
    void onRunning() override;
    void onClose() override;
    void recordBle(const uint8_t address[6], int8_t rssi, uint32_t now_ms,
                   const uint8_t* advertisement, size_t length);
    void setBleError();

private:
    enum class Scene : uint8_t { Sky, Details, Bearing };
    DEVICES* _device;
    LGFX_Sprite* _canvas = nullptr;
    Scene _scene = Scene::Sky;
    signal_scope::WifiTable _wifi{};
    signal_scope::BleTable _ble{};
    signal_scope::SignalList _signals{};
    signal_scope::Signal _selected{};
    signal_scope::Signal _focused{};
    signal_scope::BearingBins _bearing{};
    std::atomic<int> _headingForBle{0};
    std::atomic<bool> _bearingBleActive{false};
    int _rank = -1;
    float _turnDegrees = 0;
    uint32_t _lastImuMs = 0;
    uint32_t _lastWifiScanMs = 0;
    uint32_t _lastDrawMs = 0;
    uint32_t _bleLease = 0;
    bool _hasSelected = false;
    bool _wifiScanning = false;
    bool _wifiError = false;
    bool _bleError = false;
    bool _touchDown = false;
    bool _touchArmed = false;
    bool _dirty = true;
    int _touchX = 0;
    int _touchY = 0;
    int _touchLastX = 0;
    int _touchLastY = 0;

    void startWifiScan();
    void pollWifiScan();
    void startBleScan();
    void stopBleScan();
    void updateSignals(uint32_t now);
    void stepSignal(int step);
    void openDetails();
    void startBearing();
    void updateBearing(uint32_t now);
    void input();
    void draw();
};

} // namespace MOONCAKE::APPS
