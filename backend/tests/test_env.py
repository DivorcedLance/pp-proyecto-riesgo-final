"""
================================================================================
test_env.py  --  Verifica que el orquestador arranca con las variables del .env
================================================================================
Carga el .env del proyecto nuevo y comprueba via test_client (sin levantar
el server) que /health refleja correctamente:
  - firebase_enabled = true (porque FIREBASE_URL esta seteado)
  - telegram_enabled = false (porque TELEGRAM_BOT_TOKEN esta vacio)
================================================================================
"""

import os
import sys
from pathlib import Path

from dotenv import dotenv_values
import pytest

REPO_DIR = Path(__file__).resolve().parent.parent
ENV_FILE = REPO_DIR / ".env"


def test_env_file_exists():
    assert ENV_FILE.exists(), f".env faltante en {ENV_FILE}"


def test_env_firebase_url_set():
    cfg = dotenv_values(ENV_FILE)
    assert cfg.get("FIREBASE_URL"), "FIREBASE_URL no esta seteada en .env"
    assert cfg["FIREBASE_URL"].startswith("https://"), \
        f"FIREBASE_URL no es HTTPS: {cfg['FIREBASE_URL']}"


def test_env_port_is_5000():
    cfg = dotenv_values(ENV_FILE)
    assert cfg.get("PORT", "5000") == "5000", "PORT debe ser 5000"


@pytest.fixture(scope="module")
def _loaded_app():
    """Carga .env, exporta las variables al proceso y luego importa app.

    Usa importlib.reload() para forzar a `app` a releer las variables
    en caso de que otro modulo de test lo haya importado previamente
    con valores diferentes.
    """
    import importlib
    cfg = dotenv_values(ENV_FILE)
    for k, v in cfg.items():
        if v is not None:
            os.environ[k] = v

    if str(REPO_DIR) not in sys.path:
        sys.path.insert(0, str(REPO_DIR))

    # Quitar de sys.modules para forzar reimport
    sys.modules.pop("app", None)
    import app as app_module
    app_module.app.config["TESTING"] = True
    return app_module


@pytest.fixture
def client(_loaded_app):
    with _loaded_app.app.test_client() as c:
        yield c


def test_health_with_firebase(client):
    """Con FIREBASE_URL seteado, el health debe reflejar firebase_enabled=True."""
    r = client.get("/health")
    assert r.status_code == 200
    body = r.get_json()
    assert body["status"] == "ok"
    assert body["firebase_enabled"] is True, \
        f"Esperaba firebase_enabled=True, obtuvo {body['firebase_enabled']}"
    assert body["telegram_enabled"] is False, \
        f"Esperaba telegram_enabled=False, obtuvo {body['telegram_enabled']}"


def test_telemetry_with_firebase(client, monkeypatch):
    """La telemetria llega a un mock de Firebase sin errores."""
    import requests as real_requests
    captured = {}

    def make_fake_response():
        resp = real_requests.Response()
        resp.status_code = 200
        resp._content = b'{"name": "fake_key_xyz"}'
        return resp

    # app.py usa _firebase_request(method, ...) que llama a requests.request.
    # Por eso mockeamos requests.request (y tambien .post/.put por las dudas).
    def fake_request(method, url, **kwargs):
        if method.upper() == "POST":
            captured["url"] = url
        elif method.upper() == "PUT":
            captured["put_url"] = url
        return make_fake_response()

    def fake_post(*args, **kwargs):
        captured["url"] = args[0] if args else kwargs.get("url")
        return make_fake_response()

    def fake_put(*args, **kwargs):
        captured["put_url"] = args[0] if args else kwargs.get("url")
        return make_fake_response()

    monkeypatch.setattr("requests.request", fake_request)
    monkeypatch.setattr("requests.post",    fake_post)
    monkeypatch.setattr("requests.put",     fake_put)

    payload = {
        "soil_moisture":   25.4,
        "air_temperature": 28.1,
        "air_humidity":    55.0,
        "valve_decision":  1,
        "node_id":         "test_env_01",
    }
    r = client.post("/api/iot/telemetry", json=payload)
    assert r.status_code == 201
    body = r.get_json()
    assert body["ok"] is True
    assert body.get("node_id") == "test_env_01"
    assert body.get("firebase_key"), "Falta firebase_key en la respuesta"

    # Verificar la estructura jerarquica del MD:
    url = captured.get("url", "")
    assert url.startswith("https://si-grupo2"), \
        f"La URL no apunta a Firebase: {url}"
    assert "/telemetry/test_env_01/" in url, \
        f"La URL no sigue la estructura jerarquica del MD: {url}"
    put_url = captured.get("put_url", "")
    assert "/state/test_env_01.json" in put_url, \
        f"La URL no apunta a /state/{{node_id}}: {put_url}"
