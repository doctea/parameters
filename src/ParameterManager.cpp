/*#include "ParameterManager.h"

#ifdef ENABLE_SCREEN

#include "shared_debug.h"
    #include "parameter_inputs/ParameterInput.h"
    #include "mymenu_items/ParameterInputViewMenuItems.h"

    void ParameterManager::addAllParameterInputMenuItems(Menu *menu) {
        Serial.println("ParameterManager#addAllParameterInputMenuItems()...");
        for (unsigned int i = 0 ; i < this->available_inputs.size() ; i++) {
            // TODO: probably merge these things into one new type of MenuItem?
            BaseParameterInput *input = this->available_inputs.get(i);
            //Serial.printf("\t%i: doing menu->add for makeMenuItemForParameterInput()..", i);
            //menu->add(this->makeMenuItemForParameterInput(param));

            //this->addParameterInputMenuItems(menu, input);           
            char label[20];
            sprintf(label, "Graph for %c", this->name);

            Serial.printf("\tdoing menu->add for ParameterInputDisplay with label '%s'\n", label);
            input->addMenuControls(menu);
            menu->add(new ParameterInputDisplay(label, this); //, LOOP_LENGTH_TICKS));
            sprintf(label, "Input type for %c", this->name);
            menu->add(new InputTypeSelectorControl(label, input, set_input_type, get_input_type));
            sprintf(label, "Output type for %c", this->name);
            menu->add(new InputTypeSelectorControl(label, input, set_output_type, get_output_type));
        }
    }

#endif*/
/*
#include "ParameterManager.h"

// todo: different implementations depending on whether we have SD card available or not
bool ParameterManager::load_voltage_calibration(int slot) {
    VoltageSourceBase 
}
bool ParameterManager::save_voltage_calibration(int slot) {

}*/

#include <Arduino.h>

#include "ParameterManager.h"

#include "debug.h"

GenericList<BaseParameterInput*> *ParameterManager::get_available_pitch_inputs() {
    static GenericList<BaseParameterInput*> *available_pitch_inputs = new GenericList<BaseParameterInput*>();
    static bool already_calculated = false;
    if (!already_calculated) {
        for (auto* input : *available_inputs) {
            if (input->supports_pitch())
                available_pitch_inputs->add(input);
        }
        already_calculated = true;
    }
    return available_pitch_inputs;
}

FLASHMEM ADCDeviceBase *ParameterManager::addADCDevice(ADCDeviceBase *device) {
    Debug_printf("ParameterManager#addADCDevice(%p)\n", device);
    this->devices->add(device);
    return device;
}

I2CProbeTable *ParameterManager::get_i2c_probe_table() {
    if (this->i2c_probe_table == nullptr)
        this->i2c_probe_table = new I2CProbeTable();
    return this->i2c_probe_table;
}

void ParameterManager::addI2COutputDevice(const char *label, TwoWire *wire, uint8_t address) {
    I2CProbeTable *table = this->get_i2c_probe_table();
    table->add_configured(I2CProbeRole::CVOutput, wire, address, label);
    table->add_candidates(I2CProbeRole::CVOutput, wire, I2C_ADDRESSES_DAC8574);
}

void ParameterManager::probe_i2c_devices(I2CProbeRole role) {
    I2CProbeTable *table = this->get_i2c_probe_table();
    if (role == I2CProbeRole::CVInput) {
        uint8_t adc_number = 0;
        for (auto* device : *devices) {
            adc_number++;
            TwoWire *wire = device->get_i2c_bus();
            if (wire == nullptr)
                continue;
            char label[I2C_PROBE_LABEL_LENGTH];
            snprintf(label, sizeof(label), "ADC%u", adc_number);
            table->add_configured(I2CProbeRole::CVInput, wire, device->get_i2c_address(), label);
            table->add_candidates(I2CProbeRole::CVInput, wire, device->get_i2c_possible_addresses());
        }
    }
    table->probe(role);
}

uint8_t ParameterManager::scan_i2c_bus(TwoWire *wire) {
    return this->get_i2c_probe_table()->scan_bus(wire);
}

FLASHMEM VoltageSourceBase *ParameterManager::addVoltageSource(VoltageSourceBase *voltage_source) {
    Debug_printf("ParameterManager#addVoltageSource(%p)\n", voltage_source);
    Serial_printf("ParameterManager#addVoltageSource(%p)\n", voltage_source);

    if (voltage_source==nullptr) {
        Serial_println("WARNING: ParameterManager#addVoltageSource() was passed a nullptr!!!");
    }
    this->voltage_sources->add(voltage_source);
    return voltage_source;
}

BaseParameterInput *ParameterManager::addInput(BaseParameterInput *input) {
    Debug_printf("ParameterManager#addInput(%p)\n", input);
    #ifdef ENABLE_SCREEN
        input->colour = parameter_input_colours[this->available_inputs->size() % (sizeof(parameter_input_colours)/2)];
    #endif
    this->available_inputs->add(input);
    // this->available_inputs_hash->put(String(input->name), input);
    return input;
}

FLASHMEM FloatParameter *ParameterManager::addParameter(FloatParameter *parameter) {
    Debug_printf("ParameterManager#addParameter(%p), labeled '%s'\n", parameter, parameter->label);

    // check if the parameter is already in the list
    for (auto* p : *this->available_parameters) {
        if (p == parameter) 
            return parameter;
    }

    this->available_parameters->add(parameter);
    return parameter;
}

