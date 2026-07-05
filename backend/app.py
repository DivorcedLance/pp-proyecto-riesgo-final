# -*- coding: utf-8 -*-
"""
================================================================================
app.py  --  Orquestador Hibrido  --  Sistema Inteligente de Riego (Edge AI)
Parques Urbanos  |  Firebase  +  Telegram Bot  +  Dashboard (HTML + Streamlit)
================================================================================

El modelo TinyML vive en el ESP32 (modelo_edge.h). Este servidor orquesta:
  - Persistencia de telemetria en Firebase Realtime Database
  - Notificaciones automaticas via Telegram cuando la valvula se activa
  - Recepcion de comandos del bot de Telegram (/regar, /detener, /estado)
  - Override manual desde el Dashboard
  - Dashboard HTML mobile-friendly en /

ENDPOINTS
─────────────────────────────────────────────────────────────────────────────
  GET  /                              Dashboard HTML
  GET  /health                        Estado del servidor
  POST /api/iot/telemetry             ESP32 reporta lectura + decision
  POST /api/iot/override              Orden de control manual
  GET  /api/iot/status                Ultimo estado del nodo + override activo
  GET  /api/iot/history               Ultimas 50 lecturas (de cualquier nodo)
  GET  /api/iot/nodes                 Lista de nodos conocidos
  POST /api/telegram/webhook          Mensajes del bot de Telegram

Estructura Firebase (seccion 11.6 del documento):
  /telemetry/{node_id}/{timestamp}    historial por nodo
  /state/{node_id}                    ultimo estado conocido del nodo
  /control/override                   comando manual vigente
================================================================================
"""

import logging
import os
import re
from datetime import datetime, timezone

import requests
from dotenv import load_dotenv
from flask import Flask, jsonify, render_template, request
from flask_cors import CORS

# Carga variables desde .env si existe (no pisa variables ya exportadas)
load_dotenv()

app = Flask(__name__)
CORS(app)

# ── Logging ──────────────────────────────────────────────────────────────────
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    datefmt="%Y-%m-%d %H:%M:%S",
)
log = logging.getLogger("riego")

# ── Configuracion Firebase ────────────────────────────────────────────────────
FIREBASE_URL = os.getenv("FIREBASE_URL", "").rstrip("/")

# ── Configuracion Telegram ────────────────────────────────────────────────────
TELEGRAM_BOT_TOKEN = os.getenv("TELEGRAM_BOT_TOKEN", "")
TELEGRAM_CHAT_ID   = os.getenv("TELEGRAM_CHAT_ID",   "")
TELEGRAM_API_BASE  = f"https://api.telegram.org/bot{TELEGRAM_BOT_TOKEN}"

if not FIREBASE_URL:
    log.warning("FIREBASE_URL no configurada. Operando en modo degradado.")
if not TELEGRAM_BOT_TOKEN:
    log.warning("TELEGRAM_BOT_TOKEN no configurado. Notificaciones desactivadas.")


# ── Constantes ───────────────────────────────────────────────────────────────
VALID_SENSOR_RANGES = {
    "soil_moisture":   (0.0,   100.0),  # %
    "air_temperature": (-40.0, 80.0),   # grados C
    "air_humidity":    (0.0,   100.0),  # %
}
NODE_ID_PATTERN = re.compile(r"^[A-Za-z0-9_\-]{1,32}$")
DEFAULT_NODE_ID = "esp32_nodo_1"
HISTORY_MAX_DEFAULT = 50
HISTORY_MAX_LIMIT   = 500


# ── Helpers Firebase ──────────────────────────────────────────────────────────
#   Estructura jerarquica del MD (seccion 11.6):
#     /telemetry/{node_id}/{timestamp}   historial por nodo
#     /state/{node_id}                   ultimo estado conocido del nodo
#     /control/override                  comando manual vigente

def _firebase_request(method: str, path: str, data=None) -> dict | None:
    """Wrapper unificado para llamadas a Firebase RTDB con manejo de errores."""
    if not FIREBASE_URL:
        return None
    url  = f"{FIREBASE_URL}/{path}.json"
    try:
        resp = requests.request(method, url, json=data, timeout=8)
        resp.raise_for_status()
        return resp.json() if resp.content else None
    except requests.RequestException as exc:
        log.error("Firebase %s %s -> %s", method, path, exc)
        raise


