// ============================================================================
//  lcd_display.cpp
// ============================================================================
//  Layout 20x4:
//    Fila 1: MOI:55% T:27C H:62%*     (metricas + status WiFi en col 19)
//    Fila 2: RELE: ON  AI:OFF         (estado actuador + decision edge)
//    Fila 3: FUENTE: edge_ai          (de donde viene la decision)
//    Fila 4: 04/07/2026 14:35:22      (fecha y hora NTP)
//
//  Status indicator (col 19 de la fila 1):
//    * = WiFi conectado
//    . = sin WiFi
// ============================================================================

#include "lcd_display.h"
#include <LiquidCrystal.h>

constexpr uint8_t PIN_LCD_RS = 16;
constexpr uint8_t PIN_LCD_E  = 17;
constexpr uint8_t PIN_LCD_D4 = 18;
constexpr uint8_t PIN_LCD_D5 = 19;
constexpr uint8_t PIN_LCD_D6 = 21;
constexpr uint8_t PIN_LCD_D7 = 22;

namespace {
    LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_E, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);
    char lcdLast[4][21] = { "", "", "", "" };

    void writeLine(int row, const char* txt) {
        if (strncmp(lcdLast[row], txt, 19) == 0) return;
        strncpy(lcdLast[row], txt, 19);
        lcdLast[row][19] = '\0';
        lcd.setCursor(0, row);
        lcd.print(txt);
        for (int i = strlen(txt); i < 19; i++) lcd.print(' ');
    }

    void writeChar(int row, int col, char c) {
        lcd.setCursor(col, row);
        lcd.print(c);
    }
}

void lcdSetup() {
    lcd.begin(20, 4);
    lcd.clear();
    for (int i = 0; i < 4; i++) lcdLast[i][0] = '\0';
}

// Escribe fecha/hora en la fila 4 con cache anti-parpadeo
void lcdWriteDateTime(const char* datetime) {
    if (strncmp(lcdLast[3], datetime, 19) == 0) return;  // sin cambio
    strncpy(lcdLast[3], datetime, 19);
    lcdLast[3][19] = '\0';
    lcd.setCursor(0, 3);
    lcd.print(datetime);
}

void lcdRender(
    float soil, float temp, float hum,
    int   valve, int edge_signal,
    bool  override_on,
    bool  wifi_ok,
    const char* source
) {
    // Fila 1: metricas + status WiFi
    char l1[20];
    snprintf(l1, sizeof(l1), "MOI:%2.0f%% T:%2.0fC H:%2.0f%%",
             soil, temp, hum);
    writeLine(0, l1);
    char status = wifi_ok ? '*' : '.';
    writeChar(0, 19, status);

    // Fila 2: RELE + decision edge AI
    char l2[20];
    snprintf(l2, sizeof(l2), "RELE: %s  AI:%s",
             valve ? "ON " : "OFF",
             edge_signal ? "ON" : "OFF");
    writeLine(1, l2);

    // Fila 3: fuente de la decision
    char l3[20];
    if (override_on) {
        snprintf(l3, sizeof(l3), "FUENTE: override");
    } else {
        snprintf(l3, sizeof(l3), "FUENTE: edge_ai ");
    }
    writeLine(2, l3);

    // Fila 4: la fecha/hora la escribe lcdWriteDateTime() desde app.cpp
}
