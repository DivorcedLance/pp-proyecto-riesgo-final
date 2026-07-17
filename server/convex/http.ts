// ============================================================================
//  http.ts -- HTTP router de Convex (endpoints para el ESP32)
// ============================================================================
//  Estructura requerida por Convex v1.x: un httpRouter() con rutas.
//  Equivale a un Express router. Las rutas son las URL que el ESP32 llama.
//
//  Endpoints:
//      POST /telemetry  - recibe lecturas del ESP32
//      POST /heartbeat  - keep-alive
//      GET  /commands   - lee el override activo (polling del ESP32)
//      GET  /schedules  - lista schedules
//      GET  /           - health check
// ============================================================================

import { httpRouter } from "convex/server";
import { httpAction } from "./_generated/server";
import { api } from "./_generated/api";

const http = httpRouter();

// -----------------------------------------------------------------------------
// POST /telemetry - recibe una lectura del ESP32
// -----------------------------------------------------------------------------
http.route({
    path: "/telemetry",
    method: "POST",
    handler: httpAction(async (ctx, request) => {
        const body = await request.json();
        const {
            node_id, soil_moisture, air_temperature, air_humidity,
            rain, hour_of_day, month, valve_decision, source, timestamp, firmware,
        } = body;

        if (!node_id || typeof soil_moisture !== "number") {
            return new Response("Invalid payload", { status: 400 });
        }

    const now = Date.now();
    // El ESP32 envia timestamp en formato ISO 8601 UTC con Z (e.g. "2026-07-05T19:35:22Z")
    // El backend lo guarda como timestamp unix en ms (UTC).
    const ts = typeof timestamp === "string"
        ? new Date(timestamp).getTime() || now
        : (typeof timestamp === "number" ? timestamp : now);

    // Valor por defecto para rain si no se envia (compatibilidad hacia atras)
    const rainValue = typeof rain === "number" ? rain : 0;

    // 1) Insertar en tabla telemetry
    await ctx.runMutation(api.mutations.insertTelemetry, {
        node_id, timestamp: ts,
        soil_moisture, air_temperature, air_humidity,
        rain: rainValue,
        hour_of_day, month,
        valve_decision, source,
        firmware, received_at: now,
    });

    // 2) Actualizar state (cache del ultimo valor)
    await ctx.runMutation(api.mutations.upsertState, {
        node_id, timestamp: ts,
        soil_moisture, air_temperature, air_humidity,
        rain: rainValue,
        valve_state: valve_decision,
        last_decision_source: source,
        edge_signal: valve_decision,
        updated_at: now,
    });

        // 3) Registrar/actualizar el nodo
        await ctx.runMutation(api.mutations.upsertNode, {
            node_id, firmware, last_seen: now, last_heartbeat: now,
        });

        return new Response(JSON.stringify({ ok: true, received_at: now }), {
            status: 201,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// POST /heartbeat - keep-alive
// -----------------------------------------------------------------------------
http.route({
    path: "/heartbeat",
    method: "POST",
    handler: httpAction(async (ctx, request) => {
        const body = await request.json();
        const { node_id, firmware, valve_state, uptime_s } = body;

        if (!node_id) {
            return new Response("Invalid payload", { status: 400 });
        }

        const now = Date.now();
        await ctx.runMutation(api.mutations.upsertNode, {
            node_id, firmware, last_seen: now, last_heartbeat: now,
        });
        if (valve_state !== undefined) {
            await ctx.runMutation(api.mutations.updateValveState, {
                node_id, valve_state, updated_at: now,
            });
        }

        return new Response(JSON.stringify({ ok: true }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// GET /commands - lee el override activo
// -----------------------------------------------------------------------------
http.route({
    path: "/commands",
    method: "GET",
    handler: httpAction(async (ctx, request) => {
        const url = new URL(request.url);
        const node_id = url.searchParams.get("node_id");
        if (!node_id) {
            return new Response("Missing node_id", { status: 400 });
        }

        const cmd = await ctx.runQuery(api.queries.getActiveCommand, { node_id });
        if (!cmd) {
            return new Response(JSON.stringify({ active: false }), {
                status: 200,
                headers: { "Content-Type": "application/json" },
            });
        }
        return new Response(JSON.stringify({
            active: cmd.active,
            command: cmd.command,
            source: cmd.source,
            until: cmd.until ? new Date(cmd.until).toISOString() : null,
        }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// GET /schedules - lista schedules (para el ESP32 y para el frontend)
// -----------------------------------------------------------------------------
http.route({
    path: "/schedules",
    method: "GET",
    handler: httpAction(async (ctx, request) => {
        const url = new URL(request.url);
        const node_id = url.searchParams.get("node_id");
        if (!node_id) {
            return new Response("Missing node_id", { status: 400 });
        }
        const list = await ctx.runQuery(api.queries.listSchedules, { node_id });
        return new Response(JSON.stringify(list), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// POST /schedules-sync - el ESP32 descarga y sincroniza sus schedules
// El ESP32 manda un POST con su lista actual y recibe la lista "canonical" de Convex
// -----------------------------------------------------------------------------
http.route({
    path: "/schedules-sync",
    method: "POST",
    handler: httpAction(async (ctx, request) => {
        const body = await request.json();
        const { node_id } = body;
        if (!node_id) {
            return new Response("Missing node_id", { status: 400 });
        }
        // Devuelve la lista canonical desde Convex
        const list = await ctx.runQuery(api.queries.listSchedules, { node_id });
        return new Response(JSON.stringify({ schedules: list }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// POST /schedule-event - el ESP32 reporta cuando un schedule se ejecutó
// -----------------------------------------------------------------------------
http.route({
    path: "/schedule-event",
    method: "POST",
    handler: httpAction(async (ctx, request) => {
        const body = await request.json();
        const { node_id, schedule_id, schedule_name, duration_sec } = body;
        if (!node_id || !schedule_id) {
            return new Response("Missing fields", { status: 400 });
        }
        await ctx.runMutation(api.mutations.logEvent, {
            node_id,
            type: "schedule_triggered",
            message: `Schedule '${schedule_name || "?"}' ejecutado (${duration_sec}s)`,
            data: { schedule_id, duration_sec },
        });
        return new Response(JSON.stringify({ ok: true }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// GET / - health check
// -----------------------------------------------------------------------------
http.route({
    path: "/",
    method: "GET",
    handler: httpAction(async () => {
        return new Response(JSON.stringify({
            status: "ok",
            service: "parque-riego-convex",
            timestamp: new Date().toISOString(),
        }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// GET /device-config - el ESP32 consulta su configuracion (incluye simulation_mode)
// -----------------------------------------------------------------------------
http.route({
    path: "/device-config",
    method: "GET",
    handler: httpAction(async (ctx, request) => {
        const url = new URL(request.url);
        const node_id = url.searchParams.get("node_id");
        if (!node_id) {
            return new Response("Missing node_id", { status: 400 });
        }
        const config = await ctx.runQuery(api.queries.getDeviceConfig, { node_id });
        if (!config) {
            return new Response(JSON.stringify({
                node_id,
                simulation_mode: false,
                firmware: "",
                last_seen: 0,
            }), {
                status: 200,
                headers: { "Content-Type": "application/json" },
            });
        }
        return new Response(JSON.stringify(config), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

// -----------------------------------------------------------------------------
// POST /logs - el ESP32 envia logs al backend
//   Body: { logs: [{ node_id, type, message, data, timestamp }] }
// -----------------------------------------------------------------------------
http.route({
    path: "/logs",
    method: "POST",
    handler: httpAction(async (ctx, request) => {
        const body = await request.json();
        const { logs } = body;
        if (!Array.isArray(logs) || logs.length === 0) {
            return new Response("Missing logs array", { status: 400 });
        }
        // Limitar a 50 logs por peticion
        const batch = logs.slice(0, 50);
        await ctx.runMutation(api.mutations.insertDeviceLogs, { logs: batch });
        return new Response(JSON.stringify({ ok: true, count: batch.length }), {
            status: 200,
            headers: { "Content-Type": "application/json" },
        });
    }),
});

export default http;
