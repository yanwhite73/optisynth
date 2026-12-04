#include "../src/modular/spans_engine.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using Engine = optisynth::SpansEngine;
using Type = Engine::Type;
using Trace = std::array<std::vector<float>, Engine::columns>;
constexpr int rate = Engine::sampleRate;
const int beat = std::lround(rate * 60.0 / 79.0);

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template<typename Gate>
Trace render(Engine& engine, const Engine::Controls& controls, int frames, Gate gate) {
    Trace trace;
    for (auto& column : trace) column.reserve(frames);
    for (int start = 0; start < frames; start += Engine::blockSize) {
        Engine::Gates gates{};
        Engine::Outputs outputs{};
        for (int i = 0; i < Engine::columns; ++i)
            for (int n = 0; n < Engine::blockSize; ++n) gates[i][n] = gate(i, start + n);
        engine.process(controls, gates, outputs);
        for (int i = 0; i < Engine::columns; ++i) {
            for (int n = 0; n < Engine::blockSize && start + n < frames; ++n) {
                require(std::isfinite(outputs[i][n]), "non-finite CV output");
                trace[i].push_back(outputs[i][n]);
            }
        }
    }
    return trace;
}

Trace envelope() {
    Engine engine;
    Engine::Layout layout{};
    // Two independent columns, then a four-segment ADSR.
    layout[0].type = Type::step;
    layout[1].loop = true;
    layout[2].gatePatched = true;
    layout[4] = {Type::hold, true, false};
    engine.configure(layout);
    Engine::Controls control{};
    control[0] = {0.25f, 0.125f, 0.0f};
    control[2].slider = 0.22f;
    control[3].slider = 0.32f;
    control[4].slider = 0.48f;
    control[5].slider = 0.41f;
    auto trace = render(engine, control, 8 * beat, [](int column, int n) {
        constexpr double lengths[] = {0.72, 0.18, 0.43, 0.08};
        return column == 2 && n % beat >= 11 && n % beat < beat * lengths[(n / beat) % 4];
    });
    const auto& env = trace[2];
    require(env[10] == 0 && *std::max_element(env.begin(), env.begin() + rate/10) > 0.98f, "attack");
    require(std::abs(env[beat/2] - 0.48f) < 0.001f && trace[4][beat/2] > 0.99f, "sustain and segment output");
    require(env[beat*4/5] < 0.46f && env[beat*4/5] > 0.1f && trace[5][beat*4/5] > 0, "release");
    require(env[beat + beat/2] < 0.001f, "short gate releases earlier than long gate");
    require(std::abs(trace[0][rate/4] - 0.375f) < 0.001f, "independent slider plus CV");
    auto bounds = std::minmax_element(trace[1].begin(), trace[1].end());
    require(*bounds.first < 0.01f && *bounds.second > 0.99f, "independent cycling column");
    return trace;
}

Trace sequence() {
    Engine engine;
    Engine::Layout layout{};
    layout[0] = {Type::hold, false, true};
    for (int i = 1; i <= 3; ++i) layout[i].type = Type::step;
    layout[4].gatePatched = true;
    engine.configure(layout);
    Engine::Controls control{};
    control[0] = {0, 0, 0};
    constexpr float pitch[] = {0.0f, 7.0f / 96, 10.0f / 96};
    for (int i = 1; i <= 3; ++i) control[i] = {pitch[i-1], 0, 0};
    control[4].slider = 0.13f;
    control[5].slider = 0.39f;
    const int step = beat / 2;
    auto trace = render(engine, control, step * 16, [step](int i, int n) {
        return ((i == 0 && n >= step) || i == 4) && n % step < 32;
    });
    for (int k = 0; k < 16; ++k) {
        const int n = k * step + 500;
        require(std::abs(trace[0][n] - pitch[k % 3]) < 0.0001f, "clock order or wrap");
        for (int i = 1; i <= 3; ++i)
            require(trace[i][n] == (i == 1 + k % 3 ? 1.f : 0.f), "step activity outputs");
        require(trace[4][n] > 0.1f && trace[4][(k+1)*step-1] < 0.001f, "second gate articulates each step");
    }
    // Restrict the loop to the last two notes. The first pitch must no longer be reachable.
    layout[2].loop = layout[3].loop = true;
    engine.configure(layout);
    const auto loop = render(engine, control, 4096, [](int i, int n) {
        return i == 0 && n >= 512 && n % 512 < 16;
    });
    for (int k = 0; k < 8; ++k)
        require(std::abs(loop[0][k * 512 + 300] - pitch[1 + k % 2]) < 0.0001f, "selected loop endpoints");
    return trace;
}

void clockAlreadyHigh() {
    Engine e;
    Engine::Layout layout{};
    layout.back() = {Type::ramp, true, true};
    e.configure(layout);
    Engine::Controls c{};
    c.back().slider = 0.5f;
    const auto trace = render(e, c, rate * 2, [](int, int n) { return n % 8192 < 4096; });
    const auto bounds = std::minmax_element(trace.back().end() - 8192, trace.back().end());
    require(*bounds.second - *bounds.first > 0.8f, "clocked LFO after initially high gate");
}

void repatch() {
    Engine engine, reference;
    Engine::Layout layout{};
    layout[0].loop = true;
    layout[2].gatePatched = true;
    Engine::Controls c{};
    const auto low = [](int, int) { return false; };
    for (auto* e : {&engine, &reference}) {
        e->configure(layout);
        render(*e, c, 512, low);
    }
    layout[3] = {Type::step, false, true};
    engine.configure(layout);
    const auto changed = render(engine, c, 4096, low);
    const auto original = render(reference, c, 4096, low);
    require(changed[0] == original[0], "repatch restarted an unrelated LFO");
    layout[2].gatePatched = false;
    layout[3].gatePatched = false;
    c[3] = {1.f, 0.5f, 0.f};
    engine.configure(layout);
    require(std::abs(render(engine, c, 256, low)[3].back() - 1.5f) < 0.001f, "unpatch restores independent columns");

    for (int mask = 0; mask < 64; ++mask) {
        for (int i = 0; i < Engine::columns; ++i) {
            layout[i] = {static_cast<Type>((i + mask) % 3), bool(mask & (1 << ((i + 1) % 6))), bool(mask & (1 << i))};
            c[i] = {(mask & 1) ? 1.f : 0.f, (i & 1) ? -1.f : 1.f, (mask & 2) ? 1.f : 0.f};
        }
        engine.configure(layout);
        render(engine, c, 128, [](int i, int n) { return (n+i) % 48 < 16; });
    }
}

int main(int argc, char** argv) {
    try {
        const auto env = envelope();
        const auto seq = sequence();
        repatch();
        clockAlreadyHigh();
        if (argc == 2) {
            // Native float CV traces for the optional listening renderer.
            const auto write = [&](const char* name, const std::vector<float>& data) {
                std::ofstream file(std::filesystem::path(argv[1]) / name, std::ios::binary);
                file.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(float));
                require(file.good(), "could not write audition trace");
            };
            write("envelope.cv", env[2]);
            write("pitch.cv", seq[0]);
            write("articulation.cv", seq[4]);
        }
        std::cout << "Spans passed envelope, clocked sequence, segment outputs and live regrouping, including all 64 gate masks.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