def _firebase_write(path: str, data: dict) -> dict:
    return _firebase_request("PUT", path, data) or {}


def _firebase_push(path: str, data: dict) -> dict:
    return _firebase_request("POST", path, data) or {}


def _firebase_read(path: str):
    return _firebase_request("GET", path)


# ── Validacion ────────────────────────────────────────────────────────────────

def _is_valid_node_id(s) -> bool:
    return isinstance(s, str) and bool(NODE_ID_PATTERN.match(s))


def _is_valid_sensor(sensor: str, value) -> bool:
    if sensor not in VALID_SENSOR_RANGES:
        return False
    try:
        v = float(value)
    except (TypeError, ValueError):
        return False
    lo, hi = VALID_SENSOR_RANGES[sensor]
    return lo <= v <= hi


def _clamp_sensor(sensor: str, value, default=0.0) -> float:
    """Convierte a float y lo recorta al rango valido del sensor."""
    try:
        v = float(value)
    except (TypeError, ValueError):
        return default
    lo, hi = VALID_SENSOR_RANGES.get(sensor, (-1e9, 1e9))
    return max(lo, min(hi, v))


# ── Helpers Telegram ──────────────────────────────────────────────────────────

def _telegram_send(text: str, chat_id: str = "") -> bool:
    """Envia un mensaje al chat configurado (o al chat_id indicado)."""
    if not TELEGRAM_BOT_TOKEN:
        return False
    target = chat_id or TELEGRAM_CHAT_ID
    if not target:
        return False
    try:
        resp = requests.post(
            f"{TELEGRAM_API_BASE}/sendMessage",
            json={"chat_id": target, "text": text, "parse_mode": "Markdown"},
            timeout=6,
        )
        if resp.status_code != 200:
            log.warning("Telegram send falló: HTTP %s", resp.status_code)
            return False
        return True
    except requests.RequestException as exc:
        log.warning("Telegram send error: %s", exc)
        return False


def _telegram_reply(chat_id: str, text: str):
    """Responde a un mensaje en el chat de origen."""
    _telegram_send(text, chat_id=chat_id)


# ── /health ───────────────────────────────────────────────────────────────────
@app.get("/health")
def health():
    return jsonify({
        "status":            "ok",
        "timestamp":         _now_iso(),
        "telegram_enabled":  bool(TELEGRAM_BOT_TOKEN),
        "firebase_enabled":  bool(FIREBASE_URL),
        "version":           "1.0.0",
    })


# ── /   (dashboard HTML) ─────────────────────────────────────────────────────
@app.get("/")
def index():
    """Sirve el dashboard HTML principal del sistema de parques urbanos."""
    return render_template("dashboard.html", firebase_url=FIREBASE_URL)


