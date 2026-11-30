#include "ir_lab.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr uint16_t Bg = 0x0842;
constexpr uint16_t Panel = 0x10A3;
constexpr uint16_t White = 0xFFFF;
constexpr uint16_t Dim = 0x9CD3;
constexpr uint16_t Gold = 0xFE40;
constexpr uint16_t Cyan = 0x07FF;
constexpr uint16_t Green = 0x07E0;

const char* source_name(int source) {
    constexpr const char* Names[] = {"NEC example", "Sony example", "Other example", "Live IR"};
    return source >= 0 && source < 4 ? Names[source] : "?";
}

uint16_t heat(float value) {
    value = std::max(0.0f, std::min(1.0f, value));
    const uint16_t red = uint16_t(4 + 27 * value);
    const uint16_t green = uint16_t(8 + 35 * (1.0f - std::fabs(value - 0.5f) * 2.0f));
    const uint16_t blue = uint16_t(18 + 13 * (1.0f - value));
    return uint16_t((red << 11) | (green << 5) | blue);
}

uint16_t weight_color(float value) {
    const float strength = std::min(1.0f, std::fabs(value) / 2.5f);
    if (value >= 0.0f) {
        const uint16_t green = uint16_t(10 + 43 * strength);
        const uint16_t blue = uint16_t(12 + 19 * strength);
        return uint16_t((2 << 11) | (green << 5) | blue);
    }
    const uint16_t red = uint16_t(8 + 23 * strength);
    const uint16_t blue = uint16_t(10 + 16 * strength);
    return uint16_t((red << 11) | (2 << 5) | blue);
}

template <typename Display>
void header(Display& lcd, int page, int source, bool sample, const ir_lab::Trace& trace) {
    lcd.fillScreen(Bg);
    lcd.fillRect(0, 0, 320, 30, Panel);
    lcd.setTextFont(2);
    lcd.setTextColor(Gold, Panel);
    lcd.setCursor(8, 7);
    lcd.print("IR TinyML Lab");
    lcd.setTextColor(White, Panel);
    lcd.setCursor(185, 7);
    lcd.print(source_name(source));
    lcd.setTextColor(Dim, Bg);
    lcd.setCursor(8, 33);
    const char* names[] = {"1 Pulse timings", "2 Input tensor", "3 Model layers", "4 How it works"};
    lcd.print(names[page]);
    if (sample && page != 3) {
        lcd.setTextColor(Green, Bg);
        lcd.setCursor(205, 33);
        lcd.print(ir_lab::class_name(trace.prediction));
    }
    lcd.fillRect(0, 213, 320, 27, Panel);
    lcd.setTextFont(1);
    lcd.setTextColor(White, Panel);
    lcd.setCursor(8, 222);
    lcd.print("A: example/live    < >: view    Hold B: exit");
}

template <typename Display>
void pulses(Display& lcd, const ir_lab::Durations& timings, bool sample, bool short_frame) {
    if (!sample) {
        lcd.setTextColor(Dim, Bg);
        lcd.setCursor(15, 90);
        lcd.print(short_frame ? "Short repeat frame skipped" : "Aim a remote at the IR receiver");
        return;
    }
    lcd.setTextFont(1);
    lcd.setTextColor(Dim, Bg);
    lcd.setCursor(12, 59);
    lcd.print("Receiver records ON marks and OFF spaces (us)");
    lcd.drawFastHLine(12, 169, 296, Dim);
    for (size_t i = 0; i < timings.size(); ++i) {
        const int x = 14 + int(i) * 18;
        const float height = std::log1p(float(timings[i])) / std::log1p(10000.0f);
        const int pixels = std::max(2, int(height * 78));
        lcd.fillRect(x, 168 - pixels, 13, pixels, i % 2 ? Cyan : Gold);
        if (i % 2 == 0) lcd.drawFastHLine(x, 177, 12, Gold);
    }
    lcd.setTextFont(2);
    lcd.setTextColor(White, Bg);
    lcd.setCursor(12, 187);
    lcd.printf("First mark %lu us   gap %lu us",
               (unsigned long)timings[0], (unsigned long)timings[1]);
}

