#include <Arduino.h>
#include "App.h"
static petey::App app;
// LVGL renders and the page builders format multi-line status text on this
// task. The Arduino default of 8 KiB leaves very little margin under both.
SET_LOOP_TASK_STACK_SIZE(16384);
void setup() { app.begin(); }
void loop() { app.tick(); }
