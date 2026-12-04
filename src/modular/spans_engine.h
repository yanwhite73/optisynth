#pragma once

#include <array>
#include <memory>

namespace optisynth {

// A single six-column board at its native CV rate. Cable presence is independent of gate level.
class SpansEngine {
public:
    static constexpr int columns = 6;
    static constexpr int blockSize = 8;
    static constexpr int sampleRate = 31250;
    enum class Type { ramp, step, hold };
    struct Column {
        Type type = Type::ramp;
        bool loop = false;
        bool gatePatched = false;
    };
    struct Control {
        float slider = 0.5f;
        float cv = 0.0f; // normalized in the slider's units
        float pot = 0.5f;
    };
    using Layout = std::array<Column, columns>;
    using Controls = std::array<Control, columns>;
    using Gates = std::array<std::array<bool, blockSize>, columns>;
    using Outputs = std::array<std::array<float, blockSize>, columns>;

    SpansEngine();
    ~SpansEngine();
    void configure(const Layout& layout);
    unsigned process(const Controls& controls, const Gates& gates, Outputs& outputs);

private:
    struct Board;
    std::unique_ptr<Board> board;
};
} // namespace optisynth
