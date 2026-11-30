#include "TunerMode.h"

namespace {
bool enabled = false;
}

bool TunerMode::active() { return enabled; }
void TunerMode::setActive(bool value) { enabled = value; }
