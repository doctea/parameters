
#include "parameter_list.h"
#include "parameters/Parameter.h"

FloatParameter* ParameterList::getByName(const char *name) const {
    for (auto* parameter : *this) {
        if (parameter && strcmp(parameter->label, name) == 0) {
            return parameter;
        }
    }
    return nullptr;
}