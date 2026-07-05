/* =========================================================================
 *  dashboard.js  --  Dashboard HTML del Sistema de Riego Edge AI
 *  - Auto-refresh cada 5 s
 *  - Sparklines en los KPIs
 *  - Toasts en lugar de mensajes pegados
 *  - Mejor feedback visual
 * ========================================================================= */

const REFRESH_MS  = 5000;
const HISTORY_MAX = 20;
const SPARK_MAX   = 20;        // puntos en cada sparkline
const API_BASE    = "";
const FIREBASE_URL = document.body.dataset.firebaseUrl || "";

// ── Elementos del DOM ────────────────────────────────────────────────────
const elHero         = document.getElementById("hero");
const elHeroTitle    = document.getElementById("hero-title");
const elHeroSub      = document.getElementById("hero-sub");
const elHeroPill     = document.getElementById("hero-pill");

const elSoil   = document.getElementById("kpi-soil-value");
const elTemp   = document.getElementById("kpi-temp-value");
const elHum    = document.getElementById("kpi-hum-value");
const elEdge   = document.getElementById("kpi-edge-value");
const elSoilSub = document.getElementById("kpi-soil-sub");
const elTempSub = document.getElementById("kpi-temp-sub");
const elHumSub  = document.getElementById("kpi-hum-sub");
const elEdgeSub = document.getElementById("kpi-edge-sub");
const elSoilSpark = document.getElementById("kpi-soil-spark");
const elTempSpark = document.getElementById("kpi-temp-spark");
const elHumSpark  = document.getElementById("kpi-hum-spark");

const elConn       = document.getElementById("conn-indicator");
const elConnText   = document.getElementById("conn-text");
const elNodeBadge  = document.getElementById("node-badge");
const elLast       = document.getElementById("last-update");
const elHist       = document.getElementById("history-body");
const elHistCount  = document.getElementById("history-count");
const elOverrideMsg = document.getElementById("override-msg");
const elOverrideActive = document.getElementById("override-active");
const elOverrideStatus = document.getElementById("override-status");
const elBotStatus   = document.getElementById("bot-status");
const elBotTag      = document.getElementById("bot-status-tag");

// ── Estado: historial en memoria para sparklines ────────────────────────
const spark = { soil: [], temp: [], hum: [] };
function pushSpark(arr, v) {
    if (v == null || isNaN(v)) return;
    arr.push(v);
    if (arr.length > SPARK_MAX) arr.shift();
}
function renderSpark(svg, arr, max) {
    if (!arr.length) { svg.innerHTML = ""; return; }
    const lo = Math.min(...arr), hi = Math.max(...arr);
    const range = (hi - lo) || 1;
    const w = 100, h = 20;
    const pts = arr.map((v, i) => {
        const x = (i / Math.max(arr.length - 1, 1)) * w;
        const y = h - ((v - lo) / range) * h;
        return `${x.toFixed(1)},${y.toFixed(1)}`;
    });
    const last = arr[arr.length - 1];
    const dotX = w;
    const dotY = h - ((last - lo) / range) * h;
    svg.innerHTML =
        `<polyline points="${pts.join(" ")}" />` +
        `<circle cx="${dotX.toFixed(1)}" cy="${dotY.toFixed(1)}" r="1.6" fill="currentColor" />`;
}

// ── Helpers ──────────────────────────────────────────────────────────────
function setConn(online) {
    elConn.classList.toggle("online",  online);
    elConn.classList.toggle("offline", !online);
    elConnText.textContent = online ? "conectado" : "desconectado";
}

function fmt(v, digits = 1) {
    if (v === null || v === undefined || isNaN(v)) return "--";
    return Number(v).toFixed(digits);
}

function classifySoil(v) {
    if (v == null || isNaN(v)) return "esperando telemetria";
    if (v < 30) return "critico - regar";
    if (v > 60) return "optimo";
    return "bajo";
}

function classifyTemp(t) {
    if (t == null || isNaN(t)) return "";
    if (t < 10) return "frio";
    if (t > 30) return "calor";
    return "templado";
}

function safeText(s, fallback = "?") {
    if (s === null || s === undefined) return fallback;
    return String(s);
}

function timeAgo(iso) {
    if (!iso) return "";
    try {
        const t = new Date(iso);
        if (isNaN(t.getTime())) return "";
        const sec = Math.max(0, Math.floor((Date.now() - t.getTime()) / 1000));
        if (sec < 60)   return `hace ${sec}s`;
        if (sec < 3600) return `hace ${Math.floor(sec / 60)}m`;
        if (sec < 86400) return `hace ${Math.floor(sec / 3600)}h`;
        return `hace ${Math.floor(sec / 86400)}d`;
    } catch (e) { return ""; }
}