template <typename Display>
void tensor(Display& lcd, const ir_lab::Durations& timings,
            const ir_lab::Trace& trace, bool sample, uint8_t selected) {
    if (!sample) {
        lcd.setTextColor(Dim, Bg);
        lcd.setCursor(15, 90);
        lcd.print("Waiting for a full IR frame");
        return;
    }
    lcd.setTextFont(1);
    lcd.setTextColor(Dim, Bg);
    lcd.setCursor(12, 60);
    lcd.print("Tensor shape [16]: duration / 10000, clipped to 1");
    lcd.drawFastHLine(12, 175, 296, Dim);
    for (size_t i = 0; i < trace.input.size(); ++i) {
        const int x = 14 + int(i) * 18;
        const int h = int(trace.input[i] * 90);
        lcd.fillRect(x, 174 - h, 13, h, i == selected ? Gold : heat(trace.input[i]));
        lcd.setCursor(x + 3, 182);
        lcd.print(i % 2 ? "S" : "M");
    }
    lcd.setTextFont(2);
    lcd.setTextColor(White, Bg);
    lcd.setCursor(12, 198);
    lcd.printf("[%u] %lu us -> %.3f", unsigned(selected),
               (unsigned long)timings[selected], double(trace.input[selected]));
}

template <typename Display>
void layers(Display& lcd, const ir_lab::Trace& trace, bool sample, uint8_t selected) {
    if (!sample) {
        lcd.setTextColor(Dim, Bg);
        lcd.setCursor(15, 90);
        lcd.print("Waiting for a full IR frame");
        return;
    }
    lcd.setTextFont(1);
    lcd.setTextColor(Dim, Bg);
    lcd.setCursor(16, 57); lcd.print("INPUT [16]");
    lcd.setCursor(131, 57); lcd.print("HIDDEN [8]");
    lcd.setCursor(244, 57); lcd.print("OUTPUT [3]");
    const int hy = 77 + int(selected) * 15;
    for (int i = 0; i < 16; ++i)
        lcd.drawLine(45, 77 + i * 8, 150, hy,
                     weight_color(ir_lab::weights::w1[selected][i]));
    for (int i = 0; i < 3; ++i)
        lcd.drawLine(160, hy, 260, 91 + i * 40,
                     weight_color(ir_lab::weights::w2[i][selected]));
    for (size_t i = 0; i < trace.input.size(); ++i)
        lcd.fillCircle(40, 77 + int(i) * 8, 3, heat(trace.input[i]));
    for (size_t i = 0; i < trace.hidden.size(); ++i) {
        const int y = 77 + int(i) * 15;
        lcd.fillCircle(155, y, i == selected ? 7 : 5, heat((trace.hidden[i] + 1.0f) / 2.0f));
        if (i == selected) lcd.drawCircle(155, y, 8, Gold);
    }
    for (size_t i = 0; i < trace.probability.size(); ++i) {
        const int y = 91 + int(i) * 40;
        lcd.fillCircle(265, y, 7, heat(trace.probability[i]));
        lcd.setTextColor(White, Bg);
        lcd.setCursor(278, y - 5);
        lcd.print(i == 0 ? "NEC" : i == 1 ? "Sony" : "Other");
        lcd.setCursor(278, y + 5);
        lcd.printf("%d%%", int(trace.probability[i] * 100 + 0.5f));
    }
    lcd.setTextFont(2);
    lcd.setTextColor(Gold, Bg);
    lcd.setCursor(10, 199);
    lcd.printf("H%u: %+.2f  +cyan -pink", unsigned(selected), double(trace.hidden[selected]));
}

template <typename Display>
void guide(Display& lcd, int source) {
    lcd.setTextFont(2);
    lcd.setTextColor(White, Bg);
    const char* lines[] = {
        "1 IR light makes ON/OFF pulses.",
        "2 The receiver measures their times.",
        "3 A tensor is the model's number list.",
        "4 Eight neurons mix those numbers.",
        "5 Three outputs score possible labels.",
        "Examples use simulated pulse timings.",
        "Known protocols use rule decoders.",
    };
    for (int i = 0; i < 7; ++i) {
        lcd.setCursor(12, 60 + 20 * i);
        lcd.setTextColor(i == 5 ? Gold : White, Bg);
        lcd.print(lines[i]);
    }
    if (source == 3) {
        lcd.setTextFont(1);
        lcd.setTextColor(Cyan, Bg);
        lcd.setCursor(12, 201);
        lcd.print("Live predictions are experimental.");
    }
}

