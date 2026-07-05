# esp32/  --  Firmware del nodo Edge AI

El ESP32 es el **nucleo de decision** del sistema. En cada ciclo:

1. Lee SEN0193 (humedad de suelo) y DHT22 (temperatura/aire).
2. Llama a `predict(soil, temp, time)` definido en `modelo_edge.h`.
3. Activa o desactiva el rele que comanda la electrovalvula.
4. Si hay WiFi, envia telemetria al backend.
5. Cada 3 s consulta el override manual pendiente.

## Contenido

| Archivo | Que hace |
|---|---|
| `sketch.ino`    | Firmware principal del ESP32 (incluye `modelo_edge.h`) |
| `diagram.json`  | Diagrama Wokwi (DHT22, potenciometro, rele, LED, buzzer, LCD 20x4) |
| `wokwi.toml`    | Apunta a `build/staging.ino.elf` para que Wokwi levante el firmware |
| `build.ps1`     | Compila con arduino-cli e inyecta la URL del tunnel |
| `tunnel.txt`    | URL publica del backend (1 linea) |
| `modelo_edge.h` | (se copia automaticamente desde `../backend/modelo_edge.h` al compilar) |

## Compilacion y simulacion

### 1) Crear un tunnel publico (ngrok o localtunnel)

```powershell
# Opcion A: localtunnel (sin cuenta)
npx localtunnel --port 5000
#   -> tu URL: https://xxxx-yyyy.loca.lt
#   (si pide "Tunnel Password", tu IP publica con curl ifconfig.me)

# Opcion B: ngrok (necesita signup gratis)
ngrok http 5000
#   -> tu URL: https://xxxx.ngrok-free.app
```

### 2) Pegar la URL en tunnel.txt

```powershell
# Abrir el archivo y reemplazar la linea con la URL del tunnel
notepad tunnel.txt
```

### 3) Compilar

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
#  -> compila, inyecta API_BASE, y deja los artefactos en build/
```

### 4) Simular en Wokwi

1. Abrir esta carpeta en VSCode con la extension Wokwi instalada.
2. F1 -> Wokwi: Start Simulator.
3. Esperar 5 s, mirar el monitor serie.
4. Mover el potenciometro para simular cambios de humedad.
5. La LCD 20x4 muestra en vivo: MOI/T/H + estado del rele + decision del edge.

## Pinout

| Componente      | Pin ESP32 | Notas |
|-----------------|-----------|-------|
| DHT22 DATA      | GPIO 4    | one-wire, requiere pull-up 10k |
| SEN0193 / Pot   | GPIO 34   | entrada analogica ADC1 |
| Rele IN         | GPIO 26   | salida digital 3.3V, active LOW |
| LED onboard     | GPIO 2    | heartbeat |
| Buzzer          | GPIO 25   | alerta al abrir valvula |
| LCD RS / E      | GPIO 16 / 17 | paralela 4 bits |
| LCD D4..D7      | GPIO 18 / 19 / 21 / 22 | paralela 4 bits |