async function fetchJSON(url, opts = {}) {
    const r = await fetch(url, { cache: "no-store", ...opts });
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    return await r.json();
}

let toastTimer = null;
function showToast(msg, type = "ok") {
    const el = document.getElementById("toast");
    el.textContent = msg;
    el.className = `toast show ${type}`;
    el.hidden = false;
    if (toastTimer) clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
        el.classList.remove("show");
        setTimeout(() => { el.hidden = true; }, 400);
    }, 4000);
}

// ── Status del nodo ─────────────────────────────────────────────────────
async function refreshStatus() {
    try {
        const data = await fetchJSON(`${API_BASE}/api/iot/status`);
        setConn(true);

        const latest   = data.latest_telemetry || {};
        const override = data.active_override  || null;
        const nodeId   = data.node_id          || null;

        // Mostrar node_id en el badge
        if (nodeId) {
            elNodeBadge.textContent = `📡 ${nodeId}`;
            elNodeBadge.hidden = false;
            document.body.dataset.nodeId = nodeId;
        }

        const sm   = latest.soil_moisture;
        const temp = latest.air_temperature;
        const hum  = latest.air_humidity;
        const vd   = latest.valve_decision;

        // KPIs
        elSoil.textContent  = sm   != null ? `${fmt(sm)} %` : "--";
        elTemp.textContent  = temp != null ? `${fmt(temp)} °C` : "--";
        elHum.textContent   = hum  != null ? `${fmt(hum)} %` : "--";
        elEdge.textContent  = vd   === 1  ? "REGAR"  :
                              vd   === 0  ? "NO REGAR" : "--";
        elSoilSub.textContent = classifySoil(sm);
        elTempSub.textContent = classifyTemp(temp) || "telemetria reciente";
        elHumSub.textContent  = "sensor DHT22";
        elEdgeSub.textContent = "DT(8) · 147 nodos";

        pushSpark(spark.soil, sm);
        pushSpark(spark.temp, temp);
        pushSpark(spark.hum,  hum);
        renderSpark(elSoilSpark, spark.soil, 100);
        renderSpark(elTempSpark, spark.temp, 50);
        renderSpark(elHumSpark,  spark.hum,  100);

        // Hero
        if (vd === 1) {
            elHero.classList.add("on");
            elHeroPill.classList.remove("off");
            elHeroPill.classList.add("on");
            elHeroPill.textContent = "ON";
            elHeroTitle.textContent = "Regando activamente";
            elHeroSub.textContent = `Decisión del Edge AI · ${fmt(sm)}% humedad · ${fmt(temp)}°C`;
        } else if (vd === 0) {
            elHero.classList.remove("on");
            elHeroPill.classList.add("off");
            elHeroPill.classList.remove("on");
            elHeroPill.textContent = "OFF";
            elHeroTitle.textContent = "Valvula cerrada";
            elHeroSub.textContent = `Suelo ${fmt(sm)}% · Temp ${fmt(temp)}°C · ${timeAgo(latest.timestamp) || "sin actividad reciente"}`;
        } else {
            elHero.classList.remove("on");
            elHeroPill.classList.add("off");
            elHeroPill.classList.remove("on");
            elHeroPill.textContent = "--";
            elHeroTitle.textContent = "Sin telemetría";
            elHeroSub.textContent = "Esperando primera lectura del nodo ESP32...";
        }

        // Override
        if (override && override.active) {
            elOverrideActive.classList.add("active");
            elOverrideStatus.textContent = "activo";
            elOverrideStatus.className = "card-tag accent";
            elOverrideActive.innerHTML =
                `Override <b>${safeText(override.valve_state)}</b> ` +
                `por ${safeText(override.duration)} s · ` +
                `origen: <code>${safeText(override.source, "manual")}</code> ` +
                `· ${timeAgo(override.issued_at) || safeText(override.issued_at)}`;
        } else {
            elOverrideActive.classList.remove("active");
            elOverrideStatus.textContent = "inactivo";
            elOverrideStatus.className = "card-tag";
            elOverrideActive.innerHTML = "";
        }

        elLast.textContent = `Actualizado ${new Date().toLocaleTimeString()}` +
            (latest.timestamp ? ` · lectura ${timeAgo(latest.timestamp)}` : "");
    } catch (e) {
        setConn(false);
        elLast.textContent = `Sin conexión con el backend (${e.message})`;
    }
}