# ── POST /api/iot/telemetry ───────────────────────────────────────────────────
@app.post("/api/iot/telemetry")
def iot_telemetry():
    """
    El ESP32 reporta cada lectura junto con la decision que tomo localmente.
    El servidor guarda en Firebase y, si la valvula se abrio, notifica por Telegram.

    Body JSON:
    {
        "soil_moisture":   float,   // Humedad del suelo (0-100 %)
        "air_temperature": float,   // Temperatura del aire (grados C)
        "air_humidity":    float,   // Humedad relativa del aire
        "valve_decision":  int,     // Decision del ESP32: 0=OFF  1=ON
        "node_id":         string,  // (opcional, default esp32_nodo_1)
        "source":          string,  // (opcional, default "edge_ai")
        "timestamp":       string   // (opcional, ISO 8601; default now UTC)
    }
    """
    body = request.get_json(silent=True) or {}

    # Validar campos requeridos
    required = ["soil_moisture", "air_temperature", "air_humidity", "valve_decision"]
    missing  = [f for f in required if f not in body]
    if missing:
        return jsonify({"ok": False, "error": f"Faltan campos: {missing}"}), 400

    # Validar valve_decision
    try:
        valve = int(body["valve_decision"])
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "valve_decision debe ser 0 o 1"}), 400
    if valve not in (0, 1):
        return jsonify({"ok": False, "error": "valve_decision debe ser 0 o 1"}), 400

    # Validar y recortar sensores
    sensors_invalid = []
    for s in ("soil_moisture", "air_temperature", "air_humidity"):
        if not _is_valid_sensor(s, body[s]):
            sensors_invalid.append(s)
    if sensors_invalid:
        return jsonify({
            "ok": False,
            "error": f"Valores fuera de rango en: {sensors_invalid}",
            "ranges": VALID_SENSOR_RANGES,
        }), 400

    sm   = _clamp_sensor("soil_moisture",   body["soil_moisture"])
    temp = _clamp_sensor("air_temperature", body["air_temperature"])
    hum  = _clamp_sensor("air_humidity",    body["air_humidity"])

    # Validar node_id (defensa contra path traversal en Firebase)
    node_id = body.get("node_id", DEFAULT_NODE_ID)
    if not _is_valid_node_id(node_id):
        return jsonify({
            "ok": False,
            "error": f"node_id invalido. Solo letras, numeros, _ y -. Max 32 chars.",
        }), 400

    source    = str(body.get("source", "edge_ai"))[:32]
    timestamp = body.get("timestamp") or _now_iso()
    if not _is_valid_iso_timestamp(timestamp):
        timestamp = _now_iso()

    record = {
        "soil_moisture":   round(sm, 2),
        "air_temperature": round(temp, 2),
        "air_humidity":    round(hum, 2),
        "valve_decision":  valve,
        "valve_state":     "ON" if valve == 1 else "OFF",
        "node_id":         node_id,
        "source":          source,
        "timestamp":       timestamp,
    }

    # ── Persistir en Firebase (estructura jerarquica del MD, seccion 11.6) ──
    try:
        ts_key = _firebase_ts_key(timestamp)
        result = _firebase_push(f"telemetry/{node_id}/{ts_key}", record)
        _firebase_write(f"state/{node_id}", record)
    except requests.RequestException as exc:
        return jsonify({"ok": False, "error": f"Firebase error: {exc}"}), 502

    # ── Notificacion Telegram (solo cuando la valvula se abre) ────────────────
    telegram_sent = False
    if valve == 1:
        msg = (
            f"*Riego activado* por el ESP32\n"
            f"Humedad de suelo: *{sm:.1f}%*\n"
            f"Temperatura: *{temp:.1f} C*\n"
            f"Humedad del aire: {hum:.1f}%\n"
            f"_Nodo: {node_id} | {timestamp}_"
        )
        telegram_sent = _telegram_send(msg)

    log.info("telemetry node=%s valve=%s soil=%.1f temp=%.1f hum=%.1f",
             node_id, valve, sm, temp, hum)

    return jsonify({
        "ok":            True,
        "node_id":       node_id,
        "firebase_key":  result.get("name"),
        "telegram_sent": telegram_sent,
        "timestamp":     timestamp,
    }), 201


# ── POST /api/iot/override ────────────────────────────────────────────────────
@app.post("/api/iot/override")
def iot_override():
    """
    Orden de control manual desde el Dashboard o el bot de Telegram.
    Escribe en Firebase; el ESP32 hace polling y obedece.

    Body JSON:
    { "command": 1, "duration": 120, "source": "dashboard" }
    """
    body = request.get_json(silent=True) or {}

    if "command" not in body:
        return jsonify({"ok": False, "error": "Falta el campo 'command'"}), 400

    try:
        command = int(body["command"])
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "command debe ser 0 o 1"}), 400
    if command not in (0, 1):
        return jsonify({"ok": False, "error": "command debe ser 0 o 1"}), 400

    try:
        duration = int(body.get("duration", 60))
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "duration debe ser entero"}), 400
    if not (1 <= duration <= 3600):
        return jsonify({"ok": False, "error": "duration debe estar entre 1 y 3600 segundos"}), 400

    source    = str(body.get("source", "dashboard"))[:32]
    node_id   = body.get("node_id", "")
    if node_id and not _is_valid_node_id(node_id):
        return jsonify({"ok": False, "error": "node_id invalido"}), 400

    override_record = {
        "command":     command,
        "valve_state": "ON" if command == 1 else "OFF",
        "duration":    duration,
        "source":      source,
        "issued_at":   _now_iso(),
        "active":      True,
    }
    if node_id:
        override_record["node_id"] = node_id

    try:
        _firebase_write("control/override", override_record)
    except requests.RequestException as exc:
        return jsonify({"ok": False, "error": f"Firebase error: {exc}"}), 502

    # Notificar por Telegram tambien cuando el override es manual
    action = "abierta (riego forzado)" if command == 1 else "cerrada (riego detenido)"
    _telegram_send(f"*Override manual:* valvula {action}\nOrigen: {source} | {override_record['issued_at']}")

    log.info("override cmd=%s duration=%ss source=%s", command, duration, source)

    return jsonify({
        "ok":       True,
        "command":  command,
        "duration": duration,
        "state":    override_record["valve_state"],
    })