template <typename Display>
void draw_view(Display& lcd, int page, int source,
               const ir_lab::Durations& timings, const ir_lab::Trace& trace,
               bool sample, bool short_frame, uint8_t selected_input,
               uint8_t selected_hidden) {
    header(lcd, page, source, sample, trace);
    switch (page) {
        case 0: pulses(lcd, timings, sample, short_frame); break;
        case 1: tensor(lcd, timings, trace, sample, selected_input); break;
        case 2: layers(lcd, trace, sample, selected_hidden); break;
        default: guide(lcd, source); break;
    }
}

} // namespace

namespace MOONCAKE::APPS {

IrLab::IrLab(DEVICES* device) : _device(device) {
    setAppInfo().name = "IR TinyML Lab";
}

void IrLab::onOpen() {
    _page = Page::Pulses;
    _source = Source::Nec;
    _selectedInput = _selectedHidden = 0;
    _receiver = new IRrecv(HAL_PIN_IR_RX, 257, 150, true);
    _canvas = new LGFX_Sprite(&_device->Lcd);
    if (_canvas) {
        _canvas->setColorDepth(16);
        _canvas->setPsram(true);
        if (!_canvas->createSprite(320, 240)) { delete _canvas; _canvas = nullptr; }
    }
    selectSource(Source::Nec);
    draw();
}

void IrLab::selectSource(Source source) {
    if (_rxEnabled && _receiver) { _receiver->disableIRIn(); _rxEnabled = false; }
    _source = source;
    _shortFrame = false;
    _hasSample = source != Source::Live;
    if (_hasSample) {
        _timings = ir_lab::demo_timings(size_t(source));
        _trace = ir_lab::infer_timings(_timings.data(), _timings.size());
    } else {
        _timings = {};
        _trace = {};
        if (_receiver) { _receiver->enableIRIn(); _rxEnabled = true; }
    }
    _dirty = true;
}

void IrLab::pollReceiver() {
    if (_source != Source::Live || !_receiver) return;
    decode_results results;
    if (!_receiver->decode(&results)) return;
    if (results.overflow || results.rawlen <= ir_lab::InputCount) {
        _shortFrame = true;
        _receiver->resume();
        _dirty = true;
        return;
    }
    for (size_t i = 0; i < ir_lab::InputCount; ++i)
        _timings[i] = uint32_t(results.rawbuf[i + 1]) * kRawTick;
    _receiver->resume();
    _trace = ir_lab::infer_timings(_timings.data(), _timings.size());
    _hasSample = true;
    _shortFrame = false;
    _dirty = true;
}

void IrLab::onRunning() {
    if (_device->button.A.pressed())
        selectSource(Source((int(_source) + 1) % 4));
    if (_device->button.Right.pressed()) { _page = Page((int(_page) + 1) % 4); _dirty = true; }
    if (_device->button.Left.pressed()) { _page = Page((int(_page) + 3) % 4); _dirty = true; }
    if (_device->button.Up.pressed()) {
        if (_page == Page::Tensor) _selectedInput = (_selectedInput + 15) % 16;
        if (_page == Page::Layers) _selectedHidden = (_selectedHidden + 7) % 8;
        _dirty = true;
    }
    if (_device->button.Down.pressed()) {
        if (_page == Page::Tensor) _selectedInput = (_selectedInput + 1) % 16;
        if (_page == Page::Layers) _selectedHidden = (_selectedHidden + 1) % 8;
        _dirty = true;
    }
    pollReceiver();
    if (_dirty) draw();
    delay(5);
}

void IrLab::draw() {
    auto render = [&](auto& lcd) {
        draw_view(lcd, int(_page), int(_source), _timings, _trace,
                  _hasSample, _shortFrame, _selectedInput, _selectedHidden);
    };
    if (_canvas) { render(*_canvas); _canvas->pushSprite(&_device->Lcd, 0, 0); }
    else render(_device->Lcd);
    _dirty = false;
}

void IrLab::onClose() {
    if (_receiver) {
        if (_rxEnabled) _receiver->disableIRIn();
        delete _receiver;
        _receiver = nullptr;
        _rxEnabled = false;
    }
    delete _canvas;
    _canvas = nullptr;
    _device->Lcd.fillScreen(Bg);
}

} // namespace MOONCAKE::APPS
