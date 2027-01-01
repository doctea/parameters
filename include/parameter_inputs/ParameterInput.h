#pragma once

#include "compatibility.h"

#include "ParameterTypes.h"

#include <Arduino.h>     // String (not <String>: on Windows that finds the standard <string>)

#include "ads.h"
#include "debug.h"

#ifdef ENABLE_SCREEN
  #include "menu.h"
  #include "submenuitem_bar.h"
  class ParameterInputDisplay;  // so that we can re-use the parameterinputdisplay for combined overview...
#endif

#ifdef ENABLE_STORAGE
    #include "saveload_settings.h"
#endif

#define MAX_INPUT_NAME 16

class ParameterInputCallbackReceiver {
  public:
  virtual void receive_value_update(float value) = 0;
};

class BaseParameterInput 
  #ifdef ENABLE_STORAGE
    : virtual public SHDynamic<0, 5>  // no children; settings for input config
  #endif
  {
  public:

    bool debug = false;
    FLASHMEM void setDebug(bool state) {
      this->debug = state;
    }
    FLASHMEM void toggleDebug() {
      this->debug =! this->debug;
    }

    #ifdef ENABLE_SCREEN
      ParameterInputDisplay *parameter_input_display = nullptr;  // so that we can re-use the parameterinputdisplay for combined overview...
      // the page holding this input's controls (shared by its group), for "Go to" jumps (menu_jump.h)
      page_t *menu_page = nullptr;
    #endif

    const char *group_name = "General";
    char name[MAX_INPUT_NAME+1] = "Unnamed";
    char group_and_name[MAX_INPUT_NAME*2+2] = "General:Unnamed";

    bool inverted = false;

    VALUE_TYPE input_type = BIPOLAR;

    uint16_t colour = 0xFFFF;
    BaseParameterInput(char *name, const char *group_name = "General") {
      strncpy(this->name, name, MAX_INPUT_NAME);
      this->name[MAX_INPUT_NAME] = '\0';
      this->group_name = group_name;
      #ifdef ENABLE_STORAGE
        this->set_path_segment(get_group_and_name());
      #endif
    }
    virtual ~BaseParameterInput() = default;

    virtual class VirtualMixerParameterInput *as_virtual_mixer() { return nullptr; }

    const char *get_name() {
      return this->name;
    }

    const char *get_group_and_name() {
      snprintf(this->group_and_name, MAX_INPUT_NAME*2+2, "%s:%s", this->group_name, this->name);
      return this->group_and_name;
    }

    // whether to show inverted options for this type - override in subclasses
    virtual bool supports_inverted() {
      return false;
    }

    // whether to show unipolar/bipolar options for this type - override in subclasses
    virtual bool supports_bipolar_input() {
      return true;
    }
    // whether this object type supports pitch readouts, eg 1v/oct CV
    virtual bool supports_pitch() {
      return false;
    }
    // get the midi note corresponding to the current voltage, if supported; returns NOTE_OFF if not
    virtual int8_t get_voltage_pitch() {
        return -1;
    }
    // get the (real or virtual) voltage value for this input, if supported; returns 0.0 if not
    virtual float get_voltage() {
        return 0.0;
    }

    virtual const char* getFormattedValue() {
        return "[none]";
    }

    virtual const char* getInputInfo() {
      return "BaseParameterInput";
    }

    virtual const char *getInputValue() {
      return "?Base?";
    }
    virtual const char *getOutputValue() {
      return "?Base?";
    }

    virtual const char *getExtra() {
      return "baseExtra";
    }
    // whether there is any extra info string to display in ParameterInputView controls
    virtual bool hasExtra() {
      return this->supports_pitch();
    }

    virtual void setInverted(bool invert = true) {
      this->inverted = invert;
      #ifdef ENABLE_PRINTF
        Debug_printf(F("%s: SET INVERTED on an AnalogParameterInput!"), this->name);
      #endif
    }

    virtual void loop() {}

    // get a version of the current value normalized to 0-1 for unipolar inputs, with 0.5 at centre if 
    // bipolar; for bipolar inputs in 'native' mode, this is the bipolar value mapped to 0-1, with 0.5
    // at 0; for bipolar inputs in 'bipolar' mode, this is the bipolar value mapped to 0-1, with 0.5 
    // at 0
    virtual float get_normal_value_unipolar() {
      return 0.0;
    }
    // get a version of the current value normalized to -1 to 1 for bipolar inputs, with 0.0 at centre
    virtual float get_normal_value_bipolar() {
      return 0.0;
    }

    virtual bool matches_label(const char *label) {
      return (strcmp(label, this->name)==0);
    }
    virtual bool matches_group_and_label(const char *group_and_label) {
      return (strcmp(group_and_label, this->get_group_and_name())==0);
    }

    #ifdef ENABLE_STORAGE
      // Return true if this input's saveable host is already registered elsewhere in the tree, so ParameterManager won't register it again.
      virtual bool is_saveable_host_owned_elsewhere() {
        return false;
      }

      virtual void setup_saveable_settings() override {
        ISaveableSettingHost::setup_saveable_settings();

        // @@TODO: probably want to use unpolar/bipolar strings (similar to how we do in Parameter)
        register_setting(
          new VarSetting<VALUE_TYPE>(
            "Input Type",
            "ParameterInput",
            &this->input_type
          ), SL_SCOPE_SCENE | SL_SCOPE_PROJECT
        );
      }
    #endif

    #ifdef PARAMETER_INPUTS_USE_CALLBACKS
      GenericList<ParameterInputCallbackReceiver*> *callback_receivers = nullptr;
      virtual void add_parameter_input_callback_receiver(ParameterInputCallbackReceiver *receiver) {
        if (!this->callback_receivers) this->callback_receivers = new GenericList<ParameterInputCallbackReceiver*>();
        this->callback_receivers->add(receiver);
      }
      float last_value;
      virtual void on_value_read(float currentValue) {
        if (!this->callback_receivers) return;
        // if (currentValue==last_value)
        //   return;
        for (size_t i = 0; i < this->callback_receivers->size(); i++) {
          auto* receiver = this->callback_receivers->get(i);
          receiver->receive_value_update(currentValue);
        }
      }
    #endif

    #ifdef ENABLE_SCREEN
      FLASHMEM
      virtual SubMenuItemBar *makeControls(const char *label_prefix = "");
    #endif

};

class ParameterInput : public BaseParameterInput {
  public:
    ParameterInput(char *name, const char* group_name = "General") 
        : BaseParameterInput(name, group_name) {}

    virtual void read() {};
    virtual void loop() {
      read();
    }
};

