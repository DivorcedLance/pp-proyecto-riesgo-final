// ============================================================================
//  mutations.ts -- Mutaciones de Convex (escrituras)
// ============================================================================

import { mutation } from "./_generated/server";
import { v } from "convex/values";

// Insertar una lectura de telemetria
export const insertTelemetry = mutation({
    args: {
        node_id: v.string(),
        timestamp: v.number(),
        soil_moisture: v.number(),
        air_temperature: v.number(),
        air_humidity: v.number(),
        rain: v.number(),
        hour_of_day: v.number(),
        month: v.number(),
        valve_decision: v.union(v.literal(0), v.literal(1)),
        source: v.string(),
        firmware: v.optional(v.string()),
        received_at: v.number(),
    },
    handler: async (ctx, args) => {
        return await ctx.db.insert("telemetry", args);
    },
});

// Actualizar o crear el state (ultimo valor conocido) de un nodo
export const upsertState = mutation({
    args: {
        node_id: v.string(),
        timestamp: v.number(),
        soil_moisture: v.number(),
        air_temperature: v.number(),
        air_humidity: v.number(),
        rain: v.number(),
        valve_state: v.union(v.literal(0), v.literal(1)),
        last_decision_source: v.string(),
        edge_signal: v.number(),
        updated_at: v.number(),
    },
    handler: async (ctx, args) => {
        const existing = await ctx.db
            .query("state")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .first();
        if (existing) {
            await ctx.db.patch(existing._id, args);
        } else {
            await ctx.db.insert("state", args);
        }
    },
});

// Actualizar solo el estado del valve (heartbeat)
export const updateValveState = mutation({
    args: {
        node_id: v.string(),
        valve_state: v.union(v.literal(0), v.literal(1)),
        updated_at: v.number(),
    },
    handler: async (ctx, args) => {
        const existing = await ctx.db
            .query("state")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .first();
        if (existing) {
            await ctx.db.patch(existing._id, {
                valve_state: args.valve_state,
                updated_at: args.updated_at,
            });
        }
    },
});

// Registrar/actualizar un nodo
export const upsertNode = mutation({
    args: {
        node_id: v.string(),
        firmware: v.optional(v.string()),
        last_seen: v.number(),
        last_heartbeat: v.number(),
    },
    handler: async (ctx, args) => {
        const existing = await ctx.db
            .query("nodes")
            .withIndex("by_node_id", (q) => q.eq("node_id", args.node_id))
            .first();
        if (existing) {
            await ctx.db.patch(existing._id, {
                firmware: args.firmware,
                last_seen: args.last_seen,
                last_heartbeat: args.last_heartbeat,
                status: "online",
            });
        } else {
            await ctx.db.insert("nodes", {
                node_id: args.node_id,
                first_seen: args.last_seen,
                last_seen: args.last_seen,
                last_heartbeat: args.last_heartbeat,
                firmware: args.firmware,
                status: "online",
            });
            // Crear state vacio
            await ctx.db.insert("state", {
                node_id: args.node_id,
                timestamp: args.last_seen,
                soil_moisture: 0,
                air_temperature: 0,
                air_humidity: 0,
                rain: 0,
                valve_state: 0,
                last_decision_source: "unknown",
                edge_signal: 0,
                updated_at: args.last_seen,
            });
        }
    },
});

// Setear un override (manual o schedule)
export const setCommand = mutation({
    args: {
        node_id: v.string(),
        active: v.boolean(),
        command: v.union(v.literal(0), v.literal(1)),
        source: v.string(),
        reason: v.optional(v.string()),
        until: v.optional(v.number()),
        created_by: v.optional(v.string()),
    },
    handler: async (ctx, args) => {
        // Eliminar comandos previos del mismo nodo
        const existing = await ctx.db
            .query("commands")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .collect();
        for (const c of existing) {
            await ctx.db.delete(c._id);
        }
        return await ctx.db.insert("commands", {
            ...args,
            created_at: Date.now(),
        });
    },
});

// Eliminar el override activo
export const clearCommand = mutation({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        const existing = await ctx.db
            .query("commands")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .collect();
        for (const c of existing) {
            await ctx.db.delete(c._id);
        }
    },
});

// Crear un schedule con multiples triggers
export const createSchedule = mutation({
    args: {
        node_id: v.string(),
        name: v.string(),
        enabled: v.optional(v.boolean()),
        triggers: v.optional(v.array(v.object({
            days: v.array(v.number()),
            hour: v.number(),
            minute: v.number(),
            duration_min: v.number(),
        }))),
        // Compatibilidad: campos simples
        days: v.optional(v.array(v.number())),
        hour: v.optional(v.number()),
        minute: v.optional(v.number()),
        duration_min: v.optional(v.number()),
    },
    handler: async (ctx, args) => {
        // Si se crea como enabled=true, desactivar los demas
        if (args.enabled) {
            const others = await ctx.db
                .query("schedules")
                .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
                .collect();
            for (const o of others) {
                if (o.enabled) {
                    await ctx.db.patch(o._id, { enabled: false });
                }
            }
        }
        return await ctx.db.insert("schedules", {
            node_id: args.node_id,
            name: args.name,
            enabled: args.enabled ?? false,
            triggers: args.triggers ?? [],
            created_at: Date.now(),
        });
    },
});

