#!/usr/bin/env python3
"""Host checks for I2C probe reporting."""

from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parent.parent
source = r'''
#include <cassert>
#include <cstring>
#include "devices/I2CProbe.h"
#include "Wire.h"

int main() {
    TwoWire bus;
    TwoWire other_bus;
    bus.acknowledge_48 = true;
    other_bus.acknowledge_48 = true;

    I2CProbeTable table;
    table.add_configured(I2CProbeRole::CVOutput, &bus, 0x4c, "DAC1");
    table.add_configured(I2CProbeRole::CVInput, &bus, 0x48, "ADC1");
    table.add_configured(I2CProbeRole::CVInput, &other_bus, 0x48, "ADC2");
    table.probe(I2CProbeRole::CVInput);

    assert(strcmp(table.describe(*table.find(&bus, 0x48)), "DAC bcast?") == 0);
    assert(strcmp(table.describe(*table.find(&other_bus, 0x48)), "ok") == 0);
    table.scan_bus(&bus);

    I2CProbeTable output_only;
    output_only.add_configured(I2CProbeRole::CVOutput, &bus, 0x4c, "DAC1");
    output_only.scan_bus(&bus);
}
'''

with tempfile.TemporaryDirectory() as temporary:
    directory = Path(temporary)
    (directory / "Arduino.h").write_text(
        "#pragma once\n#include <cstdint>\n#include <cstdio>\n#include <cstring>\n"
    )
    (directory / "Wire.h").write_text('''
#pragma once
#include <cstdint>
struct TwoWire {
    bool acknowledge_48 = false;
    uint8_t address = 0;
    void beginTransmission(uint8_t value) { address = value; }
    uint8_t endTransmission() { return address == 0x48 && acknowledge_48 ? 0 : 2; }
};
''')
    (directory / "shared_debug.h").write_text(
        '#pragma once\n#include <cstdio>\n#define Serial_printf(...) printf(__VA_ARGS__)\n'
        '#define Serial_println(value) puts(value)\n'
    )
    (directory / "test.cpp").write_text(source)
    executable = directory / "test_i2c_probe"
    subprocess.run([
        "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
        "-I", str(directory), "-I", str(root / "include"),
        str(root / "src" / "devices" / "I2CProbe.cpp"),
        str(directory / "test.cpp"), "-o", str(executable),
    ], check=True)
    result = subprocess.run([str(executable)], check=True, text=True, capture_output=True)
    assert "0x48 found: CV in ADC1 (or DAC8574 broadcast)" in result.stdout
    assert "0x48 found: possible DAC8574 broadcast" in result.stdout
    assert "I2C bus scan found 1 responding address(es)" in result.stdout
    print("I2C probe host checks passed")