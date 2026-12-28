#pragma once
#include "model.h"
#include <memory>
namespace tmeter {
class Hardware {
    struct State;
    std::unique_ptr<State> state;
public:
    Hardware();
    ~Hardware();
    Sample read(const Config& c,ThermalLink* sensors=nullptr);
};
}
