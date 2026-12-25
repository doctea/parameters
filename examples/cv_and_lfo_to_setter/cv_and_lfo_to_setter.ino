// parameters: modulate a value in your program from a CV input and an LFO.
//
// A Parameter wraps something you want to control (here, a float called `cutoff`).
// ParameterInputs are modulation sources: here a voltage on an analog pin and a free-running LFO.
// Each Parameter has a few modulation slots; each slot mixes one input in by an amount (-1..+1).
//
// Hardware: any Arduino-framework board. Put 0-3.3V on A0 (a pot between 3V3 and GND will do).
// Libraries: foundling, midihelpers, parameters, Functional-Vlpp (doctea fork), LinkedList,
//            ArxTypeTraits.
// Build flags: -DENABLE_CV_INPUT (needed for any voltage source, including analog pins).

#include <Arduino.h>
#include "ParameterManager.h"
#include "voltage_sources/ArduinoPinVoltageSource.h"
#include "parameter_inputs/VoltageParameterInput.h"
#include "parameter_inputs/VirtualParameterInput.h"
#include "parameters/Parameter.h"
#include "bpm.h"   // midihelpers: the global `ticks` counter that LFOs follow

ParameterManager *parameter_manager = new ParameterManager();

float cutoff = 0.0f;    // the thing being modulated

void setup() {
    Serial.begin(115200);
    parameter_manager->init();

    // 1. Voltage sources: where readings come from. Slot 0, pin A0, 0..3.3V.
    VoltageSourceBase *pot = parameter_manager->addVoltageSource(
        new ArduinoPinVoltageSource(0, A0, 0.0f, 3.3f));

    // 2. Inputs: modulation sources a Parameter can be connected to.
    BaseParameterInput *cv  = parameter_manager->addInput(
        new VoltageParameterInput((char*)"A", "CV", pot, 0.005f, UNIPOLAR));
    BaseParameterInput *lfo = parameter_manager->addInput(
        new FreeVirtualParameterInput((char*)"LFO", "Virtual", 200.0f, VIRTUAL_LFO_WAVE_SINE));

    // 3. Parameters: the destinations. This one calls a lambda with a value in 0..100.
    FloatParameter *p = parameter_manager->addParameter(
        new LDataParameter<float>("Cutoff",
            [](float v) { cutoff = v; },     // setter
            []() { return cutoff; },         // getter
            0.0f, 100.0f));

    // 4. Connections: full CV, plus a quarter of the LFO on top.
    p->connect_input(cv, 1.0f);
    p->connect_input(lfo, 0.25f);
}

void loop() {
    // LFOs follow the musical clock (midihelpers' `ticks`, PPQN per beat). A real project
    // runs midihelpers' clock; this example just fakes a steady 120 BPM from millis().
    ticks = (uint32_t)(millis() * (PPQN * 2) / 1000);

    // Reads voltage sources, updates inputs, then applies modulation to every Parameter.
    // Rate-limited internally (every TIME_BETWEEN_CV_INPUT_UPDATES ms by default).
    parameter_manager->throttled_update_cv_input__all();

    static unsigned long last_print = 0;
    if (millis() - last_print > 250) {
        last_print = millis();
        Serial.printf("cutoff = %.1f\n", cutoff);
    }
}