# ── GET /api/iot/status ───────────────────────────────────────────────────────
@app.get("/api/iot/status")
def iot_status():
    """Retorna el ultimo estado del nodo (lee /state/{node_id}) y el override activo."""
    if not FIREBASE_URL:
        return jsonify({
            "ok": True,
            "node_id": None,
            "latest_telemetry": None,
            "active_override":  None,
            "note": "FIREBASE_URL no configurada",
        })
    try:
        states = _firebase_read("state") or {}
        latest = None
        node_id = None
        if states:
            node_id = next(iter(states))
            latest  = states[node_id]
            if not isinstance(latest, dict):
                latest = None
        override = _firebase_read("control/override")
        if override and not isinstance(override, dict):
            override = None
    except requests.RequestException as exc:
        return jsonify({"ok": False, "error": f"Firebase error: {exc}"}), 502

    return jsonify({
        "ok":               True,
        "node_id":          node_id,
        "latest_telemetry": latest,
        "active_override":  override,
    })


# ── GET /api/iot/history ──────────────────────────────────────────────────────
@app.get("/api/iot/history")
def iot_history():
    """
    Retorna el historial de telemetria de un nodo especifico (o el primero
    que encuentre si no se pasa node_id).

    Query params:
      node_id  (opcional) - nodo a consultar
      limit    (opcional) - maximo de registros (default 50, max 500)
    """
    try:
        limit  = min(int(request.args.get("limit", HISTORY_MAX_DEFAULT)),
                     HISTORY_MAX_LIMIT)
        wanted = request.args.get("node_id", "")

        nodes = _firebase_read("telemetry") or {}

        # Si pide un nodo especifico, usarlo
        if wanted and wanted in nodes:
            target = {wanted: nodes[wanted]}
        else:
            target = nodes

        history = []
        for nid, readings in target.items():
            if isinstance(readings, dict):
                for ts, record in readings.items():
                    if isinstance(record, dict) and "timestamp" in record:
                        history.append(record)

        history.sort(key=lambda r: r.get("timestamp", ""), reverse=True)
        return jsonify({
            "ok":       True,
            "count":    len(history),
            "history":  history[:limit],
        })
    except (ValueError, requests.RequestException) as exc:
        if isinstance(exc, requests.RequestException):
            return jsonify({"ok": False, "error": f"Firebase error: {exc}"}), 502
        return jsonify({"ok": False, "error": str(exc)}), 400


# ── GET /api/iot/nodes ────────────────────────────────────────────────────────
@app.get("/api/iot/nodes")
def iot_nodes():
    """Lista los nodos conocidos (con ultimo estado y cantidad de registros)."""
    if not FIREBASE_URL:
        return jsonify({"ok": True, "nodes": []})
    try:
        states   = _firebase_read("state")   or {}
        telemetry = _firebase_read("telemetry") or {}
        nodes = []
        all_node_ids = set(states.keys()) | set(telemetry.keys())
        for nid in all_node_ids:
            last = states.get(nid)
            count = len(telemetry.get(nid, {})) if isinstance(telemetry.get(nid), dict) else 0
            nodes.append({
                "node_id":           nid,
                "last_valve_state":  last.get("valve_state") if isinstance(last, dict) else None,
                "last_timestamp":    last.get("timestamp")   if isinstance(last, dict) else None,
                "telemetry_count":   count,
            })
        nodes.sort(key=lambda n: n.get("last_timestamp", ""), reverse=True)
        return jsonify({"ok": True, "count": len(nodes), "nodes": nodes})
    except requests.RequestException as exc:
        return jsonify({"ok": False, "error": f"Firebase error: {exc}"}), 502


