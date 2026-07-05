"""
================================================================================
test_app.py  --  Tests del orquestador Flask (app.py) con vars de entorno vacias
================================================================================
Usa test_client de Flask (sin levantar el server) para verificar:
  - /health
  - POST /api/iot/telemetry (casos validos e invalidos)
  - POST /api/iot/override (casos validos e invalidos)
  - GET  /api/iot/status
  - GET  /api/iot/history
  - GET  /api/iot/nodes
  - POST /api/telegram/webhook (todos los comandos)
  - GET  / (dashboard HTML)
================================================================================
"""

import os
import sys
from unittest import mock

import pytest

REPO_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


# ── Setup: limpiar vars ANTES de cualquier import de app ─────────────────────
for _k in ("FIREBASE_URL", "TELEGRAM_BOT_TOKEN", "TELEGRAM_CHAT_ID"):
    os.environ.pop(_k, None)
os.environ["FIREBASE_URL"]      = ""
os.environ["TELEGRAM_BOT_TOKEN"] = ""
os.environ["TELEGRAM_CHAT_ID"]   = ""


def _fake_firebase(*args, **kwargs):
    resp = mock.MagicMock()
    resp.status_code = 200
    resp.json.return_value = {"name": "fake_key_123"}
    resp.raise_for_status = lambda: None
    return resp


@pytest.fixture(autouse=True)
def _patch_requests(monkeypatch):
    monkeypatch.setattr("requests.put",   _fake_firebase)
    monkeypatch.setattr("requests.post",  _fake_firebase)
    monkeypatch.setattr("requests.get",   _fake_firebase)


@pytest.fixture
def client():
    sys.path.insert(0, REPO_DIR)
    import app as app_module
    app_module.app.config["TESTING"] = True
    with app_module.app.test_client() as c:
        yield c


# ── /health ──────────────────────────────────────────────────────────────────
def test_health(client):
    r = client.get("/health")
    assert r.status_code == 200
    body = r.get_json()
    assert body["status"] == "ok"
    assert "timestamp" in body
    assert body["firebase_enabled"] is False
    assert body["telegram_enabled"] is False
    assert body["version"] == "1.0.0"


