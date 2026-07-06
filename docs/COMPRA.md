# Guía de Compra e Instalación — ParqueRiego Cono Sur

> **Esta guía es para comprar e instalar el sistema en un parque urbano del Cono Sur de Lima, Perú.**
> Cubre cada componente, qué es, para qué sirve, y cómo conectarlo paso a paso.
>
> **Tiempo estimado de armado**: 2 a 3 horas (primera vez).
> **Costo total**: S/. 146 (componentes) o S/. 296 (componentes + herramientas nuevas).

---

## Tabla de contenidos

1. [Resumen rápido](#resumen-rápido)
2. [Lista de compras — Componentes](#lista-de-compras--componentes)
3. [Lista de herramientas](#lista-de-herramientas)
4. [¿Qué es cada componente?](#qué-es-cada-componente)
5. [Diagrama de conexión](#diagrama-de-conexión)
6. [Paso a paso de instalación](#paso-a-paso-de-instalación)
7. [Verificación final](#verificación-final)
8. [Troubleshooting](#troubleshooting)
9. [Costos totales](#costos-totales)

---

## Resumen rápido

| Categoría | Precio (S/.) |
|---|---|
| Componentes (sin ESP32) | **146.00** |
| Herramientas (si no las tienes) | ~150.00 |
| **TOTAL con todo nuevo** | **~296.00** |
| **TOTAL solo componentes** (ya tienes ESP32 y herramientas) | **146.00** |

> **Asumes que ya tienes**: ESP32-S3 Dev Module, cable USB-C, batería portátil (power bank) para testing.

---

## Lista de compras — Componentes

| # | Componente | Cant | Precio (S/.) | Link |
|---|---|---|---|---|
| 1 | **Capacitive Soil Moisture v1.2 (HW-080)** | 1 | 15.00 | https://store.intecx.com.pe/product/sensor-de-humedad-de-suelo-capacitivo-v1-2/ |
| 2 | **DHT22 (AM2302)** | 1 | 25.00 | https://www.electromania.pe/producto/sensor-de-temperatura-y-humedad-am2302/ |
| 3 | **Sensor de lluvia YL-83 / FC-37** | 1 | 10.00 | https://naylampmechatronics.com/sensores/216-sensor-de-lluvia-y-nieve-fc-37.html |
| 4 | **Módulo Relé 5V 1 canal** | 1 | 4.00 | https://www.electromania.pe/producto/modulo-rele-de-1-canal/ |
| 5 | **Electroválvula Solenoide 12V 1/2"** | 1 | 26.00 | https://naylampmechatronics.com/valvulas/975-valvula-solenoide-1p2-pulg-12vdc-bp-nc.html |
| 6 | **Fuente de Alimentación 12V ≥1A** | 1 | 10.00 | https://naylampmechatronics.com/fuentes-switching-ac-dc/831-fuente-de-alimentacion-dc-12v-1a.html |
| 7 | **Carcasa IP65 (15×10×8 cm)** | 1 | 20.00 | https://www.electromania.pe/producto/valvula-solenoide-12v-1-2-fpd-270a/ |
| 8 | **Protoboard Mini 170 puntos** | 1 | 3.00 | _(sin link)_ |
| 9 | **Cables Dupont (Set M-M, M-H)** | 1 | 10.00 | http://westor.pe/cable-para-protoboard-40-hilos-macho-macho-cp-40m-westor/ |
| 10 | **Resistor 10 kΩ 1/4W** | 1 | 1.50 | _(sin link)_ |
| 11 | **Diodo 1N4007** | 1 | 1.50 | _(sin link)_ |
| 12 | **Cinta de Teflón** | 1 | 1.50 | _(sin link)_ |
| 13 | **Manguera de Riego para Jardín** | 1 | 10.50 | _(sin link)_ |
| 14 | **Gotero regulable con estaca** | 1 | 2.50 | _(sin link)_ |
| 15 | **Prensaestopas IP65 PG7 (×4)** | 1 | 1.50 | _(sin link)_ |
| 16 | **Tubo termocontraíble (set 5)** | 1 | 1.00 | _(sin link)_ |
| 17 | **Bornera 2 polos (×2)** | 1 | 1.00 | _(sin link)_ |
| 18 | **Conector DC jack hembra** | 1 | 2.00 | _(sin link)_ |
|   | **TOTAL COMPONENTES** |   | **146.00** |   |

---

## Lista de herramientas

> Solo si **no tienes** estas herramientas. Si ya tienes soldador, multímetro, etc., puedes saltarte esta sección.

| # | Herramienta | Precio (S/.) | Para qué |
|---|---|---|---|
| H1 | **Soldador tipo lápiz 30W** | 30.00 | Soldar el resistor pull-up del DHT22, los cables al módulo relé |
| H2 | **Estaño 60/40 con resina (rollo 50g)** | 10.00 | Material de soldadura |
| H3 | **Multímetro digital** | 30.00 | Verificar continuidad, voltajes (3.3V, 5V, 12V) |
| H4 | **Pelacables** | 12.00 | Pelar los cables Dupont y de alimentación |
| H5 | **Cinta aislante** | 3.00 | Aislar empalmes, reforzar prensaestopas |
| H6 | **Taladro + broca 6mm** | 50.00 | Perforar la carcasa IP65 para los prensaestopas |
| H7 | **Pistola de silicón caliente** | 15.00 | _(Opcional)_ Sellar los prensaestopas y los cables al protoboard |
|   | **TOTAL HERRAMIENTAS** | **~150.00** |   |

---

## ¿Qué es cada componente?

### 1. 🌱 HW-080 — Sensor de humedad del suelo

- **Qué es**: Una sonda con dos placas de metal separadas por un aislante. Mide la **constante dieléctrica** del suelo (que cambia con la humedad). No se corroe como los sensores resistivos.
- **Para qué sirve**: Detectar si la tierra está seca o húmeda. La IA usa este dato para decidir si regar.
- **Specs**:
  - Salida analógica: 0–3.3 V (0 V = mojado, 3.3 V = seco)
  - Voltaje de alimentación: 3.3V o 5V
  - Corriente: ~5 mA
- **Pinout** (3 cables):
  - `VCC` (rojo) → 3.3V
  - `GND` (negro) → GND
  - `AOUT` (naranja/amarillo) → GPIO 4 (entrada analógica del ESP32)

### 2. 🌡️ DHT22 — Sensor de temperatura y humedad del aire

- **Qué es**: Un sensor digital con un microcontrolador interno. Mide temperatura y humedad relativa del aire y las envía por un solo cable (protocolo OneWire).
- **Para qué sirve**: Darle contexto a la IA. Si hace mucho calor y baja humedad, la planta necesita más agua.
- **Specs**:
  - Temperatura: −40 a 80 °C (±0.5 °C)
  - Humedad: 0–100 % (±2 %)
  - Voltaje: 3.3V o 5V
- **Pinout** (3 o 4 cables, según modelo):
  - `VCC` (rojo) → 5V
  - `DATA` (amarillo/verde) → GPIO 5
  - `GND` (negro) → GND
  - _(pin 3, si existe, no se conecta)_

### 3. 🌧️ YL-83 / FC-37 — Sensor de lluvia

- **Qué es**: Una placa con pistas conductivas que detecta gotas de agua. Incluye un comparador LM393 que da una salida digital (HIGH/LOW).
- **Para qué sirve**: Saber si está lloviendo. Si detecta lluvia, el ESP32 no riega (no tiene sentido).
- **Specs**:
  - Salida digital: `LOW` cuando detecta agua, `HIGH` cuando está seco
  - Voltaje: 3.3V o 5V
- **Pinout** (3 cables):
  - `VCC` (rojo) → 3.3V
  - `GND` (negro) → GND
  - `DO` (digital out) → GPIO 6

### 4. 🔌 Módulo Relé 5V 1 canal

- **Qué es**: Un interruptor electrónico. El ESP32 envía una señal baja (LOW) y el relé cierra un circuito que controla la electroválvula (12V). Aísla galvánicamente el ESP32 de la carga.
- **Para qué sirve**: Prender/apagar la electroválvula desde el ESP32 sin que el circuito de 12V toque al ESP32 directamente.
- **Specs**:
  - Bobina: 5V DC, ~70 mA
  - Contactos: 10A / 250VAC o 10A / 30VDC
  - **Active-LOW**: el relé se activa cuando `IN` está en LOW
- **Pinout**:
  - `VCC` → 5V
  - `GND` → GND
  - `IN` → GPIO 8
  - `COM` ← +12V (de la fuente)
  - `NO` → + de la electroválvula
  - `NC` _(no se usa)_

### 5. 💧 Electroválvula 12V DC 1/2" NC

- **Qué es**: Una llave de agua eléctrica. Tiene una bobina que abre/cierra un diafragma interno. **Normalmente cerrada (NC)** = sin corriente, el agua no pasa.
- **Para qué sirve**: Controlar el flujo de agua del parque. Cuando el relé activa la bobina, la válvula se abre.
- **Specs**:
  - Voltaje: 12V DC
  - Corriente: ~0.5 A
  - Rosca: 1/2" NPT
  - Tipo: NC (normalmente cerrada)
- **Conexión**: 2 cables (polaridad **NO importa** en DC para esta válvula)

### 6. ⚡ Fuente 12V ≥1A

- **Qué es**: Un transformador de pared que convierte 220V AC a 12V DC. Necesario para alimentar la electroválvula.
- **Para qué sirve**: Darle energía a la electroválvula (12V DC).
- **Specs**:
  - Entrada: 220V AC
  - Salida: 12V DC
  - Corriente mínima: 1A
- **Conexión**:
  - Lado 220V: enchufe a la pared
  - Lado 12V: 2 cables (rojo = +, negro = −)

### 7. 🛡️ Carcasa IP65 (15×10×8 cm)

- **Qué es**: Una caja de plástico sellada con junta de goma. Protege los componentes electrónicos de la lluvia y el polvo.
- **Para qué sirve**: Alojamiento del ESP32, el módulo relé y el protoboard. Va montada en un poste o pared del parque.
- **Specs**:
  - IP65: resistente a chorros de agua y polvo
  - Medidas mínimas: 15×10×8 cm (para que entre todo)
  - Prensaestopas: 4-5 (para los cables de sensores, electroválvula y USB)

### 8. 🔌 Protoboard Mini 170 puntos

- **Qué es**: Una tablita de plástico con agujeros interconectados por filas/columnas. Permite montar circuitos sin soldar.
- **Para qué sirve**: Conectar los 3 sensores (HW-080, DHT22, YL-83), el resistor pull-up y el diodo. Más compacto que el protoboard de 400 puntos que tienes.
- **Specs**:
  - 170 puntos (35×22 mm)
  - 2 líneas de alimentación (+ y −) + 17 columnas × 10 filas
  - **Nota**: 170 puntos alcanza justo para este proyecto. Si quieres más espacio, considera el de 400 puntos.

### 9. 🔗 Cables Dupont (Set M-M, M-H)

- **Qué es**: Cables con pines en las puntas, listos para conectar al protoboard y al ESP32. M-M = macho-macho, M-H = macho-hembra.
- **Para qué sirve**: Conectar el ESP32 al protoboard, los sensores al protoboard, etc.
- **Specs**:
  - Set de 40 cables de 20 cm
  - Tipos recomendados: M-M (protoboard↔protoboard) y M-H (ESP32↔protoboard)

### 10. 🔢 Resistor 10 kΩ 1/4W

- **Qué es**: Una resistencia de 10 000 ohmios, 1/4 de watt. Limita la corriente que fluye por un circuito.
- **Para qué sirve**: Hacer de **pull-up** en la línea DATA del DHT22. Sin él, el DHT22 no se comunica bien.
- **Specs**:
  - Valor: 10 000 Ω
  - Tolerancia: ±5 % (suficiente)
  - Bandas de color: marrón-negro-naranja

### 11. 🛡️ Diodo 1N4007

- **Qué es**: Un diodo rectificador. Deja pasar la corriente en un solo sentido.
- **Para qué sirve**: Proteger al ESP32 del **back-EMF** (pico de voltaje inverso) que genera la bobina del relé al desactivarse. Sin él, el ESP32 puede quemarse.
- **Specs**:
  - Corriente máxima: 1A
  - Voltaje inverso máximo: 1000V
  - **Conexión**: en paralelo con la bobina del relé, con el cátodo (lado con la franja) hacia el VCC.
  - **Nota**: la mayoría de módulos relé comerciales ya traen este diodo integrado. Si el tuyo lo tiene, no es necesario.

### 12. 🔧 Cinta de Teflón (PTFE)

- **Qué es**: Una cinta blanca que se usa en plomería para sellar roscas.
- **Para qué sirve**: Sellar las uniones roscadas de la electroválvula con la tubería. Evita goteos.
- **Aplicación**: 8-10 vueltas en el sentido de la rosca antes de enroscar.

### 13. 💦 Manguera de Riego

- **Qué es**: Tubería flexible de PVC o polietileno, de 1/2" o 3/4" de diámetro.
- **Para qué sirve**: Llevar el agua desde la electroválvula hasta la zona de las plantas.
- **Longitud recomendada**: 2-3 metros (depende del parque).

### 14. 💧 Gotero regulable con estaca

- **Qué es**: Un dispositivo que se clava en la tierra y gotea agua a un caudal ajustable (0-70 L/h).
- **Para qué sirve**: Distribuir el agua de la manguera a cada planta. Regulable según las necesidades.

### 15. 🔩 Prensaestopas IP65 PG7 (×4)

- **Qué es**: Un accesorio que se atornilla a la carcasa y sella el paso de un cable. Mantiene la IP65.
- **Para qué sirve**: Que los cables (sensores, electroválvula) entren a la carcasa sin dejar entrar agua.
- **Cantidad**: 4 (uno por cada cable que sale de la carcasa).
- **Tamaño**: PG7 (para cables de 3-6.5 mm de diámetro).

### 16. 🔥 Tubo termocontraíble (set 5)

- **Qué es**: Un tubo de plástico que se encoge al aplicarle calor (con un encendedor o pistola de aire). Aísla las uniones soldadas.
- **Para qué sirve**: Proteger las soldaduras del resistor pull-up, los cables al módulo relé, etc.
- **Tamaños sugeridos**: 2 mm y 4 mm de diámetro.

### 17. 🔌 Bornera 2 polos (×2)

- **Qué es**: Un conector con tornillos que permite conectar/desconectar cables sin soldar.
- **Para qué sirve**: Conectar el cable de 12V desde la fuente hasta el relé, y desde el relé hasta la electroválvula. Facilita el mantenimiento.
- **Cantidad**: 2 (una para la entrada de 12V, otra para la salida a la electroválvula).

### 18. 🔌 Conector DC jack hembra

- **Qué es**: Un conector cilíndrico hembra (como el de las laptops antiguas). Se monta en la carcasa.
- **Para qué sirve**: Permitir desconectar la fuente 12V de la carcasa sin abrirla. Opcional pero muy conveniente.
- **Tamaño**: 5.5×2.1 mm (estándar para fuentes 12V).

---

## Diagrama de conexión

> **Ver el diagrama completo en**: `esp32/wiring-diagram.svg` (SVG de alta resolución)
> Muestra todos los componentes, sus pines, los cables con colores y la carcasa IP65.

### Pinout resumen

| Pin ESP32-S3 | Conecta a | Tipo de señal | Color sugerido |
|---|---|---|---|
| **GPIO 4** (ADC1_CH3) | HW-080 AOUT | Analógica (0–3.3V) | 🟠 Naranja |
| **GPIO 5** | DHT22 DATA | Digital (OneWire) | 🟢 Verde |
| **GPIO 6** | YL-83 DO | Digital (input, pullup) | 🟡 Amarillo |
| **GPIO 8** | Relé IN | Digital (output, active-LOW) | 🔵 Azul |
| **5V** | DHT22 VCC + Relé VCC | Alimentación | 🔴 Rojo |
| **3.3V** | HW-080 VCC + YL-83 VCC + pull-up | Alimentación | 🔴 Rojo |
| **GND** | Todos los GND + 12V GND + Válvula (−) | **Tierra común** | ⚫ Negro |

### ⚠️ Tierra común (GND) es CRÍTICO

Los siguientes componentes **deben compartir el mismo GND**:
- ESP32-S3
- HW-080, DHT22, YL-83
- Módulo relé
- Fuente 12V (−)
- Electroválvula (−)

Si no compartes GND, el relé **NO** va a conmutar la electroválvula.

---

## Paso a paso de instalación

### Paso 1: Soldar el pull-up del DHT22

**Qué necesitas**: DHT22, resistor 10 kΩ, soldador, estaño, tubo termocontraíble.

**Procedimiento**:

1. Corta 2 cables Dupont hembra-hembra (H-H) de ~10 cm.
2. Pela 5 mm en cada punta.
3. Estaña una punta de cada cable.
4. En el DHT22, identifica el pin **DATA** (el del medio, normalmente amarillo/verde).
5. Suelda un cable al pin DATA.
6. Suelda el otro extremo del resistor 10 kΩ al mismo cable (en el lado del DHT22).
7. Suelda el otro cable al otro extremo del resistor.
8. **El otro extremo de ese cable va a 3.3V** (no a 5V, porque el ESP32 lee por GPIO 5 a 3.3V).
9. Cubre las uniones soldadas con tubo termocontraíble y aplica calor.

**Diagrama**:

```
    DHT22                     Pull-up              ESP32
   ┌──────┐                    ┌─────┐
   │ VCC ─┼──── (rojo) ────────│ 5V  │
   │      │                    │     │
   │ DATA ┼──── (verde) ─┬─────│ R=10kΩ │── (verde) ── GPIO 5
   │      │              │     │       │
   │ GND ─┼──── (negro) ─┴─────│ 3.3V ─┼── (otro cable, opcional)
   └──────┘                    └─────┘
```

📺 **Video tutorial**: [DHT22 with ESP32 — pull-up resistor (YouTube)](https://www.youtube.com/results?search_query=dht22+esp32+pull+up+resistor)

### Paso 2: Verificar el módulo relé

**Qué necesitas**: Módulo relé, multímetro (en modo continuidad).

**Procedimiento**:

1. Mira la parte de atrás del módulo relé. Busca un componente negro cilíndrico pequeño entre los pines VCC y GND.
2. Si lo tiene → **ya tiene el diodo 1N4007 integrado**, no necesitas agregar otro.
3. Si no lo tiene → tienes que soldar el diodo 1N4007 entre los pines VCC y GND del relé, con el cátodo (lado con la franja) hacia VCC.
4. Con el multímetro en modo continuidad, verifica que el relé hace "click" cuando aplicas 5V a VCC y LOW a IN.

### Paso 3: Cablear el protoboard

**Qué necesitas**: Protoboard mini 170, ESP32-S3, sensores (HW-080, DHT22, YL-83), módulo relé, cables Dupont.

**Procedimiento**:

1. **Alimentación del protoboard**:
   - Conecta 3.3V del ESP32 al **raíl +** del protoboard.
   - Conecta GND del ESP32 al **raíl −** del protoboard.

2. **HW-080** (3 cables):
   - VCC → raíl + (3.3V)
   - GND → raíl −
   - AOUT → GPIO 4 del ESP32 (cable directo, no al protoboard)

3. **DHT22** (3 cables):
   - VCC → raíl + (5V del ESP32, no 3.3V)
   - GND → raíl −
   - DATA → GPIO 5 del ESP32 (con el pull-up soldado en el paso 1)

4. **YL-83** (3 cables):
   - VCC → raíl + (3.3V)
   - GND → raíl −
   - DO → GPIO 6 del ESP32 (cable directo)

5. **Módulo relé** (3 cables de señal + 2 de alimentación):
   - VCC → raíl + (5V)
   - GND → raíl −
   - IN → GPIO 8 del ESP32 (cable directo)

📺 **Video tutorial**: [ESP32 breadboard basics (YouTube)](https://www.youtube.com/results?search_query=esp32+breadboard+beginner)

### Paso 4: Probar sin agua (validación con multímetro)

**Qué necesitas**: Multímetro, fuente 12V conectada a un enchufe (con cuidado).

**Procedimiento**:

1. Enciende el ESP32 (con USB-C o batería).
2. Con el multímetro en modo **voltaje DC**:
   - Mide entre VCC y GND del HW-080: debería ser **3.3V ± 0.1V**.
   - Mide entre VCC y GND del DHT22: debería ser **5V ± 0.2V**.
   - Mide entre VCC y GND del YL-83: debería ser **3.3V ± 0.1V**.
3. En el Serial Monitor (115200 baud), deberías ver:
   - `[WIFI] conectado`
   - `[NTP] hora sincronizada`
   - `[SENS] MOI: XX% | T: XX°C | HR: XX%`
4. **NO CONECTES la electroválvula todavía**.

### Paso 5: Cablear la electroválvula (12V)

**Qué necesitas**: Electroválvula, fuente 12V, módulo relé, cables, cinta de teflón, teflón líquido (opcional).

**Procedimiento**:

1. **Aplica teflón** a las roscas 1/2" de la electroválvula (8-10 vueltas en sentido de la rosca).
2. **Enrosca la electroválvula** en la tubería del parque.
3. **NO IMPORTAN** los polos en la electroválvula (no tiene polaridad).
4. Conecta un cable desde el **+12V** de la fuente al **COM** del relé.
5. Conecta otro cable desde el **NO** del relé al **(+)** de la electroválvula.
6. Conecta un tercer cable desde el **(−)** de la electroválvula al **(−)** de la fuente 12V.
7. **CRÍTICO**: Conecta también el **(−)** de la fuente 12V al **GND del ESP32** (tierra común).

**Diagrama**:

```
   Fuente 12V DC           Módulo Relé              Electroválvula
   ┌──────────┐            ┌──────────────┐          ┌──────────┐
   │  +12V ───┼───────────▶│   COM        │          │          │
   │          │            │              │          │          │
   │          │            │   NO  ───────┼──────────▶│ (+)      │
   │          │            │              │          │          │
   │  GND  ───┼─────┬──────│   GND        │          │  (−) ────┼──┐
   └──────────┘     │      └──────────────┘          └──────────┘  │
                   │                                            │
                   └──────── (tierra común) ─────────────────────┘
```

📺 **Video tutorial**: [How to wire a solenoid valve to a relay (YouTube)](https://www.youtube.com/results?search_query=solenoid+valve+relay+wiring)

### Paso 6: Montar en la carcasa IP65

**Qué necesitas**: Carcasa IP65, prensaestopas (×4), taladro con broca 6mm, ESP32, protoboard, módulo relé, tornillos.

**Procedimiento**:

1. Marca las posiciones de los prensaestopas en la carcasa:
   - 1 para el cable USB (entrada de programación/alimentación ESP32)
   - 1 para el HW-080 (sensor de suelo)
   - 1 para el DHT22 (sensor de aire)
   - 1 para el YL-83 (sensor de lluvia)
   - 1 para el cable de 12V a la electroválvula
2. **Perfora con la broca de 6mm** cada marca.
3. **Atornilla los prensaestopas** en cada agujero, con la tuerca por dentro.
4. **Pasa los cables** por los prensaestopas antes de conectarlos (es más fácil).
5. **Ajusta las tuercas** de los prensaestopas para sellar.
6. **Monta el ESP32** y el protoboard dentro de la carcasa con tornillos o Velcro adhesivo.
7. **Cierra la carcasa** y atornilla la tapa.

📺 **Video tutorial**: [IP65 enclosure cable glands installation (YouTube)](https://www.youtube.com/results?search_query=ip65+enclosure+cable+gland)

### Paso 7: Enterrar el HW-080

**Qué necesitas**: HW-080, pala pequeña.

**Procedimiento**:

1. Cava un hoyo de **~10 cm de profundidad** junto a la planta que quieres regar.
2. Entierra el sensor **verticalmente** (con la parte sensible hacia abajo).
3. Compacta la tierra alrededor para que quede firme.
4. El cable sale de la tierra y entra al prensaestopa de la carcasa.

### Paso 8: Montar el YL-83 al aire libre

**Qué necesitas**: YL-83, poste o soporte, tornillos.

**Procedimiento**:

1. Instala el YL-83 en un **poste o soporte elevado** (30 cm sobre el suelo, mínimo).
2. La **placa resistiva** debe mirar **hacia arriba** (para que la lluvia le caiga encima).
3. El ángulo debe ser de unos **15-30°** para que el agua escurra bien.
4. **NO lo pongas bajo techo** o no detectará la lluvia.

### Paso 9: Conectar la fuente 12V a 220V

**⚠️ PELIGRO: 220V AC puede matar. Si no tienes experiencia, contrata un electricista matriculado.**

**Procedimiento**:

1. **Corta la corriente** del circuito donde vas a conectar (apaga el breaker).
2. Pela los cables de 220V de la fuente.
3. Conecta **L** (línea/vivo) y **N** (neutro) de la fuente a la red eléctrica con una bornera o enchufe.
4. **Conecta tierra física** (cable verde/amarillo) si tu instalación lo requiere.
5. **Restaura la corriente** y verifica con el multímetro que salen 12V DC en la salida de la fuente.
6. **Coloca un GFCI (interruptor diferencial)** si la instalación es en exterior. Esto protege contra electrocución.

### Paso 10: Probar con la app web

**Qué necesitas**: ESP32 conectado, fuente 12V encendida, laptop o celular con la app abierta.

**Procedimiento**:

1. Abre la app en <https://parque-riego.vercel.app> (o tu URL de Vercel).
2. Verifica que el nodo aparece como **online** (punto verde).
3. Entra al nodo → tab **Live**. Verifica que las lecturas cambien cada 5 segundos.
4. Entra al nodo → tab **Debug**. Verifica que los logs HTTP lleguen cada 15 segundos.
5. **Test de la válvula**:
   - Tab **Debug** → click **"Cambiar a SIMULACIÓN"** (para forzar decisiones).
   - Tab **Automatización** → click **"ON 1h"**.
   - **Debes escuchar el "click" del relé** y ver **agua saliendo** del gotero.
   - Tab **Automatización** → click **"Cancelar override"** para detener.
6. Si todo funciona, ¡listo! 🎉

📺 **Video tutorial**: [How to use Arduino Serial Monitor (YouTube)](https://www.youtube.com/results?search_query=arduino+serial+monitor+beginner)

---

## Verificación final

Antes de cerrar la carcasa y dejar el sistema solo, verifica cada punto:

- [ ] **HW-080 lee humedad razonable** (al tocar el sensor con la mano, debe subir)
- [ ] **DHT22 lee temperatura y humedad razonables** (coherente con el ambiente)
- [ ] **YL-83 reacciona a gotas de agua** (mojar la placa y ver que cambia a LOW en Serial Monitor)
- [ ] **Módulo relé hace "click"** cuando se activa la válvula desde la app
- [ ] **Electroválvula abre y sale agua** del gotero
- [ ] **Fuente 12V entrega 12V estables** (medir con multímetro)
- [ ] **ESP32 se conecta a WiFi** (`WIFI conectado` en Serial Monitor)
- [ ] **NTP sincroniza la hora** (`NTP sincronizado` en Serial Monitor)
- [ ] **App web muestra el nodo como online**
- [ ] **Logs del dispositivo llegan** a la tab Debug cada 15 segundos
- [ ] **GND común verificado** (multímetro en continuidad entre GND del ESP32 y (−) de la fuente)

---

## Troubleshooting

| Problema | Causa probable | Solución |
|---|---|---|
| **El relé no hace "click"** | Cable IN mal conectado o GPIO mal configurado | Verificar que GPIO 8 está bien conectado a IN del relé |
| **La válvula no abre** | Falta GND común o relé no está activo | 1. Verificar GND común. 2. Verificar que el relé se active (LED del módulo). |
| **HW-080 lee 0% o 100% siempre** | 1. VCC en 5V en vez de 3.3V. 2. Sensor mal calibrado. | 1. Mover VCC a pin 3V3. 2. Recalibrar `SOIL_DRY_VOLTS` y `SOIL_WET_VOLTS` en `real_sensors.cpp`. |
| **DHT22 devuelve NaN** | Resistor 10kΩ mal soldado o falta | 1. Verificar soldadura del pull-up. 2. Verificar que el resistor sea 10kΩ. |
| **YL-83 siempre detecta lluvia** | Sin pull-up interno o mal conectado | El código usa `INPUT_PULLUP`, verificar conexión. |
| **No se conecta a WiFi** | SSID o clave incorrectos en `secrets.h` | Verificar archivo. Confirmar que la red es 2.4 GHz (no 5 GHz). |
| **NTP no sincroniza** | UDP 123 bloqueado en la red del parque | 1. Abrir puerto UDP 123 en el router. 2. Cambiar de servidor NTP en el código. |
| **ESP32 se reinicia al activar el relé** | Caída de voltaje en la fuente USB | Usar una fuente USB de ≥1A. Agregar capacitor 100µF entre 5V y GND del ESP32. |
| **El ESP32 se calienta mucho** | Cortocircuito o polaridad invertida | Apagar inmediatamente. Verificar polaridades. |

---

## Costos totales

### Escenario 1: Ya tienes todo (ESP32, batería, herramientas)

| Categoría | Precio (S/.) |
|---|---|
| Componentes | 146.00 |
| **TOTAL** | **146.00** |

### Escenario 2: Tienes herramientas pero no ESP32 ni batería

| Categoría | Precio (S/.) |
|---|---|
| Componentes | 146.00 |
| ESP32-S3 (no lo cuento porque ya lo tienes) | 0.00 |
| **TOTAL** | **146.00** |

### Escenario 3: Empezando desde cero (componentes + herramientas)

| Categoría | Precio (S/.) |
|---|---|
| Componentes | 146.00 |
| Herramientas | ~150.00 |
| ESP32-S3 (asumido ya lo tienes) | 0.00 |
| Batería (asumido ya la tienes) | 0.00 |
| **TOTAL** | **~296.00** |

### Comparación con tu lista original

| Concepto | Tu lista | Esta guía | Diferencia |
|---|---|---|---|
| Protoboard | S/. 7.00 (400 puntos) | S/. 3.00 (mini 170) | **−S/. 4.00** ✓ |
| Otros | S/. 5.50 (genérico) | S/. 5.50 (desglosado) | Mismo total |
| **TOTAL** | **S/. 150.00** | **S/. 146.00** | **−S/. 4.00** ✓ |

**Ahorro**: S/. 4.00 (protoboard mini vs grande).

---

## Recursos adicionales

- **Datasheet ESP32-S3**: <https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf>
- **Datasheet DHT22**: <https://www.sparkfun.com/datasheets/Sensors/Temperature/DHT22.pdf>
- **Documentación Convex**: <https://docs.convex.dev>
- **App desplegada**: <https://parque-riego.vercel.app>
- **Repositorio del proyecto**: <https://github.com/DivorcedLance/pp-proyecto-riesgo-final>

### Tutoriales en video (búsquedas sugeridas en YouTube)

- "ESP32 DHT22 pull-up resistor wiring"
- "How to use breadboard ESP32"
- "Solenoid valve relay wiring 12V"
- "IP65 enclosure cable gland installation"
- "Arduino Serial Monitor beginner"

---

## Licencia

MIT