// Actualizar un schedule completo
export const updateSchedule = mutation({
    args: {
        id: v.id("schedules"),
        name: v.optional(v.string()),
        triggers: v.optional(v.array(v.object({
            days: v.array(v.number()),
            hour: v.number(),
            minute: v.number(),
            duration_min: v.number(),
        }))),
    },
    handler: async (ctx, args) => {
        const patch: any = {};
        if (args.name !== undefined) patch.name = args.name;
        if (args.triggers !== undefined) patch.triggers = args.triggers;
        await ctx.db.patch(args.id, patch);
    },
});

// Activar un schedule (desactiva los demas del mismo nodo)
export const setActiveSchedule = mutation({
    args: {
        id: v.id("schedules"),
        active: v.boolean(),
    },
    handler: async (ctx, args) => {
        const sched = await ctx.db.get(args.id);
        if (!sched) throw new Error("Schedule no encontrado");

        if (args.active) {
            // Desactivar todos los demas del mismo nodo
            const others = await ctx.db
                .query("schedules")
                .withIndex("by_node", (q) => q.eq("node_id", sched.node_id))
                .collect();
            for (const o of others) {
                if (o._id !== args.id && o.enabled) {
                    await ctx.db.patch(o._id, { enabled: false });
                }
            }
        }
        await ctx.db.patch(args.id, { enabled: args.active });

        // Log del evento
        await ctx.db.insert("events", {
            node_id: sched.node_id,
            type: args.active ? "schedule_activated" : "schedule_deactivated",
            message: `Schedule '${sched.name}' ${args.active ? "activado" : "desactivado"}`,
            data: { schedule_id: args.id },
            timestamp: Date.now(),
        });

        return { ok: true };
    },
});

// Toggle / eliminar schedule
export const deleteSchedule = mutation({
    args: { id: v.id("schedules") },
    handler: async (ctx, args) => {
        await ctx.db.delete(args.id);
    },
});

// Log de eventos
export const logEvent = mutation({
    args: {
        node_id: v.string(),
        type: v.string(),
        message: v.string(),
        data: v.optional(v.any()),
    },
    handler: async (ctx, args) => {
        return await ctx.db.insert("events", {
            ...args,
            timestamp: Date.now(),
        });
    },
});

// ============================================================================
//  DEVICE CONFIG (modo de operacion del ESP32)
// ============================================================================

// Activar/desactivar modo simulacion (si false, el ESP32 lee sensores reales)
export const setSimulationMode = mutation({
    args: {
        node_id: v.string(),
        enabled: v.boolean(),
    },
    handler: async (ctx, args) => {
        const existing = await ctx.db
            .query("nodes")
            .withIndex("by_node_id", (q) => q.eq("node_id", args.node_id))
            .first();
        if (!existing) throw new Error("Nodo no encontrado");
        await ctx.db.patch(existing._id, { simulation_mode: args.enabled });

        await ctx.db.insert("events", {
            node_id: args.node_id,
            type: args.enabled ? "simulation_enabled" : "simulation_disabled",
            message: `Modo ${args.enabled ? "simulacion" : "sensores reales"} activado desde web`,
            data: { simulation_mode: args.enabled },
            timestamp: Date.now(),
        });

        return { ok: true };
    },
});

// Insertar un log del dispositivo (llamado por el ESP32 via HTTP / POST /logs)
export const insertDeviceLog = mutation({
    args: {
        node_id: v.string(),
        type: v.union(
            v.literal("request"),
            v.literal("response"),
            v.literal("error"),
            v.literal("info"),
            v.literal("warn"),
        ),
        message: v.string(),
        data: v.optional(v.any()),
        timestamp: v.number(),
    },
    handler: async (ctx, args) => {
        return await ctx.db.insert("device_logs", args);
    },
});

// Insertar varios logs en una sola mutacion (batch)
export const insertDeviceLogs = mutation({
    args: {
        logs: v.array(v.object({
            node_id: v.string(),
            type: v.union(
                v.literal("request"),
                v.literal("response"),
                v.literal("error"),
                v.literal("info"),
                v.literal("warn"),
            ),
            message: v.string(),
            data: v.optional(v.any()),
            timestamp: v.number(),
        })),
    },
    handler: async (ctx, args) => {
        let count = 0;
        for (const log of args.logs) {
            await ctx.db.insert("device_logs", log);
            count++;
        }
        return { ok: true, count };
    },
});

// ============================================================================
//  MUTATIONS DE LIMPIEZA (solo para dev/debug)
// ============================================================================

// Elimina TODOS los registros de una tabla
async function truncateTable(ctx: any, table: string) {
    let deleted = 0;
    let hasMore = true;
    while (hasMore) {
        const docs = await ctx.db.query(table).take(200);
        if (docs.length === 0) {
            hasMore = false;
            break;
        }
        for (const doc of docs) {
            await ctx.db.delete(doc._id);
            deleted++;
        }
        if (docs.length < 200) hasMore = false;
    }
    return deleted;
}

// Truncar todas las tablas (util para empezar de cero)
export const truncateAll = mutation({
    args: {},
    handler: async (ctx) => {
        const tables = ["telemetry", "state", "nodes", "commands", "schedules", "events", "device_logs"];
        const counts: Record<string, number> = {};
        for (const t of tables) {
            counts[t] = await truncateTable(ctx, t);
        }
        return { ok: true, deleted: counts };
    },
});

// Truncar solo una tabla
export const truncateTableM = mutation({
    args: { table: v.string() },
    handler: async (ctx, args) => {
        const allowed = ["telemetry", "state", "nodes", "commands", "schedules", "events", "device_logs"];
        if (!allowed.includes(args.table)) {
            throw new Error("Tabla no permitida");
        }
        const deleted = await truncateTable(ctx, args.table);
        return { ok: true, deleted };
    },
});
