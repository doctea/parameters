#pragma once

#include <Arduino.h>

class TwoWire;

enum class I2CProbeRole : uint8_t {
	CVInput,
	CVOutput
};

enum class I2CProbeStatus : uint8_t {
	NotProbed,
	Found,
	Absent,
	BusError
};

struct I2CAddressRange {
	uint8_t first;
	uint8_t last;
};

constexpr I2CAddressRange I2C_ADDRESSES_ADS1X15 = { 0x48, 0x4B };
constexpr I2CAddressRange I2C_ADDRESSES_DAC8574 = { 0x4C, 0x4F };
constexpr uint8_t I2C_ADDRESS_DAC8574_BROADCAST = 0x48;

#define I2C_PROBE_LABEL_LENGTH 12

struct I2CProbeResult {
	TwoWire *wire = nullptr;
	uint8_t address = 0;
	I2CProbeRole role = I2CProbeRole::CVInput;
	I2CProbeStatus status = I2CProbeStatus::NotProbed;
	uint8_t wire_error = 0;
	char label[I2C_PROBE_LABEL_LENGTH] = "";	// empty when only a possible address

	bool is_configured() const { return label[0] != '\0'; }
};

// Wire.endTransmission() result 0 = ACK, 2 = address NACK; anything else is reported as a bus error
I2CProbeStatus i2c_probe_address(TwoWire *wire, uint8_t address, uint8_t *wire_error = nullptr);

const char *i2c_probe_role_name(I2CProbeRole role);

class I2CProbeTable {
	public:
		static constexpr uint8_t capacity = 16;

		bool add_configured(I2CProbeRole role, TwoWire *wire, uint8_t address, const char *label);
		void add_candidates(I2CProbeRole role, TwoWire *wire, I2CAddressRange range);

		void probe(I2CProbeRole role);

		uint8_t size() const { return count; }
		const I2CProbeResult &get(uint8_t index) const { return entries[index]; }
		const I2CProbeResult *find(TwoWire *wire, uint8_t address) const;
		bool has_role(I2CProbeRole role, bool configured_only = false) const;

		// returns false if there are no entries for the role
		bool format_summary(I2CProbeRole role, char *buffer, size_t buffer_size) const;
		const char *describe(const I2CProbeResult &result) const;

		// probes every 7-bit address on the bus, printing found devices and updating known entries
		uint8_t scan_bus(TwoWire *wire);

	private:
		I2CProbeResult entries[capacity];
		uint8_t count = 0;

		I2CProbeResult *find_or_add(I2CProbeRole role, TwoWire *wire, uint8_t address);
		bool is_possible_dac_broadcast(const I2CProbeResult &result) const;
};