# ── POST /api/telegram/webhook ────────────────────────────────────────────────
@app.post("/api/telegram/webhook")
def telegram_webhook():
    """
    Telegram envia aqui cada mensaje que recibe el bot.
    Comandos soportados:
      /regar  [segundos]  -> override command=1 (default 120 s)
      /detener            -> override command=0
      /estado             -> responde con el ultimo estado del nodo

    Para registrar el webhook:
      POST https://api.telegram.org/bot<TOKEN>/setWebhook
      Body: { "url": "https://tu-servidor.com/api/telegram/webhook" }
    """
    update = request.get_json(silent=True) or {}

    message = update.get("message") or update.get("edited_message") or {}
    chat_id = str(message.get("chat", {}).get("id", ""))
    text    = (message.get("text") or "").strip()

    if not chat_id or not text:
        return jsonify({"ok": True}), 200

    # Normalizar: primer token en minusculas para matching
    first_token = text.split()[0].lower() if text else ""
    args        = text.split()[1:]

    # ── /regar ────────────────────────────────────────────────────────────────
    if first_token == "/regar":
        duration = 120
        if args and args[0].isdigit():
            duration = max(10, min(int(args[0]), 3600))

        override_record = {
            "command":     1,
            "valve_state": "ON",
            "duration":    duration,
            "source":      f"telegram:{chat_id}",
            "issued_at":   _now_iso(),
            "active":      True,
        }
        try:
            _firebase_write("control/override", override_record)
            _telegram_reply(chat_id, f"Riego activado por *{duration} segundos*.")
        except requests.RequestException:
            _telegram_reply(chat_id, "Error al conectar con Firebase.")

    # ── /detener ──────────────────────────────────────────────────────────────
    elif first_token == "/detener":
        override_record = {
            "command":     0,
            "valve_state": "OFF",
            "duration":    1,
            "source":      f"telegram:{chat_id}",
            "issued_at":   _now_iso(),
            "active":      True,
        }
        try:
            _firebase_write("control/override", override_record)
            _telegram_reply(chat_id, "Riego detenido. Valvula cerrada.")
        except requests.RequestException:
            _telegram_reply(chat_id, "Error al conectar con Firebase.")

    # ── /estado ───────────────────────────────────────────────────────────────
    elif first_token == "/estado":
        try:
            states = _firebase_read("state") or {}
            latest = None
            node_id = None
            if states:
                node_id = next(iter(states))
                latest  = states[node_id]
            if latest and isinstance(latest, dict):
                msg = (
                    f"*Estado actual del nodo* (`{node_id}`)\n"
                    f"Humedad de suelo: {latest.get('soil_moisture', '?')}%\n"
                    f"Temperatura: {latest.get('air_temperature', '?')} C\n"
                    f"Humedad del aire: {latest.get('air_humidity', '?')}%\n"
                    f"Valvula: *{latest.get('valve_state', '?')}*\n"
                    f"Ultima lectura: {latest.get('timestamp', '?')}"
                )
            else:
                msg = "Sin datos del nodo todavia."
            _telegram_reply(chat_id, msg)
        except requests.RequestException:
            _telegram_reply(chat_id, "Error al leer Firebase.")

    # ── Comando no reconocido ─────────────────────────────────────────────────
    elif first_token.startswith("/"):
        _telegram_reply(
            chat_id,
            "Comandos disponibles:\n"
            "/regar [segundos] - abrir valvula (default 120 s)\n"
            "/detener - cerrar valvula\n"
            "/estado - ver ultima telemetria",
        )

    return jsonify({"ok": True}), 200


# ── Utilidades ────────────────────────────────────────────────────────────────
def _now_iso() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def _is_valid_iso_timestamp(s: str) -> bool:
    """Valida formato ISO 8601 basico (YYYY-MM-DDTHH:MM:SSZ)."""
    if not isinstance(s, str) or len(s) < 19:
        return False
    try:
        datetime.strptime(s[:19], "%Y-%m-%dT%H:%M:%S")
        return True
    except ValueError:
        return False


def _firebase_ts_key(timestamp: str) -> str:
    """Convierte un timestamp ISO a una key segura para Firebase (sin : ni .)."""
    return timestamp.replace(":", "-").replace(".", "-")


# ── Entry point ───────────────────────────────────────────────────────────────
if __name__ == "__main__":
    port  = int(os.getenv("PORT", 5000))
    debug = os.getenv("FLASK_DEBUG", "false").lower() == "true"
    log.info("Iniciando servidor en 0.0.0.0:%d (debug=%s)", port, debug)
    app.run(host="0.0.0.0", port=port, debug=debug)
