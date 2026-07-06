// ============================================================================
//  lcd_display.h -- Pantalla LCD 20x4 (solo para simulacion Wokwi)
// ============================================================================
//  SOLO PARA DEBUG/SIMULACION. No se incluye en el BOM del producto real.
//
//  Layout 20x4:
//    Fila 1: MOI:55% T:27C H:62%*     (metricas + status WiFi en col 19)
//    Fila 2: RELE: ON  AI:OFF          (estado actuador + decision edge)
//    Fila 3: FUENTE: edge_ai           (de donde viene la decision)
//    Fila 4: 04/07/2026 14:35:22       (fecha y hora NTP)
//
//  Indicador esquina superior derecha (col 19):
//    * = WiFi conectado
//    . = sin WiFi
// ============================================================================

#ifndef LCD_DISPLAY_H
#define LCD_DISPLAY_H

#include <Arduino.h>

void lcdSetup();
void lcdRender(
    float soil, float temp, float hum,
    int   valve,           // 0 = OFF, 1 = ON
    int   edge_signal,     // prediccion del modelo (0 o 1)
    bool  override_on,     // override activo?
    bool  wifi_ok,         // WiFi conectado?
    const char* source     // "edge_ai" / "override" / "schedule"
);
void lcdWriteDateTime(const char* datetime);  // fila 4: "04/07/2026 14:35:22"

#endif // LCD_DISPLAY_H
