#pragma once

#ifndef TIME_BETWEEN_CV_INPUT_UPDATES
    #define TIME_BETWEEN_CV_INPUT_UPDATES 5
#endif

#if defined(USE_UCLOCK) 
    #if defined(CORE_TEENSY)
#include "shared_debug.h"
        #include <util/atomic.h>
        #define USE_ATOMIC
    #elif defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
        #include "uClock.h"
        #include "SimplyAtomic.h"
        #define ATOMIC_BLOCK(X) ATOMIC()
        #define USE_ATOMIC      // Microlidian actually seems to work fine even without enabling this
    #endif    
#endif

#ifndef FASTRUN
    #define FASTRUN 
#endif

//#include "Config.h"

//#define ENABLE_DEBUG_SERIAL 

#include "debug.h"

#include "voltage_sources/VoltageSource.h"
#include "parameters/Parameter.h"
#include "parameter_inputs/ParameterInput.h"
#include "devices/ADCDevice.h"

//#include "mymenu_items/ParameterInputViewMenuItems.h"

#include <GenericList.h>
#include "parameter_list.h"

#include <profiling.h>

#ifdef ENABLE_SCREEN
  #include "submenuitem_bar.h"
  #include "mymenu_items/ParameterInputViewMenuItems.h"
  #include "colours.h"
  #include "menuitems_lambda.h"
  #include "menuitems_action.h"
  #ifdef ENABLE_CV_INPUT
    #include "voltage_sources/ADSVoltageSource.h"
    #ifndef DISABLE_CV_INPUT_CAL_WIZARD
      #include "mymenu_items/CVInputCalibrationControls.h"
    #endif
  #endif
#endif

#ifdef ENABLE_STORAGE
    #include "saveload_settings.h"
#endif

int freeRam();

