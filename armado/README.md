Ensamblaje ParqueRiego — Guía Paso a Paso
Fecha: Julio 2026
Estado: Armando — el usuario está ensamblando físicamente
Docs desactualizados: docs/ESP32.md, docs/COMPRA.md (NO actualizarlos todavía por orden del usuario)

Inventario Físico Confirmado
============================
Todos los componentes listados abajo YA ESTÁN LISTOS para conectar. No se requiere soldador ni multímetro.

2.1 MT3608 — Elevador de voltaje ✅ LISTO
- Cables soldados: VIN+ (rojo USB), VIN- (negro USB)
- OUT+ (rojo), OUT- (negro) hacia Jack DC
- Ya ajustado a 12.0V ± 0.1V
- Foto: 02-modulo-elevador-mt3608-con-jack-dc.png

2.2 Sensor de lluvia HW-103 ✅ LISTO
- Placa de lluvia (pistas cobre) + módulo comparador LM393 azul
- 4 pines: VCC, GND, AO, DO
- Trimpot azul: sensibilidad ya ajustada
- Salida DO: HIGH=seco, LOW=mojado
- Foto: 03-sensores-vista-conjunto-hw103-hw080-placa-lluvia.png, 04-modulo-comparador-hw103-lluvia.png

2.3 Sensor de suelo HW-080 ✅ LISTO
- Fork (horquilla) con 3 cables: VCC, GND, AOUT
- Mismo módulo comparador HW-103 (compartido con lluvia)
- Foto: 03-sensores-vista-conjunto-hw103-hw080-placa-lluvia.png

2.4 DHT22 (AM2302) ✅ LISTO
- 3 pines: +, OUT, −
- Pull-up SMD "103" (10kΩ) integrado en PCB trasera
- Fotos: 06-sensor-dht22-am2302.png, 09-dht22-pcb-trasera-pull-up.png, 10-dht22-pcb-frontal-carcasa.png

2.5 Relé 2 canales Songle SRD-05VDC-SL-C ✅ LISTO
- Jumper amarillo: entre JD-VCC y VCC (alimentación bobina desde 5V ESP32)
- Silkscreen inferior: Gnd, In1, In2, VCC
- LED superior = canal 1, LED inferior = canal 2
- Diodo 1N4007 integrado (protección back-EMF)
- Foto: 08-modulo-rele-2-canales.png

2.6 Jack DC verde (macho) ✅ LISTO
- Centro (+) = positivo 12V
- Manga (−) = negativo 12V
- Foto: 02-modulo-elevador-mt3608-con-jack-dc.png

2.7 Protoboard 400 puntos ✅ LISTO
- ESP32-S3-WROOM-1 YA COLOCADO (columnas A3-A24)
- USB-C hacia izquierda, GPIO hacia derecha
- Foto: 05-esp32-s3-wroom-1-en-protoboard.png

2.8 Cables Dupont ✅ LISTOS
- M-M y M-H disponibles
- Foto: 01-vista-general-de-componentes.png

Arquitectura de Potencia
========================
IMPORTANTE: El relé SEPARA galvánicamente los dos circuitos.

CADENA DE ALIMENTACIÓN (NUEVA):
┌─────────────────────────────────────────────────────────────────┐
│  Batería (powerbank o batería USB)                             │
│    │                                                           │
│    ▼                                                           │
│  Cable USB → Hembra microUSB (plaquita)                        │
│    │                                                           │
│    ▼                                                           │
│  Elevador MT3608 (5V → 12V)                                    │
│    │                                                           │
│    ▼                                                           │
│  RELÉ canal 1 (COM ↔ NO cuando activo)                        │
│    │                                                           │
│    ▼                                                           │
│  Macho DC 12V → Bomba / Electroválvula 12V                     │
└─────────────────────────────────────────────────────────────────┘