/*FLASHMEM FloatParameter *ParameterManager::addParameter(ICalibratable *parameter) {
    Debug_printf("ParameterManager#addParameter(%p), labeled '%s'\n", parameter, parameter->label);
    this->available_parameters->add((FloatParameter*)parameter);
    #ifdef LOAD_CALIBRATION_ON_BOOT
        Debug_printf("Loading calibration for %s\n", parameter->label);
        parameter->load_calibration();
    #endif
    return (FloatParameter*)parameter;
}*/

FLASHMEM void ParameterManager::addParameters(ParameterList *parameters) {
    if (parameters==nullptr) 
        return;
    Debug_println(F("ParameterManager#addParameters()..")); Serial_flush();
    Debug_printf(F("\t\tpassed @%p, has size %i\n"), parameters, parameters->size()); Serial_flush();
    for (auto* p : *parameters) {
        Debug_printf(F("\t adding parameter '%s'\n"), p->label); Serial_flush();
        //this->available_parameters->add(p);
        this->addParameter(p);
        Debug_printf(F("..added\n")); Serial_flush();
    }
    Debug_println(F("finished in addParameters"));
}

void ParameterManager::process_calibration() {
    volatile static bool calibrating = false;
    if (!calibrating && this->pending_calibration()) {
        calibrating = true;
        this->parameter_to_calibrate->calibrate();
        calibrating = false;
        this->parameter_to_calibrate = nullptr;
    }
}

#ifdef ENABLE_SCREEN
    #include "menuitems_quickpage.h"

    FLASHMEM void ParameterManager::addAllParameterInputMenuItems(Menu *menu, bool page_per_input) {
        const char *last_group_name = nullptr;

        menu->add_page("QuickJumpInputs", C_WHITE, true, "Navigation");
        CustomQuickPagesMenuItem *quickjump = new CustomQuickPagesMenuItem("QuickJump to Inputs");
        menu->add(quickjump);
        page_t *started_page = menu->get_selected_page();   // for remembering what page the quickjump menu itself is

        // add the behaviours quickjump page to the 'main' menu quickjump list
        menu->remember_opened_page(
            menu->get_page_index_for_name(menu->get_selected_page()->title), 
            true
        );

        for (auto* parameter_input : *available_inputs) {
            //Serial.printf("!!! Adding parameter menu items for %s\tfrom %s!\n", parameter_input->name, parameter_input->group_name);
            char label[MENU_C_MAX];
            if (last_group_name!=parameter_input->group_name || page_per_input) {                        
                if (page_per_input)
                    snprintf(label, MENU_C_MAX, "%s: %s", parameter_input->group_name, parameter_input->name);
                else
                    snprintf(label, MENU_C_MAX, "%s inputs", parameter_input->group_name);
                menu->add_page(label, parameter_input->colour, true, "Parameter Inputs");
                last_group_name = parameter_input->group_name;
                snprintf(label, MENU_C_MAX, "%s ", last_group_name);

                // add page to behaviour quickjump, so long as isn't itself
                if (started_page!=menu->get_selected_page())
                    quickjump->add_page(menu->get_selected_page());
            }
            parameter_input->menu_page = menu->get_selected_page();
            //this->addParameterInputMenuItems(menu, parameter_input, label); //label_prefix);
            SubMenuItem *submenu = parameter_input->makeControls(label);
            if (submenu != nullptr) {
                menu->add(submenu);
            }
        }
    }

    #include "mymenu_items/ParameterInputViewCombined.h"

    // TODO: this currently has to be done after the parameterinputdisplay controls have already been generated -- modify so that it does not rely on this!
    FLASHMEM void ParameterManager::addAllParameterInputOverviews(Menu *menu) {
        const char *last_group_name = nullptr;

        menu->add_page("QuickJumpOverview", C_WHITE, true, "Navigation");
        CustomQuickPagesMenuItem *quickjump = new CustomQuickPagesMenuItem("QuickJump to Overviews");
        menu->add(quickjump);
        page_t *started_page = menu->get_selected_page();   // for remembering what page the quickjump menu itself is
        menu->remember_opened_page(
            menu->get_page_index_for_name(menu->get_selected_page()->title), 
            true
        );

        ParameterInputCombinedDisplay *combined_display = nullptr;

        for (auto* parameter_input : *available_inputs) {
            //Serial.printf("!!! Adding parameter menu items for %s\tfrom %s!\n", parameter_input->name, parameter_input->group_name);
            char label[MENU_C_MAX];
            if (last_group_name!=parameter_input->group_name) {                        
                snprintf(label, MENU_C_MAX, "%s Overview", parameter_input->group_name);
                menu->add_page(label, parameter_input->colour, true, "Navigation");
                last_group_name = parameter_input->group_name;
                //snprintf(label, MENU_C_MAX, "%s ", last_group_name);

                combined_display = new ParameterInputCombinedDisplay(label, menu->tft->height() - 20);
                menu->add(combined_display);

                // add page to behaviour quickjump, so long as isn't itself
                if (started_page!=menu->get_selected_page())
                    quickjump->add_page(menu->get_selected_page());
            }

            if (combined_display!=nullptr) 
                combined_display->add_parameter_input_display(parameter_input->parameter_input_display);
        }

    }
#endif


void parameter_manager_calibrate(ICalibratable* v) {
    parameter_manager->queue_calibration(v);
}

void parameter_manager_save_system_settings() {
    if (parameter_manager != nullptr && parameter_manager->save_system_settings_callback != nullptr)
        parameter_manager->save_system_settings_callback();
}