class ParameterManager 
    #ifdef ENABLE_STORAGE
        : public SHDynamic<32, 4>  // many input children; few own settings
    #endif
    {
    public:
        bool debug = false;

        bool (*save_system_settings_callback)() = nullptr;
        bool (*load_system_settings_callback)() = nullptr;

        GenericList<ADCDeviceBase*>      *devices = new GenericList<ADCDeviceBase*>();  // actual i2c ADC devices, potentially with multiple channels
        GenericList<VoltageSourceBase*>  *voltage_sources = new GenericList<VoltageSourceBase*>();  // voltage-measuring channels
        GenericList<BaseParameterInput*> *available_inputs = new GenericList<BaseParameterInput*>();  // ParameterInputs, ie wrappers around input mechanism, assignable to a Parameter
        ParameterList     *available_parameters = new ParameterList();        // Parameters, ie wrappers around destination object

        // Hashtable<String, BaseParameterInput*> *available_inputs_hash = nullptr; //= new Hashtable<String, BaseParameterInput*>();

        FloatParameter *param_none = nullptr;        // 'blank' parameter used as default mapping

        #ifdef ENABLE_SCREEN
        // https://rgbcolorpicker.com/565/table
        uint16_t parameter_input_colours[15] = {
            RED,
            YELLOW,
            0x867d, // skyblue // cornflourblue BLUE,
            ORANGE,
            0x7fe0, // chartreuse
            0xfbea, // coral
            0x8dd1, // darkseagreen
            0xfb56, // hotpink
            0xdd1b, // plum
            0xd5fa, // thistle
            0xfea0, // gold
            0xef31, // khaki
            0xdfff, // lightcyan
            0xbaba, // mediumorchid
            0x07ef, // springgreen
            /*PURPLE,
            32 + ((YELLOW + BLUE) / 3),
            (ORANGE + BLUE) / 2,
            (GREEN + RED) / 2,
            (GREEN + ORANGE) / 2*/
        };
        #endif

        ParameterManager () {
            // this->available_inputs_hash = new Hashtable<String, BaseParameterInput*>();

            #ifdef ENABLE_STORAGE
                this->set_path_segment("ParameterManager");
            #endif
        }
        ~ParameterManager () {}

        FLASHMEM void init() {
            this->param_none = this->addParameter(new FloatParameter((char*)"None"));
        }

        GenericList<BaseParameterInput*> *get_available_pitch_inputs();
        FLASHMEM ADCDeviceBase *addADCDevice(ADCDeviceBase *device);
        FLASHMEM VoltageSourceBase *addVoltageSource(VoltageSourceBase *voltage_source);
        //FLASHMEM 
        BaseParameterInput *addInput(BaseParameterInput *input);
        FLASHMEM FloatParameter *addParameter(FloatParameter *parameter);
        //FLASHMEM FloatParameter *addParameter(ICalibratable *parameter);
        FLASHMEM void addParameters(ParameterList *parameters);
        
        // initialise devices and add all their voltage sources
        //FLASHMEM  // making this FLASHMEM seems to cause crashes?!
        void auto_init_devices() {
            //char parameter_input_name = 'A';
            for (auto* device : *devices) {
                Debug_printf("ParameterManager#auto_init_devices calling init() on a device\n");
                device->init();

                VoltageSourceBase *vs = device->make_voltage_source();
                uint_least8_t counter = 0;
                while (vs != nullptr) {
                    Debug_printf("\tParameterManager#auto_init_devices adding voltage source count %i\n", counter);
                    this->addVoltageSource(vs);
                    //this->addInput(device->make_input_for_source(parameter_input_name++, vs));
                    Debug_printf("\tParameterManager#auto_init_devices calling make_voltage_source on count %i\n", counter);
                    vs = device->make_voltage_source();
                    counter++;
                }
            }

            Debug_println("Finished auto_init_devices.");
        }

        // allocated on first use, so consumers without i2c devices only pay for the pointer
        I2CProbeTable *i2c_probe_table = nullptr;
        I2CProbeTable *get_i2c_probe_table();
        // register an app-owned DAC8574 so that it and its possible addresses are probed as CV outputs
        void addI2COutputDevice(const char *label, TwoWire *wire, uint8_t address);
        // caller must have started the bus; CVInput also registers the i2c ADCs from devices
        void probe_i2c_devices(I2CProbeRole role);
        uint8_t scan_i2c_bus(TwoWire *wire);

        FASTRUN FloatParameter *getParameterForName(const char *parameter_name) {
            // todo: turn into hashtable
            for (auto* param : *available_parameters) {
                if (strcmp(param->label, parameter_name)==0)
                    return param;
            }
            Serial_printf("WARNING: getParameterForName couldn't find parameter with name '%s'\n", parameter_name);
            return nullptr;
        }

        // expects "Group:Name"
        FASTRUN BaseParameterInput *getInputForGroupAndName(const char *group_and_name) {
            for (auto* input : *available_inputs) {
                if (input->matches_group_and_label(group_and_name))
                    return input;
            }
            return nullptr;
        }
        FASTRUN BaseParameterInput *getInputForName(const char *input_name) {
            // todo: could perhaps mildly optimise this so that search starts at the last found entry, for very mild speedup when loading from save files?
            for (auto* input : *available_inputs) {
                if (input->matches_label(input_name))
                    return input;
            }
            return nullptr;
            /*int index = this->getInputIndexForName(input_name);
            if (index!=-1) return this->available_inputs->get(index);
            return nullptr;*/
        }
        FASTRUN int getInputIndexForName(const char *input_name) {
            int idx = 0;
            for (auto* input : *available_inputs) {
                if (input->matches_label(input_name))
                    return idx;
                ++idx;
            }
            return -1;
        }
        FASTRUN int getInputIndex(BaseParameterInput *param) {
            if (param==nullptr) return -1;
            int idx = 0;
            for (auto* input : *available_inputs) {
                if (param==input)
                    return idx;
                ++idx;
            }
            return -1;
            //return this->getInputIndexForName(param->name);
        }
        FASTRUN BaseParameterInput *getInputForIndex(uint32_t index) {
            if (index < 0 || index >= this->available_inputs->size()) return nullptr;
            return this->available_inputs->get(index);
        }
        /*FASTRUN int getPitchInputIndex(BaseParameterInput *param) {
            if (param==nullptr) return -1;
            GenericList<BaseParameterInput*> *pitch_inputs = this->get_available_pitch_inputs();
            const unsigned int size = pitch_inputs->size();
            for (unsigned int i = 0 ; i < size ; i++) {
                if (param==pitch_inputs->get(i))
                    return i;
            }
            return -1;
            //return this->getInputIndexForName(param->name);
        }*/

        // read the values, but don't pass them on outside
        //FASTRUN 
        void update_voltage_sources() {
            PROFILE_SLOT(p_vs_channel_update, "VS channel update()");
            PROFILE_SLOT(p_vs_discard_update, "VS discard_update()");
            //if (this->debug) Serial.printf(F("ParameterManager#update_voltage_sources()"));
            // round robin reading so they get a chance to settle in between adc reads?
            const uint_fast8_t size = voltage_sources->size();
            if (size==0) return;
            static uint_fast8_t last_read = 0;

            //if (this->debug) Serial.printf(F("ParameterManager#update_voltage_sources() about to read from %i\n"), last_read);
            if (this->debug) voltage_sources->get(last_read)->debug = true;

            PROFILE_START(p_vs_channel_update);
            voltage_sources->get(last_read)->update();
            PROFILE_STOP(p_vs_channel_update);

            //if (this->debug) Serial.printf(F("ParameterManager#update_voltage_sources() just did read from %i\n"), last_read);
            //#ifdef ENABLE_PRINTF
                if (this->debug) {
                    //Serial.printf("Reading from ADC %i...", last_read);
                    Serial_printf("update_voltage_sources read value %f\n", voltage_sources->get(last_read)->current_value);
                }
            //#endif

            last_read++;
            if (last_read>=size)
                last_read = 0;

            // discard_update() ("settling pre-read") removed — costs ~350µs and gives negligible accuracy benefit
            //PROFILE_START(p_vs_discard_update);
            //voltage_sources->get(last_read)->discard_update();
            //PROFILE_STOP(p_vs_discard_update);

            /*  // simple reading of all of them    
            for (unsigned int i = 0 ; i < voltage_sources->size() ; i++) {
                voltage_sources->get(i)->update();
            }*/
        }

        // update the ParameterInputs with the latest values from the VoltageSources
        FASTRUN void update_inputs() {
            PROFILE_SLOT(p_pm_update_inputs, "PM update_inputs [tot]");
            PROFILE_SLOT(p_pm_input_loop,   "PM input loop() [iter]");
            PROFILE_START(p_pm_update_inputs);
            // process any waiting calibration
            // TODO: see if we can move this back here again
            //this->process_calibration();

            for (auto* input : *available_inputs) {
                //Serial.printf("ParameterManager#update_inputs updating input..."); Serial_flush();
                PROFILE_START(p_pm_input_loop);
                input->loop();
                PROFILE_STOP(p_pm_input_loop);
                //Serial.println("looped()!"); Serial_flush();
            }
            PROFILE_STOP(p_pm_update_inputs);
        }

        unsigned long profile_update_mixers = 0;
        // update every parameter's values based on the mixed ParameterInputs
        FASTRUN void update_mixers() {
            PROFILE_SLOT(p_pm_update_mixers,  "PM update_mixers [tot]");
            PROFILE_SLOT(p_pm_mixer_update,   "PM update_mixer [iter]");
            PROFILE_START(p_pm_update_mixers);
            // this is going to be pretty intensive; may need to adjust the way this works...
            //unsigned long update_mixers_started = micros();
            //ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
                if (debug) Serial_printf("update_mixers has %i parameters to process\n", this->available_parameters->size());
                for (auto* param : *this->available_parameters) {
                    if (param!=nullptr) {
                        PROFILE_START(p_pm_mixer_update);
                        param->update_mixer();
                        PROFILE_STOP(p_pm_mixer_update);
                    }
                }
            //}
            //unsigned long update_mixers_finished = micros();
            //this->profile_update_mixers = update_mixers_finished - update_mixers_started;
            PROFILE_STOP(p_pm_update_mixers);
        }

        // Called on every clock tick to capture S&H samples for all parameters at tick boundaries.
        // Wire into the clock tick callback: parameter_manager->tick_sh() in do_tick().
        // O(N×slots) but exits early for most slots (sh_mode==SH_OFF or not on boundary).
        FASTRUN void tick_sh() {
            for (auto* param : *this->available_parameters) {
                if (param != nullptr) param->tick_sh(::ticks);
            }
        }

        // update X mixers at a time
        // NOTE: left as index-based loop — 'pos' is a static window offset that may be non-zero,
        // requiring an iterator-advance skip which obscures intent. Since concurrent access is not
        // a concern here (single-core hot path), this is safe as-is.
        FASTRUN void update_mixers_sliced(int_fast8_t proportion = 3) {
            static uint_fast16_t pos = 0;
            const uint_fast16_t SLICE_SIZE = this->available_parameters->size() / proportion;
            const uint_fast16_t available_parameters_size = this->available_parameters->size();
            for (uint_fast16_t i = pos ; i < available_parameters_size && i < SLICE_SIZE ; i++) {
                this->available_parameters->get(i)->update_mixer();
            }
            if (pos>=available_parameters_size) pos = 0;
        }

        FLASHMEM // causes a section type conflict with 'void setup_cv_input()'
        void setDefaultParameterConnections() {
            //Debug_printf(F("ParameterManager#setDefaultParameterConnections() has %i parameters to map to %i inputs..\n"), this->available_parameters->size(), this->available_inputs->size());
            for (auto* param : *this->available_parameters) {
                // todo: make this configurable dynamically / load defaults from save file
                for (unsigned int i = 0; i < MAX_SLOT_CONNECTIONS; i++)
                    param->set_slot_input(i, available_inputs->get(i));
            }
        }

        #ifdef ENABLE_SCREEN
            void addSystemSettingsActionItems(Menu *menu) {
                menu->add(new LambdaActionConfirmItem("SaveSys", [=]() -> void {
                    if (this->save_system_settings_callback != nullptr) {
                        this->save_system_settings_callback();
                    } else {
                        Serial_println(F("Save System Settings callback not configured"));
                    }
                }));
                menu->add(new LambdaActionConfirmItem("LoadSys", [=]() -> void {
                    if (this->load_system_settings_callback != nullptr) {
                        this->load_system_settings_callback();
                    } else {
                        Serial_println(F("Load System Settings callback not configured"));
                    }
                }));
            }

            //#include "menuitems_quickpage.h"
            
            FLASHMEM void addAllParameterInputMenuItems(Menu *menu, bool page_per_input = false);
            FLASHMEM void addAllParameterInputOverviews(Menu *menu);

            // add all the available parameters to the main menu
            FLASHMEM void addAllParameterMenuItems(Menu *menu) {
                for (auto* param : *this->available_parameters) {
                    //MenuItemList *ctrls = this->makeMenuItemsForParameter(param);
                    //menu->add(ctrls);
                    menu->add(this->makeMenuItemsForParameter(param));
                }
            }

            FLASHMEM SubMenuItem *addParameterSubMenuItems(Menu *menu, const char *submenu_label, ParameterList *parameters, int16_t default_fg_colour = C_WHITE) {
                // first add all the modulatable items into a sub menu
                SubMenuItem *sub = getModulatableParameterSubMenuItems(menu, submenu_label, parameters);
                if (sub!=nullptr && sub->items->size()>0) {
                    menu->add(sub);
                    sub->set_default_colours(default_fg_colour);
                }

                // then add all the non-modulatable ones as separate rows
                for (auto* param : *parameters) {
                    if (!param->is_modulatable()) {
                        Debug_printf("addParameterSubMenuItems() adding non-modulatable item '%s'\n", param->label);
                        MenuItem *item = this->makeMenuItemForParameter(param);
                        item->set_default_colours(default_fg_colour);
                        menu->add(new SeparatorMenuItem(item->label, default_fg_colour));
                        menu->add(item);
                    }
                }

                return sub; // we actually add them in this function above, so we can do other stuff
            }

            // add only the modulatable items to a sub-menu
            FLASHMEM SubMenuItem *getModulatableParameterSubMenuItems(Menu *menu, const char *submenu_label, ParameterList *parameters) {
                char label[MAX_LABEL_LENGTH];
                snprintf(label, MAX_LABEL_LENGTH, "Parameters for %s", submenu_label);
                //LinkedList<DataParameter*> *parameters = behaviour_craftsynth->get_parameters();
                SubMenuItem *submenu = new SubMenuItem(label);
                for (auto* param : *parameters) {
                    if (param->is_modulatable()) {
                        Debug_printf("getModulatableParameterSubMenuItems(menu, '%s') processing parameter\n", label);
                        submenu->add(new SeparatorMenuItem(param->label));
                        submenu->add(this->makeMenuItemsForParameter(param));
                    }
                }
                return submenu;
            }

            // create a menuitem for the passed-in parameter; returns nullptr if passed-in parameter is named "None"
            FLASHMEM MenuItem *makeMenuItemForParameter(FloatParameter *p, const char *label_prefix = "") {
                if (strcmp(p->label,"None")==0) return nullptr;
                MenuItem *ctrl = p->makeControl();
                return ctrl;
            }
            FLASHMEM MenuItemList *makeMenuItemsForParameter(FloatParameter *p, const char *label_prefix = "") {
                if (strcmp(p->label,"None")==0) 
                    return nullptr;
                //Debug_println(F("makeMenuItemsForParameter calling makeControls!..")); Serial_flush();
                //Serial.printf("makeMenuItemsForParameter has parameter @%p, doing makeControls\n", p); Serial.flush();
                MenuItemList *ctrls = p->makeControls();
                //Serial.println("returning controls..");
                return ctrls;
            }

            /*FLASHMEM void *addAllVoltageSourceMenuItems(Menu *menu) {
                Serial.printf(F("------------\nParameterManager#addAllVoltageSourceMenuItems() has %i VoltageSources to add items for?\n"), this->voltage_sources->size());
                const unsigned int size = this->voltage_sources->size();
                for (unsigned int i = 0 ; i < size ; i++) {
                    Serial.printf(F("\tParameterManager#addAllVoltageSourceMenuItems() for voltage_source %i/%i\n"), i+1, size); Serial_flush();

                    VoltageSourceBase *voltage_source = this->voltage_sources->get(i);
                    if (voltage_source!=nullptr) {
                        menu->add(voltage_source->makeCalibrationControls(i));
                        Serial.println(F("\t\tmakeCalibrationControls done!")); Serial_flush();
                    }

                    Serial.printf(F("\tfinished with voltage_source %i\n"), i);
                }
                Serial.printf(F("ParameterManager#addAllVoltageSourceMenuItems() done!\n------------\n")); Serial_flush();
            }*/

            //#if defined(ENABLE_SD) && !defined(DISABLE_CALIBRATION_STORAGE)
                //FLASHMEM causes a section type conflict with 'void setup_cv_input()'
                void addAllVoltageSourceCalibrationMenuItems(Menu *menu, bool make_own_page = false) {
                    if (!make_own_page) {
                        SubMenuItem *submenuitem = new SubMenuItem("Voltage Source Calibration");
                        //submenuitem->debug = true;

                        unsigned int idx = 0;
                        for (auto* voltage_source : *this->voltage_sources) {
                            submenuitem->add(voltage_source->makeCalibrationControls(idx));
                            ++idx;
                        }

                        menu->add(submenuitem);
                    } else {
                        if(this->voltage_sources->size()>0){
                            menu->add_page("Input Calibration", C_WHITE, true, "Calibration");
                            unsigned int idx = 0;
                            for (auto* voltage_source : *this->voltage_sources) {
                                menu->add(voltage_source->makeCalibrationControls(idx));
                                #if defined(ENABLE_CV_INPUT) && !defined(DISABLE_CV_INPUT_CAL_WIZARD)
                                    ADSVoltageSourceBase *ads = voltage_source->as_ads_source();
                                    if (ads != nullptr) {
                                        char label[32];
                                        snprintf(label, sizeof(label), "Source %u Calibrator", idx);
                                        auto *state = new CVInputCalibWizardState(ads);
                                        menu->add(makeCVInputCalibrationSubMenu(state, label));
                                    }
                                #endif
                                ++idx;
                            }

                            // add a control that outputs the input calibration data to the serial port
                            menu->add(new LambdaActionItem("Serial-dump Calibration Data", [=]() -> void {
                                Serial_println("Outputting calibration data...");
                                unsigned int i = 0;
                                for (auto* vs : *this->voltage_sources) {
                                    if (vs->needs_calibration()) {
                                        Serial_printf("Voltage Source %i: %i\n", i, vs->global_slot);
                                        vs->output_calibration_data();
                                    }
                                    ++i;
                                }
                            }));
                            this->addSystemSettingsActionItems(menu);
                        }
                    }
                }

                #ifdef ENABLE_CV_OUTPUT
                    void addAllCVOutputCalibrationMenuItems(Menu *menu) {
                        bool page_created = false;
                        Serial_printf("------------\nParameterManager#addAllCVOutputCalibrationMenuItems()\n");
                        unsigned int idx = 0;
                        for (auto* parameter : *this->available_parameters) {
                            Serial_printf("\tParameterManager#addAllCVOutputCalibrationMenuItems() for parameter '%s'\n", parameter->label); Serial_flush();
                            
                            MenuItemList *calibration_controls = parameter->makeCalibrationControls();
                            if (calibration_controls!=nullptr) {
                                Serial_println("Got some controls..."); Serial_flush();
                                if (!page_created) {
                                    menu->add_page("Output Calibration", C_WHITE, true, "Calibration");
                                    page_created = true;                                    
                                }
                                menu->add(new SeparatorMenuItem(parameter->label));
                                Serial_println("Adding calibration controls..."); Serial_flush();
                                menu->add(calibration_controls);
                                Serial_println("Added calibration controls!"); Serial_flush();
                            } else {
                                Serial_printf("Nothing to add for parameter %i\n", idx);
                            }

                            Serial_println("\t\taddAllCVOutputCalibrationMenuItems done!"); Serial_flush();
                            Serial_printf("\tfinished with parameter %i\n", idx);

                            Serial_printf("free ram is %u\n", freeRam());
                            #ifdef ARDUINO_TEENSY41
                                Serial_printf("free ext ram is %u\n", freeExtRam());
                            #endif
                            ++idx;
                        }
                        
                        // add a control that outputs the calibration data to the serial port
                        menu->add(new LambdaActionItem("Output Calibration Data", [=]() -> void {
                            Serial_println("Outputting input calibration data...");
                            unsigned int i = 0;
                            for (auto* p : *this->available_parameters) {
                                if (p==nullptr) {
                                    Serial_printf("WARNING: parameter %i is null!\n", i);
                                    ++i;
                                    continue;
                                }
                                if (p->needs_calibration()) {
                                    Serial_printf("Parameter %i: %s\n", i, p->label); Serial_flush();
                                    p->output_calibration_data();
                                }
                                ++i;
                            }
                            Serial_println("Outputting input calibration data done!");
                        }));
                        if (page_created) {
                            this->addSystemSettingsActionItems(menu);
                        }
                    }
                #endif

                #ifdef ENABLE_CV_OUTPUT
                    // Add an oscillator tuning page to the menu.
                    // Collects all CVOutputParameter instances from available_parameters
                    // (identified by makeCalibrationControls() returning non-null) and
                    // presents a single shared tuning page with a channel selector.
                    void addOscillatorTuningMenuItems(Menu *menu);  // defined after class
                #endif

                #if defined(ENABLE_CV_INPUT) && !defined(DISABLE_CV_INPUT_CAL_WIZARD)
                    // Add a CV input calibration wizard page for each ADSVoltageSource.
                    void addAllCVInputCalibrationMenuItems(Menu *menu) {
                        // Items are appended to the current page ("Input Calibration" created by
                        // addAllVoltageSourceCalibrationMenuItems) rather than a separate page.
                        bool any_added = false;
                        unsigned int idx = 0;
                        for (auto* vs : *this->voltage_sources) {
                            // Use virtual helper instead of dynamic_cast (RTTI may be disabled)
                            ADSVoltageSourceBase *ads = vs->as_ads_source();
                            if (ads != nullptr) {
                                if (!any_added) {
                                    menu->add(new SeparatorMenuItem("CV Input Cal"));
                                    any_added = true;
                                }
                                char label[32];
                                snprintf(label, sizeof(label), "Input %u Cal", idx);
                                auto *state = new CVInputCalibWizardState(ads);
                                menu->add(makeCVInputCalibrationSubMenu(state, label));
                            }
                            ++idx;
                        }
                    }
                #endif  // ENABLE_CV_INPUT && !DISABLE_CV_INPUT_CAL_WIZARD
        #endif

        FASTRUN int find_slot_for_voltage(VoltageSourceBase *source) {
            int idx = 0;
            for (auto* vs : *voltage_sources) {
                if (vs == source)
                    return idx;
                ++idx;
            }
            return -1;
        }

        // // believe this is only currently used by Microlidian
        // bool load_parse_line_parameter(String line) {
        //     if (line.startsWith("parameter~")) {
        //         String key = line.substring(0, line.indexOf('='));
        //         String value = line.substring(line.indexOf('=') + 1);

        //         String stripped_key = key;
        //         stripped_key.substring(strlen("parameter~"));
        //         String parameter_name = stripped_key.substring(0, stripped_key.indexOf('~'));

        //         FloatParameter *parameter = this->getParameterForName(parameter_name.c_str());
        //         if (parameter==nullptr) {
        //             if (/*debug &&*/ Serial) Serial.printf("ParameterManager#load_parse_line_parameter(%s)\tWARNING: no parameter found with name '%s'!\n", line.c_str(), parameter_name.c_str());
        //             return false;
        //         }
                
        //         if (debug && Serial) Serial.printf("ParameterManager#load_parse_line_parameter(%s)\tline starts with prefix, passing to load_parse_line_parameter_input..\n", line.c_str());
        //         return parameter->load_parse_key_value(key, value);
        //     }
        //     return false;
        // }

        // bool load_parse_line_parameter_input(const String key, const String value) {
        //     String k = key;  // clone the key so we don't modify the original when we remove the prefix
        //     k.replace(ParameterInput::prefix, "");   // remove prefix

        //     int separator_index = k.indexOf('~');
        //     if (separator_index==-1) {
        //         //if (debug && Serial) 
        //         if (debug && Serial) Serial.printf("ParameterManager#load_parse_line_parameter_input(%s, %s)\tno '~' found, skipping\n", key.c_str(), value.c_str());
        //         return false;   // no '~' found
        //     }

        //     String input_name = k.substring(0, separator_index); // get the input name part
        //     String element_name = k.substring(separator_index + 1); // get the sub-element part

        //     if (available_inputs_hash->containsKey(input_name)) {
        //         BaseParameterInput *input = *available_inputs_hash->get(input_name);
        //         if (debug && Serial) {
        //             Serial.printf(
        //                 "ParameterManager#load_parse_line_parameter_input(%s, %s)"
        //                 "\tfound ParameterInput named '%s' in hashmap, passing to load_key_segment_value(%s, %s)..\n", 
        //                 key.c_str(), value.c_str(), input_name.c_str(), element_name.c_str(), value.c_str()
        //             );
        //             Serial.flush();
        //         }
        //         //return input->load_parse_key_value(key, value);
        //         return input->load_key_segment(element_name, value);
        //     } else {
        //         if (debug && Serial) Serial.printf("ParameterManager#load_parse_line_parameter_input(%s, %s)\tWARNING: found no ParameterInput '%s' in hashmap!\n", key.c_str(), value.c_str(), input_name.c_str());
        //     }
        //     return false;               
        // }

        // bool load_parse_line(String line) {

        //     int separator_index = line.indexOf('=');
        //     if (separator_index==-1) {
        //         if (debug && Serial) Serial.printf("ParameterManager#load_parse_line(%s)\tno '=' found, skipping\n", line.c_str());
        //         return false;   // no '=' found
        //     }

        //     String key = line.substring(0, separator_index);
        //     String value = line.substring(separator_index + 1);

        //     return this->load_parse_key_value(key, value);
        //  }

        // bool load_parse_key_value(String key, String value) {
        //     // first, do all the ParameterInputs (save their input/output type, ie bipolar/unipolar, etc)
        //     if (key.startsWith(ParameterInput::prefix)) {
        //         if (debug && Serial) {
        //             Serial.printf(
        //                 "ParameterManager#load_parse_key_value(%s, %s)\tabout to call load_parse_line_parameter_input(%s,%s)..\n", 
        //                 key.c_str(), 
        //                 value.c_str(),
        //                 key.c_str(),
        //                 value.c_str()
        //             );
        //             Serial.flush();
        //         }

        //         if (this->load_parse_line_parameter_input(key, value))
        //             return true;
        //     }

        //     return false;
        // }

        /*
        // attempt optimised search + update for passed in key+value, on all parameters or on passed-in list_to_search
        // this is now redundant now that hashmaps are used
        bool fast_load_parse_key_value(String key, String value, LinkedList<FloatParameter*> *list_to_search = nullptr) {
            static LinkedList<FloatParameter*> *last_searched = nullptr;
            static uint_fast8_t last_found_at = 0;

            // first, do all the ParameterInputs (save their input/output type, ie bipolar/unipolar, etc)
            // TODO: should probably move this into its own function that can be used to process parameter_inputs separately from parameters
            //       will probably bring about some gains in wasted searching
            if (key.startsWith(ParameterInput::prefix)) {
                if (debug && Serial) Serial.printf("ParameterManager#fast_load_parse_key_value(%s, %s)\tsearching ParameterInputs for match..\n", key.c_str(), value.c_str());

                const uint_fast8_t available_inputs_count = available_inputs->size();
                // todo: replace this loop with a hashmap based on available_inputs, for speed
                for (auto* input : *available_inputs) {
                    if (input->load_parse_key_value(key, value)) {
                        if (debug && Serial) Serial.printf("ParameterManager#fast_load_parse_key_value(%s, %s)\tfound a match in parameter_input: %s!\n", key.c_str(), value.c_str(), input->name);
                        return true;
                    }
                }
                // we probably want to return early here, since 'parameter_input_' hasn't been handled by any existing parameter_input, 
                // and so its probably a waste of time searching through all the parameters asking for it?
                return false;
            }

            // use list of all parameters if no other list passed
            if (list_to_search==nullptr) 
                list_to_search = this->available_parameters;
            
            // if the list we've been given is different to the last list we searched, reset the search start position
            if (last_searched != list_to_search)
                last_found_at = 0;
            last_searched = list_to_search;

            // if we previously found an item at an index, search past the "end" of the list 
            const uint_fast16_t actual_size = list_to_search->size();    // just the size of the list
            const uint_fast16_t search_up_to = last_found_at + actual_size;

            // start seach at the last found index, move through past the end of the list and wrap around again to the start
            // this should ensure we find things quickly if the save file is in roughly the same order as the parameter list
            // todo: use a hashmap for even faster searching
            for (uint_fast16_t i = last_found_at ; i < search_up_to ; i++) {
                uint_fast16_t actual_index = i;  
                if (actual_index>=actual_size)
                    actual_index -= actual_size;    // wrap around to the start of list to ensure we search all entries

                FloatParameter *parameter = list_to_search->get(actual_index);
                if (parameter!=nullptr && parameter->load_parse_key_value(key, value)) {
                    if (Serial && debug) Serial.printf("ParameterManager#fast_load_parse_key_value(%s, %s)\tfound a match in parameter: %s!\n", key.c_str(), value.c_str(), parameter->label);
                    last_found_at = actual_index;
                    return true;
                }
            }
            //Serial.printf("WARNING: didn't find anything to process '%s' => '%s'\n", key.c_str(), value.c_str());
            return false;
        }
        */

        // add all the lines from all parameters (or passed-in list_to_save) to the passed-in lines array
        // don't think this is used? AHH is used by Microlidian!
        // LinkedList<String> *add_all_save_lines(LinkedList<String> *lines, LinkedList<FloatParameter*> *list_to_save = nullptr) {
        //     // use list of all parameters if no other list passed
        //     if (list_to_save==nullptr) 
        //         list_to_save = this->available_parameters;

        //     if (list_to_save==nullptr) {
        //         Serial.println("WARNING: add_all_save_lines() called with null list_to_save, and available_parameters is also null!"); Serial_flush();
        //         return lines;
        //     }

        //     // do the available_parameter_inputs first // TODO: maybe we don't want to always save the ParameterInput settings here, if for example we're saving a passed-in list of Parameters?
        //     const uint_fast16_t size = available_inputs->size();
        //     for (uint_fast16_t i = 0 ; i < size ; i++) {
        //         //Serial.printf("save_pattern_add_lines() on input %i/%i, \tfreeram is %u\n", i+1, size, freeRam());
        //         available_inputs->get(i)->save_pattern_add_lines(lines);
        //     }

        //     // // then to the parameters    
        //     // TODO: work out why this crashes if we do almost anything in the loop except printf(".") 
        //     const uint_fast16_t actual_size = list_to_save->size();
        //     Serial.printf("add_all_save_lines() has %i parameters to add lines from list_to_save@%p..\n", actual_size, list_to_save); Serial_flush();
        //     for (uint_fast16_t i = 0 ; i < actual_size ; i++) {
        //         //if (Serial) Serial.printf("@%p\n", list_to_save->get(i)); Serial_flush();
        //         list_to_save->get(i)->save_pattern_add_lines(lines);
        //     }

        //     return lines;
        // }

        // LinkedList<String> *save_pattern_parameter_inputs_add_lines(LinkedList<String> *lines) {
        //     // do the available_parameter_inputs first
        //     const uint_fast8_t size = available_inputs->size();
        //     for (uint_fast8_t i = 0 ; i < size ; i++) {
        //         //Serial.printf("save_pattern_add_lines() on input %i/%i, \tfreeram is %u\n", i+1, size, freeRam());
        //         available_inputs->get(i)->save_pattern_add_lines(lines);
        //     }

        //     return lines;
        // }

        #ifdef ENABLE_STORAGE
            void setup_saveable_settings() override {
                // Serial.printf("    >>> ParameterManager::setup_saveable_settings() START, %u inputs, FREE RAM = %u\n", (unsigned)available_inputs->size(), (unsigned)freeRam());
                // add all parameter inputs to the saveable settings, 
                // so that they get saved and loaded.

                uint_fast8_t input_idx = 0;
                for (auto* input : *available_inputs) {
                    if (input->is_saveable_host_owned_elsewhere()) continue;
                    // if (Serial) Serial.printf("      register_child(input[%u]) before: %u\n", (unsigned)input_idx, (unsigned)freeRam());
                    this->register_child(input);
                    // if (Serial) Serial.printf("      register_child(input[%u]) after: %u\n", (unsigned)input_idx, (unsigned)freeRam());
                    input_idx++;
                }

                #ifdef ENABLE_CV_INPUT
                    // Serial.printf("    >>> ParameterManager: registering %u voltage sources...\n", (unsigned)voltage_sources->size());
                    // add calibratable voltage sources to the tree
                    uint_fast8_t vs_idx = 0;
                    for (auto* vs : *voltage_sources) {
                        // if (Serial) Serial.printf("      register_child(voltage_source[%u]) before: %u\n", (unsigned)vs_idx, (unsigned)freeRam());
                        ISaveableSettingHost* host = vs->as_saveable_host();
                        if (host) this->register_child(host);
                        // if (Serial) Serial.printf("      register_child(voltage_source[%u]) after: %u\n", (unsigned)vs_idx, (unsigned)freeRam());
                        vs_idx++;
                    }
                #endif
                // Serial.printf("    <<< ParameterManager::setup_saveable_settings() DONE, FREE RAM = %u\n", (unsigned)freeRam());

                // do we also want to save parameters here?
                // probably not all of them, as the objects that host them probably want to 
                // know about them more. 
                // @@TODO: maybe we do want to maintain a list of 'homeless' parameters that we can load/save here, tho?
            }
        #endif

        //virtual bool load_voltage_calibration();
        //virtual bool save_voltage_calibration();

        /* functions for handling updates of cv data */

        volatile unsigned long time_of_last_param_update = 0;

        FASTRUN bool ready_for_next_update(unsigned int time_between_cv_input_updates = TIME_BETWEEN_CV_INPUT_UPDATES) {
            // return true;
            return millis() - time_of_last_param_update > time_between_cv_input_updates;
        }

        // update inputs WITHOUT also updating mixers
        FASTRUN void throttled_update_cv_inputs(int time_between_cv_input_updates = TIME_BETWEEN_CV_INPUT_UPDATES) {
            #ifdef USE_ATOMIC
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
            #endif
            {
                if (ready_for_next_update(time_between_cv_input_updates)) {
                    this->update_voltage_sources();
                    this->update_inputs();
                    time_of_last_param_update = millis();
                }
            }
        }

        FASTRUN void process_pending() {
            for (auto* param : *available_parameters) {
                param->process_pending();
            }
        }

        // handle slicing stages of update and throttling updates - also update mixers
        FASTRUN void throttled_update_cv_input__all(
            int time_between_cv_input_updates = TIME_BETWEEN_CV_INPUT_UPDATES, 
            bool slice_stages = false, 
            bool slice_mixers = false
    ) {
            {
                if (ready_for_next_update(time_between_cv_input_updates)) {
                    if (slice_stages) {
                        static int_fast8_t current_mode = 0;
                        if (debug) { Serial_println(F("about to do parameter_manager->update_voltage_sources()..")); Serial_flush(); }
                        switch (current_mode) {
                            case 0:
                                this->update_voltage_sources();
                                current_mode++;
                                break;
                            case 1:
                                //if(debug) Serial.println("just did parameter_manager->update_voltage_sources().."); Serial_flush();
                                //if(debug) Serial.println("about to do parameter_manager->update_inputs().."); Serial_flush();
                                this->update_inputs();
                                if (debug) { Serial_println(F("just did parameter_manager->update_inputs()..")); Serial_flush(); }
                                //if(debug) Serial.println("about to do parameter_manager->update_mixers().."); Serial_flush();
                                current_mode++;
                                break;
                            case 2:
                                if (slice_mixers)
                                    this->update_mixers_sliced();
                                else
                                    this->update_mixers();
                                if (debug) { Serial_println(F("just did parameter_manager->update_mixers()..")); Serial_flush(); }
                                current_mode = 0;

                                this->process_pending();
                                break;
                        }
                    } else {
                        if(debug) { Serial_println(F("about to do parameter_manager->update_voltage_sources()..")); Serial_flush(); }
                        this->update_voltage_sources();
                        //if(debug) Serial.println("just did parameter_manager->update_voltage_sources().."); Serial_flush();
                        //if(debug) Serial.println("about to do parameter_manager->update_inputs().."); Serial_flush();
                        this->update_inputs();
                        if(debug) { Serial_println(F("just did parameter_manager->update_inputs()..")); Serial_flush(); }
                        //if(debug) Serial.println("about to do parameter_manager->update_mixers().."); Serial_flush();
                        #ifdef USE_ATOMIC
                        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
                        #endif
                        {
                        if(debug) { Serial_println("about to do parameter_manager->update_mixers().."); Serial_flush(); }

                        if (slice_mixers)
                            this->update_mixers_sliced();
                        else
                            this->update_mixers();
                        }

                        this->process_pending();
                    }
                    time_of_last_param_update = millis();
                }
            }
        }

        enum VISUALISE_PARAM_MODE {
            NONE = 0,
            GRAPH_PARAMETER = 1,
            GRAPH_INPUT = 2,
            VALUE_PARAMETER = 4,    // too many to be useful, avoid
            VALUE_INPUT = 8,
        };
        // todo: allow to enable only parameters or only inputs
        FASTRUN void output_parameter_representation(int columns = 100, int8_t mode = GRAPH_PARAMETER | VALUE_INPUT) {
        // FASTRUN void output_parameter_representation(int columns = 100, int8_t mode = VALUE_PARAMETER | VALUE_INPUT) {
            // don't bother if serial isn't connected
            if (!FOUNDLING_SERIAL_CONNECTED)
                return;

            static float *last_input_values = new float[this->available_inputs->size()];

            char line[columns+1];
            memset(line, ' ', columns);
            line[0] = '|';
            line[columns-1] = '|';
            line[columns] = '\0';

            if (mode & GRAPH_PARAMETER) {
                unsigned int i = 0;
                for (auto* p : *this->available_parameters) {
                    if (strcmp(p->label,"None")==0) { ++i; continue; }
                    float v = p->getLastOutputNormalValue();
                    // Normalize to [0,1] using the parameter's actual range so that
                    // parameters with a negative minimum (e.g. [-1,1]) display correctly.
                    float range = p->maximumNormalValue - p->minimumNormalValue;
                    float normalized = (range > 0.0f) ? (v - p->minimumNormalValue) / range : 0.5f;
                    int pos = constrain((int)((float)columns * normalized), 0, columns-1);
                    line[pos] = '0' +  (i % '9');
                    ++i;
                }
            }
            if (mode & GRAPH_INPUT) {
                // TODO: re-enable this
                unsigned int i = 0;
                for (auto* p : *this->available_inputs) {
                    float v = p->get_normal_value_unipolar();
                    int pos = constrain((float)(columns * v), 0, columns-1);
                    line[pos] = 'A' + i;
                    ++i;
                }
            }

            Serial_printf(line);
            
            // output a key to the parameters and inputs
            if (mode & VALUE_PARAMETER) {
                unsigned int i = 0;
                for (auto* p : *this->available_parameters) {
                    if (strcmp(p->label,"None")==0) { ++i; continue; }
                    Serial_printf("%c=%s=%1.3f=%s\t", '0'+i, p->label, p->getLastOutputNormalValue(), p->getFormattedLastOutputValue());
                    ++i;
                }
            }
            if (mode & VALUE_INPUT) {
                unsigned int i = 0;
                for (auto* p : *this->available_inputs) {
                    float v = p->get_normal_value_unipolar();
                    
                    Serial_printf("\t%c=%s=%1.3f %c", 'A'+i, p->name, v,
                        v<last_input_values[i] ? 'v' : v>last_input_values[i] ? '^' : ' ');
                    last_input_values[i] = v;
                    ++i;
                }
            }
            Serial_println();
        }


        ICalibratable *parameter_to_calibrate = nullptr;
        // tell ParameterManager to calibrate this output the next chance it gets
        void queue_calibration(ICalibratable *parameter_to_calibrate) {
            this->parameter_to_calibrate = parameter_to_calibrate;
        };
        bool pending_calibration() {
            return this->parameter_to_calibrate!=nullptr;
        }
        void process_calibration();

        // todo: this is currently only used by the CVOutputParameter; so perhaps we should come up with a way to make this more specific to that class?
        // called at end of setup() to load all calibrations
        // todo: this should probably also be where the VoltageSource calibrations are loaded too
        void load_all_calibrations() {
            for (auto* param : *available_parameters) {
                param->load_calibration();
            }
        }

        #ifdef ENABLE_PARAMETERS_MIDI_LEARN
            FloatParameter *awaiting_midi_learn = nullptr;
            uint8_t awaiting_midi_learn_slot = 0;
            uint32_t midi_learn_revision = 0;
            void (*on_midi_learn_start)() = nullptr;

            bool is_midi_learn_active() const {
                return awaiting_midi_learn != nullptr &&
                    awaiting_midi_learn->is_valid_slot(awaiting_midi_learn_slot);
            }
            uint32_t get_midi_learn_revision() const {
                return midi_learn_revision;
            }
            bool start_midi_learn(FloatParameter *parameter, byte slot_number) {
                if (parameter == nullptr || !parameter->is_valid_slot(slot_number))
                    return false;
                if (awaiting_midi_learn == parameter && awaiting_midi_learn_slot == slot_number)
                    return true;
                if (on_midi_learn_start) on_midi_learn_start();
                stop_midi_learn();
                awaiting_midi_learn = parameter;
                awaiting_midi_learn_slot = slot_number;
                parameter->connections[slot_number].midi_learn_active = true;
                ++midi_learn_revision;
                return true;
            }
            void stop_midi_learn() {
                if (awaiting_midi_learn == nullptr)
                    return;
                if (awaiting_midi_learn->is_valid_slot(awaiting_midi_learn_slot))
                    awaiting_midi_learn->connections[awaiting_midi_learn_slot].midi_learn_active = false;
                awaiting_midi_learn = nullptr;
                awaiting_midi_learn_slot = 0;
                ++midi_learn_revision;
            }
            void stop_midi_learn(FloatParameter *parameter, byte slot_number) {
                if (awaiting_midi_learn == parameter && awaiting_midi_learn_slot == slot_number)
                    stop_midi_learn();
            }
            bool propose_midi_learn(BaseParameterInput *input) {
                if (input == nullptr || !is_midi_learn_active())
                    return false;
                awaiting_midi_learn->set_slot_input(awaiting_midi_learn_slot, input);
                stop_midi_learn();
                return true;
            }
        #endif
};

extern ParameterManager *parameter_manager;

// OscillatorTuningControls is included here (after ParameterManager is declared) to avoid
// the circular dependency: OscillatorTuningControls -> CVOutputParameter -> ParameterInputMenuItems
// -> extern ParameterManager* (which must be declared before it can be used).
#ifdef ENABLE_SCREEN
  #ifdef ENABLE_CV_OUTPUT
    #include "mymenu_items/OscillatorTuningControls.h"
    inline void ParameterManager::addOscillatorTuningMenuItems(Menu *menu) {
        GenericList<CVOutputParameterBase *> *outputs = new GenericList<CVOutputParameterBase *>();
        for (auto* p : *this->available_parameters) {
            CVOutputParameterBase *cvp = p->as_cv_output_base();
            if (cvp != nullptr)
                outputs->add(cvp);
        }
        if (outputs->size() > 0) {
            menu->add_page("Osc Tuning", C_WHITE, true, "Calibration");
            auto *state = new CVOutputTuningState(outputs);
            addOscillatorTuningItemsToPage(menu, state);
        } else {
            delete outputs;
        }
    }
  #endif
#endif
