// ============================================================================
//  sketch.ino -- Wrapper minimo para Arduino
// ============================================================================
//  Toda la logica de la aplicacion vive en app.h / app.cpp.
//  Arduino requiere un .ino en la raiz del sketch con setup() y loop(),
//  asi que este archivo solo los delega.
// ============================================================================

#include "app.h"

void setup() {
    app_setup();
}

void loop() {
    app_loop();
}
