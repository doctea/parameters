#ifdef ENABLE_SCREEN

#include "parameters/Parameter.h"
#include "mymenu_items/ParameterMenuItems_lowmemory.h"

#include "mymenu_items/ParameterMenuItems_Range.h"

lowmemory_controls_t lowmemory_controls;


void ensure_shared_lowmemory_controls() {
    // Value|Min|Max|Output top row
    if (lowmemory_controls.parameter_amount_controls == nullptr)
        lowmemory_controls.parameter_amount_controls = new ParameterMenuItem("Amounts and range", &lowmemory_controls.parameter, false);

    // One row per modulation slot — separate top-level items for direct navigation
    for (uint_fast8_t i = 0; i < MAX_SLOT_CONNECTIONS; i++) {
        if (lowmemory_controls.slot_rows[i] == nullptr) {
            char slot_label[MAX_SLOT_LABEL_LENGTH];
            snprintf(slot_label, sizeof(slot_label), "Modulation Slot %i", (int)(i + 1));
            lowmemory_controls.slot_rows[i] = new ParameterModSlotRow(slot_label, &lowmemory_controls.parameter, i);
        }
        if (i > 0)
            lowmemory_controls.slot_rows[i - 1]->link_next(lowmemory_controls.slot_rows[i]);
    }
}

void create_low_memory_parameter_controls_actual() {
    ensure_shared_lowmemory_controls();
    menu->add(lowmemory_controls.parameter_amount_controls);
    for (uint_fast8_t i = 0; i < MAX_SLOT_CONNECTIONS; i++) {
        menu->add(lowmemory_controls.slot_rows[i]);
    }
}

void add_lowmemory_parameter_controls(
    MenuItemList *items,
    const char *selector_label,
    ParameterList *parameters,
    int_fast16_t default_fg
) {
    ensure_shared_lowmemory_controls();

    ParameterMenuItemSelector *selector = new ParameterMenuItemSelector(selector_label, parameters);
    items->add(selector);
    items->add(new LowMemorySwitcherMenuItem((char *)"", parameters, selector, default_fg));
    items->add(lowmemory_controls.parameter_amount_controls);
    for (uint_fast8_t i = 0; i < MAX_SLOT_CONNECTIONS; i++) {
        items->add(lowmemory_controls.slot_rows[i]);
    }
}

// add controls for several parameters in one place, with a UI to switch between them
// todo: add support for the CustomTypeControls of the parameters too..
//        ^ for this, perhaps we create and store the MenuItemList* created by addCustomTypeControls
//          and then we render them in the LowMemoryEmbedMenuItem.
void create_low_memory_parameter_controls(const char *label, ParameterList *parameters, int_fast16_t default_fg) {
    ////// control to select which parameter the other controls will edit
    ParameterMenuItemSelector *parameter_selector = new ParameterMenuItemSelector(label, parameters);
    //if (lowmemory_controls.parameter_selector==nullptr)
        //lowmemory_controls.parameter_selector = new ParameterMenuItemSelector(label, parameters);
    menu->add(new LowMemorySwitcherMenuItem((char*)"switcher", parameters, parameter_selector, default_fg));
    lowmemory_controls.parameter = parameter_selector->parameter;
    menu->add(parameter_selector);

    create_low_memory_parameter_controls_actual();
}

// add controls for a single parameter
void create_low_memory_parameter_controls(const char *label, FloatParameter *parameter, int_fast16_t default_fg) {
    //Serial.printf("before create_low_memory_parameter_controls(%s), RAM usage is %u\n", label, freeRam()); Serial.flush();

    // add the custom controls for this parameter first
    MenuItemList *custom_controls = new MenuItemList();
    parameter->addCustomTypeControls(custom_controls);
    //Serial.printf("after addCustomTypeControls for %s, RAM usage is %u\n", label, freeRam()); Serial.flush();
    menu->add(custom_controls);
    //Serial.printf("after menu->add(custom_controls) for %s, RAM usage is %u\n", label, freeRam()); Serial.flush();
    //if (custom_controls->size()==0)   // crashes if we do this
    //    delete custom_controls;

    // then add the low memory version of the controls
    menu->add(new LowMemoryEmbedMenuItem((char*)"single", parameter, default_fg));
    lowmemory_controls.parameter = parameter;

    create_low_memory_parameter_controls_actual();
}

#endif