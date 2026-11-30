# IR TinyML Lab

This native MeowKit app teaches the path from a received IR pulse train to a
small neural network prediction. It leaves the existing Infrared app intact.

## What the screens show

- **Pulse timings:** alternating IR marks (light on) and spaces (light off),
  measured in microseconds by the demodulating receiver.
- **Input tensor:** the first 16 timings, each clipped at 10,000 us and divided
  by 10,000. The tensor shape is `[16]`.
- **Model layers:** the actual activation values from a 16-input, 8-hidden,
  3-output dense network. Select a hidden neuron to see its learned incoming
  and outgoing weights: cyan means positive and pink means negative. The
  outputs are NEC-like, Sony-like, and Other.
- **Guide:** short definitions and the model's limits.

Press **A** to cycle three simulated examples and live reception. Use joystick
left/right to change screens, up/down to select a tensor value or hidden neuron,
and hold **B** to leave the app. A remote can be pointed at the IR receiver in
live mode; short repeat frames are skipped because the model needs 16 timings.

## Training and limits

`tools/train_ir_lab.py` creates simulated NEC-like, Sony-like, and unrelated
pulse timings with random timing variation, trains the network, and writes
`ir_lab_weights.h`. Run it with `python3 tools/train_ir_lab.py` from the firmware
directory. It uses only the Python standard library. Its reported holdout score
is **only** for separately generated simulated examples. It has not been
evaluated against labeled physical remote captures; live predictions are an
experiment, not a reliable protocol decoder.

The actual firmware's Infrared app already has a rule-based decoder. For known
protocols, that decoder is the practical tool. This lab makes model inputs,
learned layers, and uncertainty visible. A later project can collect labeled
real captures, retrain, and compare the model against the decoder.

All preprocessing and inference are plain functions in `ir_lab_model.h`. The
hardware app reads IR and buttons and draws the screen at the edge.
