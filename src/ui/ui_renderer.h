#pragma once

#include "core/app_controller.h"
#include "ui/canvas_1bit.h"

namespace UiRenderer {

// Renders the current state of AppController onto a 250x122 1-bit e-Paper canvas.
void render(const AppController& app, Canvas1Bit& canvas);

} // namespace UiRenderer