// ── Historial desde Firebase ─────────────────────────────────────────────
async function refreshHistory() {
    if (!FIREBASE_URL) {
        elHist.innerHTML = '<tr><td colspan="6" class="empty">FIREBASE_URL no configurada</td></tr>';
        elHistCount.textContent = "0 lecturas";
        return;
    }
    try {
        const r = await fetch(`${FIREBASE_URL}/telemetry.json?shallow=true`, { cache: "no-store" });
        if (!r.ok) throw new Error(`HTTP ${r.status}`);
        const nodes = await r.json();
        if (!nodes) {
            elHist.innerHTML = '<tr><td colspan="6" class="empty">Sin datos aún</td></tr>';
            elHistCount.textContent = "0 lecturas";
            return;
        }
        const firstNode = Object.values(nodes)[0];
        if (!firstNode) {
            elHist.innerHTML = '<tr><td colspan="6" class="empty">Sin datos aún</td></tr>';
            elHistCount.textContent = "0 lecturas";
            return;
        }
        const rows = Object.values(firstNode)
            .filter(r => r && typeof r === "object" && r.timestamp)
            .sort((a, b) => (b.timestamp || "").localeCompare(a.timestamp || ""))
            .slice(0, HISTORY_MAX);

        elHistCount.textContent = `${rows.length} lectura${rows.length === 1 ? "" : "s"}`;

        if (rows.length === 0) {
            elHist.innerHTML = '<tr><td colspan="6" class="empty">Sin datos aún</td></tr>';
            return;
        }
        elHist.innerHTML = rows.map(r => {
            const cls = r.valve_state === "ON"  ? "valve-on"  :
                        r.valve_state === "OFF" ? "valve-off" : "";
            const ts = (r.timestamp || "?").slice(11, 19);
            return `<tr>
                <td>${ts}</td>
                <td>${fmt(r.soil_moisture)}</td>
                <td>${fmt(r.air_temperature)}</td>
                <td>${fmt(r.air_humidity)}</td>
                <td class="${cls}">${safeText(r.valve_state, "?")}</td>
                <td>${safeText(r.source, "?")}</td>
            </tr>`;
        }).join("");
    } catch (e) {
        elHist.innerHTML = `<tr><td colspan="6" class="empty">Error Firebase: ${e.message}</td></tr>`;
    }
}

// ── Health (Telegram, etc.) ─────────────────────────────────────────────
async function refreshHealth() {
    try {
        const h = await fetchJSON(`${API_BASE}/health`);
        if (h.telegram_enabled) {
            elBotStatus.textContent = "Bot activo - comandos /regar, /detener, /estado";
            elBotStatus.style.color = "var(--green-soft)";
            elBotStatus.style.borderColor = "var(--green)";
            elBotTag.textContent = "activo";
            elBotTag.className = "card-tag accent";
        } else {
            elBotStatus.textContent = "Bot no configurado (sin TELEGRAM_BOT_TOKEN)";
            elBotStatus.style.color = "";
            elBotStatus.style.borderColor = "";
            elBotTag.textContent = "inactivo";
            elBotTag.className = "card-tag";
        }
    } catch (e) { /* ignore */ }
}

// ── Override ─────────────────────────────────────────────────────────────
let sending = false;
async function sendOverride(command) {
    if (sending) return;
    sending = true;
    const dur = Math.max(1, Math.min(3600, parseInt(document.getElementById("override-duration").value, 10) || 120));
    const btn = command === 1 ? document.getElementById("btn-override-on")
                               : document.getElementById("btn-override-off");
    const original = btn.textContent;
    btn.disabled = true;
    btn.textContent = "Enviando...";
    try {
        const r = await fetch(`${API_BASE}/api/iot/override`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ command, duration: dur, source: "dashboard" }),
        });
        const data = await r.json();
        if (r.ok && data.ok) {
            showToast(`Válvula ${data.state} (${dur} s)`, "ok");
        } else {
            showToast(`Error: ${data.error || `HTTP ${r.status}`}`, "error");
        }
    } catch (e) {
        showToast(`Error de red: ${e.message}`, "error");
    } finally {
        btn.disabled = false;
        btn.textContent = original;
        sending = false;
    }
    setTimeout(refreshStatus, 500);
}

document.getElementById("btn-override-on")
    .addEventListener("click", () => sendOverride(1));
document.getElementById("btn-override-off")
    .addEventListener("click", () => sendOverride(0));

// ── Loop principal ───────────────────────────────────────────────────────
async function tick() {
    await Promise.allSettled([refreshStatus(), refreshHealth(), refreshHistory()]);
}

tick();
setInterval(tick, REFRESH_MS);

// Re-renderizar sparklines al resize (responsive)
let resizeT;
window.addEventListener("resize", () => {
    clearTimeout(resizeT);
    resizeT = setTimeout(() => {
        renderSpark(elSoilSpark, spark.soil, 100);
        renderSpark(elTempSpark, spark.temp, 50);
        renderSpark(elHumSpark,  spark.hum,  100);
    }, 200);
});
