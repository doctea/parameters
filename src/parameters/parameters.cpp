#include "parameters/Parameter.h"
#include "parameter_inputs/ParameterInput.h"

#ifdef ENABLE_SCREEN 

//template<class TargetClass, class DataType>
/*void DataParameter::on_unbound(BaseParameterInput *input) {
    this->setParamValue(0.0f);
}*/

#include "menu.h"

//#include "Parameter.h"
#include "parameters/ToggleParameter.h"
#include "mymenu_items/ToggleMenuItems.h"
#include "menuitems_numbers.h"
#include "submenuitem.h"

#include "mymenu_items/ParameterInputMenuItems.h"
#include "mymenu_items/ParameterMenuItems_Range.h"

#include "menuitems_graphical_display.h"

// just main control, with (no?) amounts 
FLASHMEM MenuItem *FloatParameter::makeControl() {
    Debug_printf(F("FloatParameter#makeControl for %s\n"), this->label);
    // first set up the submenu to hold the values
    ParameterValueMenuItem *menuitem = new ParameterValueMenuItem(this->label, &self);

    return menuitem;
}

/*FLASHMEM LinkedList<MenuItem *> *FloatParameter::makeControls() {
    // dummy version for debugging/testing
    LinkedList<MenuItem *> *controls = new LinkedList<MenuItem *>();
    return controls;
}*/

FLASHMEM MenuItemList *FloatParameter::makeControls() {
    Debug_printf(F("FloatParameter#makeControls for %s - is_modulatable is %s\n"), this->label, this->is_modulatable() ? "true" : "false");

    // list for storing all the controls we're about to add
    MenuItemList *controls = new MenuItemList();

    // add any custom controls that the particular parameter type wants to add (eg CC+channel selectors for MIDICCParameters)
    this->addCustomTypeControls(controls);

    // if can't be modulated then just add simple control
    // todo: is this actually used by anything?  what does it do?
    if (!this->is_modulatable()) {
        Debug_printf(F("WARNING: %s is NOT modulatable but asked to create modulatable controls!"), this->label);
        controls->add(this->makeControl());
        return controls;
    }

    // Value|Min|Max|Output top row
    ParameterMenuItem *fullmenuitem = new ParameterMenuItem(this->label, &this->self, false);
    controls->add(fullmenuitem);

    // One row per modulation slot — added as separate top-level items for direct navigation
    ParameterModSlotRow *previous_row = nullptr;
    for (uint_fast8_t i = 0; i < MAX_SLOT_CONNECTIONS; i++) {
        char slot_label[MAX_SLOT_LABEL_LENGTH];
        snprintf(slot_label, sizeof(slot_label), "Modulation Slot %i", i + 1);
        ParameterModSlotRow *row = new ParameterModSlotRow(slot_label, &this->self, i);
        if (previous_row != nullptr) previous_row->link_next(row);
        previous_row = row;
        controls->add(row);
    }

    //ToggleControl<bool> *debug = new ToggleControl<bool>("Debug", &this->debug, nullptr);
    //controls->add(debug);
    //controls->add(new GraphicalValueDisplay<float>("Value", &this->lastOutputNormalValue, this->minimumNormalValue, this->maximumNormalValue));

    return controls;
}
#endif


#define USE_REAL_FLOATS
#ifndef USE_REAL_FLOATS
    // NOT WORKING PROPERLY !!!! get the modulation amount to use
    float FloatParameter::get_modulation_value() {
            int_fast16_t modulation = 0;
            int_fast8_t number_of_modulations = 0;
            if (this->connections[0].amount==0.0f && this->connections[1].amount==0.0f && this->connections[2].amount==0.0f)
                return 0.0f;

            for (int_fast8_t i = 0 ; i < MAX_SLOT_CONNECTIONS ; i++) {
                if (this->connections[i].parameter_input!=nullptr && this->connections[i].amount!=0.0f) {
                    int amt_int = this->connections[i].amount * 100;
                    int nml_int = this->connections[i].parameter_input->get_normal_value() * 100;
                    modulation += (
                        amt_int * nml_int
                        //this->connections[i].parameter_input->get_normal_value() * this->connections[i].amount
                    );
                    number_of_modulations++;
                }
            }
            if (this->debug && number_of_modulations>0) 
                Debug_printf(F("%s#get_modulation_value()\treturning\t%f from\t%i modulations\n"), this->label, modulation, number_of_modulations);
            /*else {
                Serial.printf("%s#get_modulation_value() got no modulations\n", this->label);
            }*/
            return ((float)modulation)/100.0f;
            //this->parameter->modulateValue(modulation);
    }
