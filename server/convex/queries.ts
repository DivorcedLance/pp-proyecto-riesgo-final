// ============================================================================
//  queries.ts -- Queries de Convex (lecturas)
// ============================================================================

import { query } from "./_generated/server";
import { v } from "convex/values";

// Listar todos los nodos
export const listNodes = query({
    args: {},
    handler: async (ctx) => {
        return await ctx.db.query("nodes").collect();
    },
});

// Obtener un nodo por node_id
export const getNode = query({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        return await ctx.db
            .query("nodes")
            .withIndex("by_node_id", (q) => q.eq("node_id", args.node_id))
            .first();
    },
});

// Obtener el state actual de un nodo
export const getState = query({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        return await ctx.db
            .query("state")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .first();
    },
});

// Obtener todos los states
export const listStates = query({
    args: {},
    handler: async (ctx) => {
        return await ctx.db.query("state").collect();
    },
});

// Obtener la telemetria reciente de un nodo
export const getRecentTelemetry = query({
    args: {
        limit: v.optional(v.number()),
    },
    handler: async (ctx, args) => {
        const limit = args.limit ?? 100;
        // Trae las ultimas N lecturas (de cualquier nodo)
        // El cliente filtra por node_id
        return await ctx.db
            .query("telemetry")
            .order("desc")
            .take(limit);
    },
});

// Obtener el comando activo de un nodo
export const getActiveCommand = query({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        const cmds = await ctx.db
            .query("commands")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .collect();
        if (cmds.length === 0) return null;
        const cmd = cmds[0];
        if (!cmd.active) return null;
        if (cmd.until && cmd.until < Date.now()) return null;
        return cmd;
    },
});

// Listar schedules
export const listSchedules = query({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        return await ctx.db
            .query("schedules")
            .withIndex("by_node", (q) => q.eq("node_id", args.node_id))
            .collect();
    },
});

// Listar eventos recientes (sin filtro de nodo)
export const listEvents = query({
    args: { limit: v.optional(v.number()) },
    handler: async (ctx, args) => {
        const limit = args.limit ?? 50;
        return await ctx.db.query("events").order("desc").take(limit);
    },
});

// Listar eventos de un nodo especifico
export const listEventsByNode = query({
    args: { node_id: v.string(), limit: v.optional(v.number()) },
    handler: async (ctx, args) => {
        const limit = args.limit ?? 50;
        return await ctx.db
            .query("events")
            .withIndex("by_node_time", (q) => q.eq("node_id", args.node_id))
            .order("desc")
            .take(limit);
    },
});

// Estadisticas: cuantos nodos online
export const getStats = query({
    args: {},
    handler: async (ctx) => {
        const nodes = await ctx.db.query("nodes").collect();
        const states = await ctx.db.query("state").collect();
        const online = nodes.filter((n) => {
            return Date.now() - n.last_seen < 60000;  // < 60s
        });
        return {
            total_nodes: nodes.length,
            online_nodes: online.length,
            offline_nodes: nodes.length - online.length,
            total_states: states.length,
            valves_on: states.filter((s) => s.valve_state === 1).length,
        };
    },
});

// ============================================================================
//  DEVICE CONFIG (modo simulacion, configuracion del dispositivo)
// ============================================================================

// Obtener la configuracion del dispositivo (incluye simulation_mode)
export const getDeviceConfig = query({
    args: { node_id: v.string() },
    handler: async (ctx, args) => {
        const node = await ctx.db
            .query("nodes")
            .withIndex("by_node_id", (q) => q.eq("node_id", args.node_id))
            .first();
        if (!node) return null;
        return {
            node_id: node.node_id,
            firmware: node.firmware ?? "",
            simulation_mode: node.simulation_mode ?? false,
            last_seen: node.last_seen,
            last_heartbeat: node.last_heartbeat ?? 0,
        };
    },
});

// Obtener los ultimos logs del dispositivo
export const getDeviceLogs = query({
    args: {
        node_id: v.string(),
        limit: v.optional(v.number()),
        type: v.optional(v.string()),   // filtro opcional por tipo
    },
    handler: async (ctx, args) => {
        const limit = args.limit ?? 50;
        let q = ctx.db
            .query("device_logs")
            .withIndex("by_node_time", (qq) => qq.eq("node_id", args.node_id))
            .order("desc");
        const logs = await q.take(limit);
        if (args.type) {
            return logs.filter((l) => l.type === args.type);
        }
        return logs;
    },
});