CIRCUITO DE CONTROL (5V del ESP32 — USB #1)
 ┌─────────────────────────────────┐
 │ ESP32 (USB #1 5V)              │
 │   ├── 5V ──→ VCC relé          │
 │   ├── GND ──→ GND relé         │
 │   └── GPIO 8 ──→ IN1 relé     │
 └─────────────────────────────────┘
         │ señal LOW/HIGH
         ▼ (bobina)
 ┌─────────────────────────────────┐
 │ RELÉ (aislamiento galvánico)  │
 │   - Bobina y contactos         │
 │     están SEPARADOS            │
 └─────────────────────────────────┘
         │ cuando cierra
         ▼
 CIRCUITO DE POTENCIA (12V)
 ┌─────────────────────────────────┐
 │ MT3608 (elevador)               │
 │   ├── OUT+ ──→ COM relé        │
 │   └── OUT- ──→ cable negativo  │
 │                                 │
 │ NO relé ──→ cable positivo 12V │
 │                                 │
 │ → Bomba o Válvula 12V          │
 └─────────────────────────────────┘

NOTA: La hembra microUSB con plaquita facilita la conexión sin soldar
directamente al MT3608. Solo conecta los cables de la plaquita a VIN+/VIN-
del elevador.

NO se requiere tierra común entre ESP32 y MT3608. El relé aisla los circuitos.

GPIO Asignaciones
=================
GPIO 4  → HW-080 AOUT (humedad suelo, ADC)
GPIO 5  → DHT22 DATA (one-wire)
GPIO 6  → HW-103 DO (lluvia digital)
GPIO 8  → Relé IN1 (active-LOW: LOW=activa)
3.3V    → Sensores VCC
5V      → Relé VCC
GND     → GND común (solo lado control)

Conexión Paso a Paso
=====================

FASE 1 — Rieles de alimentación del protoboard
----------------------------------------------
1. Cable ROJO: 3V3 del ESP32 → riel + del protoboard
2. Cable NEGRO: GND del ESP32 → riel - del protoboard

FASE 2 — Sensores (3 cables cada uno)
-------------------------------------
DHT22:
  + → riel +
  OUT → GPIO 5
  - → riel -

HW-080 (fork):
  VCC (rojo) → riel +
  GND (negro) → riel -
  AOUT (amarillo) → GPIO 4

HW-103 (módulo comparador):
  VCC → riel +
  GND → riel -
  DO → GPIO 6
  (AO no se usa)

FASE 3 — Relé canal 1 (control)
---------------------------------
  VCC relé → 5V del ESP32
  GND relé → riel GND
  IN1 relé → GPIO 8

FASE 4 — Cadena de potencia 12V (NUEVO)
----------------------------------------
  1. Batería/Powerbank → cable USB microUSB → hembra microUSB
  2. Plaquita hembra microUSB → cables → MT3608 VIN+/VIN-
  3. MT3608 OUT+ → COM relé (canal 1)
  4. MT3608 OUT- → cable negativo (directo a bomba)
  5. NO relé → cable positivo 12V (a bomba)
  6. Cables 12V → Macho DC → Bomba/Electroválvula

FASE 5 — Conexión final
------------------------
1. USB #1 → ESP32 (5V control)
2. Batería → Hembra microUSB → MT3608 → Relé → Macho DC → Bomba

Funcionamiento del Relé
======================
- IN1 = LOW (0V) → relé activa → cierra COM-NO → 12V fluye al Jack DC
- IN1 = HIGH (3.3V) → relé desactiva → COM-NO abierto → sin 12V en Jack DC
- Firmware: envía LOW para regar, HIGH para parar

Prueba sin firmware
==================
1. Conectar USB #1 y USB #2
2. Conectar multímetro (o actuar) al Jack DC
3. Puentear GND → GPIO 8 brevemente
4. Escuchar click del relé
5. Medir 12V en Jack DC (centro vs manga)

BOM Real
========
#  Componente              Estado
1  HW-080 Soil fork        ✅
2  DHT22 + pull-up SMD     ✅
3  HW-103 lluvia           ✅
4  Relé 2 canales          ✅ (canal 1)
5  Protoboard 400pts       ✅ (ESP32 ya colocado)
6  MT3608 12V               ✅ (soldado y ajustado)
7  Jack DC macho verde     ✅
8  Cables Dupont M-M y M-H ✅
9  10kΩ resistores         ✅ (spare, no necesarios)
10 Hembra microUSB + plaquita ✅ (NUEVO - facilita soldar)
11 Cable USB a microUSB      ✅ (NUEVO - conexión batería)

Pendiente de confirmar
======================
- Electroválvula 12V o Bomba 12V (¿tienes?)
- Batería o powerbank (¿cuál usas?)
- Carcasa IP65
- Manguera, gotero, cinta teflón
- Prensaestopas para cables
- Tubo termocontraíble

Fotos de Referencia
===================
01  Vista general componentes
02  MT3608 + Jack DC soldados
03  HW-103, HW-080 y placa lluvia
04  Módulo comparador HW-103
05  ESP32-S3 en protoboard
06  DHT22 con carcasa
07  MT3608 detalle cables OUT
08  Relé 2 canales Songle
09  DHT22 PCB trasera (pull-up SMD)
10  DHT22 frontal carcasa

App y Repo
==========
App: https://parque-riego.vercel.app
Repo: https://github.com/DivorcedLance/pp-proyecto-riesgo-final
