#pragma once

#include <GenericList.h>

// Forward declaration — avoids pulling in the full Parameter.h header.
class FloatParameter;

// GenericList of FloatParameter pointers, plus lookup by name.
class ParameterList : public GenericList<FloatParameter*> {
public:
    FloatParameter* getByName(const char *name) const;
};
