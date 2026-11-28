#pragma once

#include "devices/I2CProbe.h"

extern int initialised_voltage_source_count;

class VoltageSourceBase;

class ADCDeviceBase {
    public:
        ADCDeviceBase () {

        }

        virtual void init() {};
        // create the next appropriate VoltageSource object; returns nullptr if there's none left
        virtual VoltageSourceBase *make_voltage_source();
        virtual VoltageSourceBase *make_voltage_source(int global_slot) = 0;

        // nullptr if this device isn't on an i2c bus
        virtual TwoWire *get_i2c_bus() { return nullptr; }
        virtual uint8_t get_i2c_address() { return 0; }
        virtual I2CAddressRange get_i2c_possible_addresses() { return { 0, 0 }; }

};
