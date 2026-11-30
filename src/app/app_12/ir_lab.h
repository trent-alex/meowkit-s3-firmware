#pragma once

#include <mooncake.h>
#include <IRrecv.h>
#include "../../bsp/devices.h"
#include "ir_lab_model.h"

namespace MOONCAKE::APPS {

class IrLab : public mooncake::AppAbility {
public:
    explicit IrLab(DEVICES* device);
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : uint8_t { Pulses, Tensor, Layers, Guide };
    enum class Source : uint8_t { Nec, Sony, Other, Live };

    DEVICES* _device;
    IRrecv* _receiver = nullptr;
    bool _rxEnabled = false;
    LGFX_Sprite* _canvas = nullptr;
    Page _page = Page::Pulses;
    Source _source = Source::Nec;
    ir_lab::Durations _timings{};
    ir_lab::Trace _trace{};
    bool _hasSample = false;
    bool _dirty = true;
    bool _shortFrame = false;
    uint8_t _selectedInput = 0;
    uint8_t _selectedHidden = 0;

    void selectSource(Source source);
    void pollReceiver();
    void draw();
};

} // namespace MOONCAKE::APPS
