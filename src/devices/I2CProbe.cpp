#include "devices/I2CProbe.h"

#include <Wire.h>

#include "shared_debug.h"

I2CProbeStatus i2c_probe_address(TwoWire *wire, uint8_t address, uint8_t *wire_error) {
	wire->beginTransmission(address);
	uint8_t error = wire->endTransmission();
	if (wire_error != nullptr)
		*wire_error = error;
	if (error == 0)
		return I2CProbeStatus::Found;
	if (error == 2)
		return I2CProbeStatus::Absent;
	return I2CProbeStatus::BusError;
}

const char *i2c_probe_role_name(I2CProbeRole role) {
	if (role == I2CProbeRole::CVOutput)
		return "CV out";
	return "CV in";
}

I2CProbeResult *I2CProbeTable::find_or_add(I2CProbeRole role, TwoWire *wire, uint8_t address) {
	uint8_t insert_at = count;
	for (uint8_t i = 0; i < count; i++) {
		if (entries[i].wire == wire && entries[i].address == address)
			return &entries[i];
		if (insert_at == count && entries[i].address > address)
			insert_at = i;
	}
	if (count >= capacity) {
		Serial_printf("WARNING: I2CProbeTable full, can't add 0x%02X\n", address);
		return nullptr;
	}
	for (uint8_t i = count; i > insert_at; i--)
		entries[i] = entries[i - 1];
	entries[insert_at] = I2CProbeResult();
	entries[insert_at].wire = wire;
	entries[insert_at].address = address;
	entries[insert_at].role = role;
	count++;
	return &entries[insert_at];
}

bool I2CProbeTable::add_configured(I2CProbeRole role, TwoWire *wire, uint8_t address, const char *label) {
	if (wire == nullptr)
		return false;
	I2CProbeResult *result = find_or_add(role, wire, address);
	if (result == nullptr)
		return false;
	result->role = role;
	strncpy(result->label, label, I2C_PROBE_LABEL_LENGTH - 1);
	result->label[I2C_PROBE_LABEL_LENGTH - 1] = '\0';
	return true;
}

void I2CProbeTable::add_candidates(I2CProbeRole role, TwoWire *wire, I2CAddressRange range) {
	if (wire == nullptr)
		return;
	for (uint8_t address = range.first; address <= range.last; address++)
		find_or_add(role, wire, address);
}

void I2CProbeTable::probe(I2CProbeRole role) {
	for (uint8_t i = 0; i < count; i++) {
		if (entries[i].role != role)
			continue;
		entries[i].status = i2c_probe_address(entries[i].wire, entries[i].address, &entries[i].wire_error);
	}
}

const I2CProbeResult *I2CProbeTable::find(TwoWire *wire, uint8_t address) const {
	for (uint8_t i = 0; i < count; i++) {
		if (entries[i].wire == wire && entries[i].address == address)
			return &entries[i];
	}
	return nullptr;
}

bool I2CProbeTable::has_role(I2CProbeRole role, bool configured_only) const {
	for (uint8_t i = 0; i < count; i++) {
		if (entries[i].role == role && (!configured_only || entries[i].is_configured()))
			return true;
	}
	return false;
}

bool I2CProbeTable::is_possible_dac_broadcast(const I2CProbeResult &result) const {
	if (result.address != I2C_ADDRESS_DAC8574_BROADCAST)
		return false;
	for (uint8_t i = 0; i < count; i++) {
		if (
			entries[i].wire == result.wire
			&& entries[i].role == I2CProbeRole::CVOutput
			&& entries[i].is_configured()
		)
			return true;
	}
	return false;
}

const char *I2CProbeTable::describe(const I2CProbeResult &result) const {
	switch (result.status) {
		case I2CProbeStatus::NotProbed:
			return "?";
		case I2CProbeStatus::BusError:
			return "bus err";
		case I2CProbeStatus::Found:
			if (is_possible_dac_broadcast(result))
				return "DAC bcast?";
			if (result.is_configured())
				return "ok";
			return "extra";
		case I2CProbeStatus::Absent:
			if (result.is_configured())
				return "MISSING";
			return "-";
	}
	return "?";
}

bool I2CProbeTable::format_summary(I2CProbeRole role, char *buffer, size_t buffer_size) const {
	if (buffer_size == 0)
		return false;
	buffer[0] = '\0';
	if (!has_role(role))
		return false;

	int written = snprintf(buffer, buffer_size, "I2C %s:", i2c_probe_role_name(role));
	const char *separator = " ";
	for (uint8_t i = 0; i < count && written >= 0 && (size_t)written < buffer_size; i++) {
		if (entries[i].role != role)
			continue;
		written += snprintf(
			buffer + written,
			buffer_size - written,
			"%s0x%02X %s",
			separator,
			entries[i].address,
			describe(entries[i])
		);
		separator = ", ";
	}
	return true;
}

uint8_t I2CProbeTable::scan_bus(TwoWire *wire) {
	if (wire == nullptr)
		return 0;

	uint8_t found = 0;
	Serial_println("I2C bus scan 0x08-0x77:");
	for (uint8_t address = 0x08; address <= 0x77; address++) {
		uint8_t wire_error = 0;
		I2CProbeStatus status = i2c_probe_address(wire, address, &wire_error);

		I2CProbeResult *known = nullptr;
		for (uint8_t i = 0; i < count; i++) {
			if (entries[i].wire == wire && entries[i].address == address)
				known = &entries[i];
		}
		if (known != nullptr) {
			known->status = status;
			known->wire_error = wire_error;
		}

		if (status == I2CProbeStatus::Absent)
			continue;
		if (status == I2CProbeStatus::BusError) {
			Serial_printf("  0x%02X bus error (Wire error %u)\n", address, wire_error);
			continue;
		}

		found++;
		if (known == nullptr) {
			I2CProbeResult unknown;
			unknown.wire = wire;
			unknown.address = address;
			if (is_possible_dac_broadcast(unknown))
				Serial_printf("  0x%02X found: possible DAC8574 broadcast\n", address);
			else
				Serial_printf("  0x%02X found\n", address);
		} else if (known->is_configured() && is_possible_dac_broadcast(*known)) {
			Serial_printf("  0x%02X found: %s %s (or DAC8574 broadcast)\n", address, i2c_probe_role_name(known->role), known->label);
		} else if (known->is_configured()) {
			Serial_printf("  0x%02X found: %s %s\n", address, i2c_probe_role_name(known->role), known->label);
		} else if (is_possible_dac_broadcast(*known)) {
			Serial_printf("  0x%02X found: %s candidate (or DAC8574 broadcast)\n", address, i2c_probe_role_name(known->role));
		} else {
			Serial_printf("  0x%02X found: unconfigured %s candidate\n", address, i2c_probe_role_name(known->role));
		}
	}

	for (uint8_t i = 0; i < count; i++) {
		if (entries[i].wire == wire && entries[i].is_configured() && entries[i].status != I2CProbeStatus::Found) {
			Serial_printf(
				"  configured %s %s at 0x%02X: %s\n",
				i2c_probe_role_name(entries[i].role),
				entries[i].label,
				entries[i].address,
				describe(entries[i])
			);
		}
	}
	Serial_printf("I2C bus scan found %u responding address(es)\n", found);
	return found;
}