#else
    // account for rounding errors that are causing spurious modulation
    bool FloatParameter::is_modulation_slot_active(int slot) {
        if (!is_valid_slot(slot)) return false;

        return (
            this->connections[slot].parameter_input!=nullptr 
            && fabsf(this->connections[slot].amount) >= MODULATION_THRESHOLD
        );
    }
    // get the modulation amount to use
    float FloatParameter::get_modulation_value() {
        float modulation = 0.0f;
        int_fast8_t number_of_modulations = 0;
            
        for (uint_fast8_t i = 0 ; i < MAX_SLOT_CONNECTIONS ; i++) {
            if (is_modulation_slot_active(i)) {
                float nml = 0.0f;

                // Per-slot sample & hold: tick_sh() captures samples at tick boundaries;
                // get_modulation_value() is read-only — it just consumes the stored sample.
                const SHMode sh = this->connections[i].sh_mode;
                const bool sh_active = (sh != SH_OFF);

                if (sh_active) {
                    // Use the sample captured by tick_sh() at the last tick boundary.
                    // If tick_sh() has not been wired into the clock tick, sh_last_sample
                    // stays at 0.0f until the first tick_sh() call.
                    nml = this->connections[i].sh_last_sample;
                } else {
                    switch (this->connections[i].polar_mode) {
                        case MOD_SLOT_BI_NATIVE:
                            // aka B+-
                            // Bipolar source (-1..1). Scaled by 0.5 so that amount=1.0 sweeps ±50% of the
                            // full normal span — giving a clean 0..1 sweep when base=0.5 (no early saturation).
                            // Use amount=2.0 to sweep the full span from a base at the edge of the range.
                            nml = this->connections[i].parameter_input->get_normal_value_bipolar() * 0.5f;
                            break;
                        case MOD_SLOT_UNI_CENTERED:
                            // aka U+-
                            // Unipolar source (0..1) re-centred to bipolar (-1..1), then scaled by 0.5.
                            // Same semantics as B+-: amount=1.0 sweeps ±50% of the span from base.
                            nml = this->connections[i].parameter_input->get_normal_value_unipolar();
                            nml = (-1.0f + (nml * 2.0f)) * 0.5f;
                            break;
                        case MOD_SLOT_UNI_RAW:
                        default:
                            // aka U+
                            // for unipolar inputs in 'raw' mode, the modulation amount is scaled by the raw unipolar
                            // value of the input (0 to 1), so that a full positive value can fully reinforce the
                            // parameter, but the input cannot invert it (as the negative range is not used)
                            nml = this->connections[i].parameter_input->get_normal_value_unipolar();
                            break;
                    }
                }

                // todo: check connection mode and use += or *= as appropriate
                if (this->connections[i].operation_mode == MOD_SLOT_SUM) {
                    // Serial_printf("%s#get_modulation_value() summing by %f\n", this->label, (nml * this->connections[i].amount));
                    modulation += (nml * this->connections[i].amount);
                } else if (this->connections[i].operation_mode == MOD_SLOT_MULT) {
                    // Serial_printf("%s#get_modulation_value() multiplying by %f\n", this->label, (nml * this->connections[i].amount));
                    modulation *= (nml * this->connections[i].amount);
                }
                number_of_modulations++;
            }
            // Serial_printf("%s#get_modulation_value() processed modulation slot %i, final modulation value %f\n", this->label, i, modulation);
        }
        if (this->debug && number_of_modulations>0) 
            Debug_printf(F("%s#get_modulation_value()\treturning\t%f from\t%i modulations\n"), this->label, modulation, number_of_modulations);
        /*else {
            Serial.printf("%s#get_modulation_value() got no modulations\n", this->label);
        }*/
        return modulation;
        //this->parameter->modulateValue(modulation);
    }

    // Called on every clock tick (via parameter_manager->tick_sh() from do_tick()).
    // Captures S&H samples for all active slots at the correct tick boundaries.
    // Uses UINT32_MAX as a "never sampled" sentinel so that enabling S&H mid-phrase
    // takes an immediate sample rather than holding 0.0f until the next boundary.
    // If a boundary tick is missed (system overload), sh_last_sample retains the last
    // correctly-captured value — get_modulation_value() keeps using it until the next
    // boundary fires (correct S&H hold behaviour).
    void FloatParameter::tick_sh(uint32_t current_tick) {
        for (uint_fast8_t i = 0; i < MAX_SLOT_CONNECTIONS; i++) {
            if (!is_modulation_slot_active(i)) continue;
            const SHMode sh = this->connections[i].sh_mode;
            if (sh == SH_OFF) continue;
            const uint32_t sh_period = get_sh_ticks_for_mode(sh);
            if (sh_period == 0) continue;
            // Sample at tick boundaries OR on first use (sh_last_tick == UINT32_MAX).
            const bool on_boundary = (current_tick % sh_period == 0);
            const bool first_use   = (this->connections[i].sh_last_tick == UINT32_MAX);
            if (!on_boundary && !first_use) continue;
            float nml = 0.0f;
            switch (this->connections[i].polar_mode) {
                case MOD_SLOT_BI_NATIVE:
                    nml = this->connections[i].parameter_input->get_normal_value_bipolar() * 0.5f;
                    break;
                case MOD_SLOT_UNI_CENTERED:
                    nml = this->connections[i].parameter_input->get_normal_value_unipolar();
                    nml = (-1.0f + (nml * 2.0f)) * 0.5f;
                    break;
                case MOD_SLOT_UNI_RAW:
                default:
                    nml = this->connections[i].parameter_input->get_normal_value_unipolar();
                    break;
            }
            this->connections[i].sh_last_sample = nml;
            this->connections[i].sh_last_tick = current_tick;
        }
    }
#endif


// todo: merge this with Parameter.cpp