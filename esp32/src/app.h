// ============================================================================
//  app.h -- Logica principal del edge device
// ============================================================================
//  Toda la inteligencia del firmware vive aca. El sketch.ino solo
//  expone setup() y loop() que delegan a app_setup() y app_loop().
// ============================================================================

#ifndef APP_H
#define APP_H

#include <Arduino.h>

void app_setup();
void app_loop();

#endif // APP_H
