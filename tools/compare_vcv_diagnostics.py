"""Read named DSP symbols in two installed arm64 Mach-O files and build a listening reference."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import wave

import numpy as np

from check_diagnostic_patches import APP, AUDITIONS, ROOT, PITCHES, RATE, read_pcm, require

VCV = Path.home() / "Library/Application Support/Rack2/plugins-mac-arm64/AudibleInstruments/plugin.dylib"


class Binary:
    def __init__(self, path):
        self.data = path.read_bytes()
        require(self.data[:4] == b"\xcf\xfa\xed\xfe", f"Expected a thin 64-bit Mach-O at {path}")
        symbols = subprocess.check_output(["nm", "-n", "-arch", "arm64", str(path)], text=True)
        self.symbols = {name: int(address, 16) for address, name in
                        re.findall(r"^([0-9a-f]+) [stST] (\S+)$", symbols, re.M)}
        headers = subprocess.check_output(["otool", "-l", str(path)], text=True)
        self.sections = [(int(a, 16), int(s, 16), int(o)) for a, s, o in
                         re.findall(r"\baddr (0x[0-9a-f]+)\s+size (0x[0-9a-f]+)\s+offset (\d+)", headers)]

    def table(self, name, count):
        address = self.symbols[name]
        for base, size, offset in self.sections:
            if base <= address and address + count*4 <= base+size:
                start = offset + address-base
                return self.data[start:start+count*4]
        raise ValueError(f"Table outside mapped sections: {name}")


def write_reference(path, samples, channels):
    with wave.open(str(path), "wb") as w:
        w.setparams((channels, 2, RATE, len(samples), "NONE", "not compressed"))
        w.writeframes(np.rint(samples*32767).astype("<i2").tobytes())


def offbeat_reference(table, phase, frequencies):
    # Independent score model: one 80 ms gate per eighth; an ideal piecewise
    # linear envelope, and the steady-state magnitude of a Butterworth filter.
    t = np.arange(len(phase)) / RATE
    age = t % .25
    envelope = np.interp(age, [0, .006, .021, .080, .115, .25], [0, 1, .85, .85, 0, 0])
    cutoff = 450 * (18000/20)**(.21*np.sin(2*np.pi*.25*t))
    response = 1 / np.sqrt(1 + (2*frequencies/cutoff)**4)
    low = .14*envelope*np.interp(phase*1024, np.arange(1025), table[:1025])
    high = .091*envelope*response*np.interp(((2*phase) % 1)*1024, np.arange(1025), table[:1025])
    answer = np.zeros_like(high)
    delay = RATE//8
    answer[delay:] = high[:-delay]
    audio = np.column_stack((low, answer))
    actual = read_pcm(AUDITIONS/"Diagnostic 06 - Breathing answer.wav")
    errors = []
    for step in range(32):
        for channel in range(2):
            start = step*(RATE//4) + channel*delay + 1400
            segment = slice(start, start+1600)
            energy = np.mean(audio[segment, channel]**2)
            measured = np.mean(actual[segment, channel]**2)
            errors.append(abs(10*np.log10(measured/energy)))
    worst = max(errors)
    require(worst < 2, f"Settled note levels differ from the score reference by {worst:.2f} dB")
    write_reference(AUDITIONS/"Score reference - Breathing answer.wav", audio, 2)
    print(f"Breathing answer: largest settled-note level difference from the score model {worst:.2f} dB")


def main():
    vcv, opti = Binary(VCV), Binary(APP)
    print("Audible Instruments", json.loads(VCV.with_name("plugin.json").read_text())["version"])
    for name, binary in (("VCV", vcv), ("Optisynth", opti)):
        print(name, hashlib.sha256(binary.data).hexdigest())
    for name, vcv_count, opti_count, method in [
        ("plaits", 1281, 641, "10ModalVoice6RenderEbbfffffPfS1_S1_m"),
        ("rings", 5121, 5121, "6Reverb7ProcessEPfS1_m"),
        ("elements", 4097, 4097, "7Exciter13ProcessMalletEhPfm"),
    ]:
        prefix = f"__ZN{len(name)}{name}"
        require(all(prefix+method in b.symbols for b in (opti, vcv)), f"Missing DSP symbol: {name}")
        symbol = prefix+"8lut_sineE"
        vcv_table = np.frombuffer(vcv.table(symbol, vcv_count), dtype="<f4")
        opti_table = np.frombuffer(opti.table(symbol, opti_count), dtype="<f4")
        stride = (vcv_count-1) // (opti_count-1)
        error = np.max(abs(vcv_table[::stride]-opti_table))
        print(f"{name}: DSP symbol present in both; VCV {vcv_count} and Optisynth {opti_count} entries; "
              f"peak shared-phase difference {error:.8g}")
        require(error < 1e-6, f"{name}: waveform at shared phases differs")
    # Play the VCV binary's Plaits waveform using a separate phase accumulator and score.
    # This is a table-based reference. The VCV host and the Fundamental VCO are not invoked.
    table = np.frombuffer(vcv.table("__ZN6plaits8lut_sineE", 1281), dtype="<f4")
    index = np.arange(8*RATE) // (RATE//4) % 4
    frequencies = np.array(PITCHES)[index]
    phase = np.cumsum(frequencies / RATE) % 1
    reference = .14 * np.interp(phase * 1024, np.arange(1025), table[:1025])
    path = AUDITIONS / "VCV table reference - Four steps.wav"
    opti_audio = read_pcm(AUDITIONS/"Diagnostic 02 - Four steps.wav")[:, 0]
    # Each tone should fit this reference and its quarter-cycle component. Allow
    # free oscillator phase, but preserve the reference amplitude and frequency.
    quadrature = .14 * np.interp(((phase+.25) % 1)*1024, np.arange(1025), table[:1025])
    worst = 0.
    for step in range(32):
        s = slice(step*12000+1200,(step+1)*12000-240)
        basis = np.column_stack((reference[s], quadrature[s]))
        weights = np.linalg.lstsq(basis, opti_audio[s], rcond=None)[0]
        require(abs(np.linalg.norm(weights)-1) < .005, "Reference amplitude mismatch")
        residual = opti_audio[s]-basis@weights
        worst = max(worst, float(np.sqrt(np.mean(residual**2)/np.mean(opti_audio[s]**2))))
    require(worst < .005, f"Unexpected waveform difference {worst:g}")
    write_reference(path, reference, 1)
    offbeat_reference(table, phase, frequencies)
    print(f"Four steps: maximum phase-aligned waveform error {100*worst:.4f}% RMS across 32 notes")


if __name__ == "__main__":
    main()
