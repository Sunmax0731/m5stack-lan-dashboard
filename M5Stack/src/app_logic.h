#pragma once

#include "app_types.h"

namespace AppLogic {

RuntimeState makeInitialState();
ScreenModel buildScreenModel(const RuntimeState& state);

}  // namespace AppLogic