# ── telemetry ────────────────────────────────────────────────────────────────
def test_telemetry_valid(client):
    payload = {
        "soil_moisture":   25.4,
        "air_temperature": 28.1,
        "air_humidity":    55.0,
        "valve_decision":  1,
        "node_id":         "test_node_01",
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 201
    body = r.get_json()
    assert body["ok"] is True
    assert body["node_id"] == "test_node_01"


def test_telemetry_default_node_id(client):
    """Si no se manda node_id, usa el default."""
    payload = {
        "soil_moisture":   25.0,
        "air_temperature": 22.0,
        "air_humidity":    50.0,
        "valve_decision":  0,
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 201
    assert r.get_json()["node_id"] == "esp32_nodo_1"


def test_telemetry_missing_fields(client):
    r = client.post("/api/iot/telemetry", json={"soil_moisture": 30.0})
    assert r.status_code == 400
    body = r.get_json()
    assert body["ok"] is False
    assert "Faltan campos" in body["error"]


def test_telemetry_invalid_valve(client):
    r = client.post("/api/iot/telemetry", json={
        "soil_moisture": 30, "air_temperature": 25, "air_humidity": 50, "valve_decision": 5
    })
    assert r.status_code == 400


def test_telemetry_out_of_range(client):
    """Sensores fuera de rango fisico deben rechazarse."""
    payload = {
        "soil_moisture":   150.0,   # fuera de [0, 100]
        "air_temperature": 25.0,
        "air_humidity":    50.0,
        "valve_decision":  1,
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 400
    body = r.get_json()
    assert "fuera de rango" in body["error"]


def test_telemetry_invalid_node_id(client):
    """node_id con caracteres raros debe rechazarse (defensa contra path traversal)."""
    payload = {
        "soil_moisture":   25.0,
        "air_temperature": 25.0,
        "air_humidity":    50.0,
        "valve_decision":  1,
        "node_id":         "../etc/passwd",
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 400
    assert "node_id" in r.get_json()["error"].lower()


def test_telemetry_negative_temp(client):
    """Temperatura negativa valida (clima frio)."""
    payload = {
        "soil_moisture":   30.0,
        "air_temperature": -10.0,
        "air_humidity":    80.0,
        "valve_decision":  0,
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 201


# ── override ─────────────────────────────────────────────────────────────────
def test_override_on(client):
    r = client.post("/api/iot/override", json={"command": 1, "duration": 120})
    assert r.status_code == 200
    body = r.get_json()
    assert body["ok"] is True
    assert body["state"] == "ON"


def test_override_off(client):
    r = client.post("/api/iot/override", json={"command": 0, "duration": 1})
    assert r.status_code == 200
    body = r.get_json()
    assert body["state"] == "OFF"


def test_override_invalid_command(client):
    r = client.post("/api/iot/override", json={"command": 7})
    assert r.status_code == 400


def test_override_invalid_duration(client):
    r = client.post("/api/iot/override", json={"command": 1, "duration": 9999})
    assert r.status_code == 400


def test_override_non_int_duration(client):
    r = client.post("/api/iot/override", json={"command": 1, "duration": "abc"})
    assert r.status_code == 400


# ── status ───────────────────────────────────────────────────────────────────
def test_status(client):
    r = client.get("/api/iot/status")
    assert r.status_code == 200
    body = r.get_json()
    assert body["ok"] is True


# ── history ──────────────────────────────────────────────────────────────────
def test_history_empty(client):
    r = client.get("/api/iot/history")
    assert r.status_code == 200
    body = r.get_json()
    assert body["ok"] is True
    assert "history" in body
    assert isinstance(body["history"], list)


def test_history_with_limit(client):
    r = client.get("/api/iot/history?limit=10")
    assert r.status_code == 200


def test_history_with_node_id(client):
    r = client.get("/api/iot/history?node_id=parque_01")
    assert r.status_code == 200


def test_history_invalid_limit(client):
    r = client.get("/api/iot/history?limit=abc")
    assert r.status_code == 400


# ── nodes ────────────────────────────────────────────────────────────────────
def test_nodes_empty(client):
    r = client.get("/api/iot/nodes")
    assert r.status_code == 200
    body = r.get_json()
    assert body["ok"] is True
    assert isinstance(body["nodes"], list)


# ── telegram ─────────────────────────────────────────────────────────────────
def test_telegram_regar(client):
    update = {
        "message": {
            "chat": {"id": 12345},
            "text": "/regar 60"
        }
    }
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200
    assert r.get_json()["ok"] is True


def test_telegram_regar_default(client):
    """Sin segundos, usa 120 por default."""
    update = {"message": {"chat": {"id": 1}, "text": "/regar"}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_regar_clamp(client):
    """Segundos fuera de rango se clampean a [10, 3600]."""
    update = {"message": {"chat": {"id": 1}, "text": "/regar 99999"}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_detener(client):
    update = {"message": {"chat": {"id": 12345}, "text": "/detener"}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_estado(client):
    update = {"message": {"chat": {"id": 12345}, "text": "/estado"}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_unknown_command(client):
    update = {"message": {"chat": {"id": 12345}, "text": "/hola"}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_no_text(client):
    """Mensaje sin texto no rompe el webhook."""
    update = {"message": {"chat": {"id": 12345}}}
    r = client.post("/api/telegram/webhook", json=update)
    assert r.status_code == 200


def test_telegram_empty_update(client):
    r = client.post("/api/telegram/webhook", json={})
    assert r.status_code == 200


# ── dashboard HTML ───────────────────────────────────────────────────────────
def test_dashboard_index(client):
    r = client.get("/")
    assert r.status_code == 200
    body = r.get_data(as_text=True)
    assert "Sistema de Riego" in body or "Edge AI" in body
    assert "dashboard.js" in body
    assert "style.css" in body


def test_dashboard_injects_firebase_url(client):
    r = client.get("/")
    assert r.status_code == 200
    body = r.get_data(as_text=True)
    assert "data-firebase-url" in body
