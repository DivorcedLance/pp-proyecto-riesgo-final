// ============================================================================
//  schema.ts -- Esquema de la base de datos de Convex
// ============================================================================
//  Tablas:
//    nodes       : registro de cada ESP32 (id, nombre, ubicacion, etc.)
//    telemetry   : lecturas individuales de sensores (append-only)
//    state       : ultima lectura conocida de cada nodo (cache)
//    commands    : override actual (1 solo activo por nodo)
//    schedules   : reglas recurrentes (cron-like)
//    events      : log de eventos importantes (cambios, alertas)
// ============================================================================

import { defineSchema, defineTable } from "convex/server";
import { v } from "convex/values";

export default defineSchema({
  // -----------------------------------------------------------------
  // nodes: registro de cada dispositivo ESP32
  // -----------------------------------------------------------------
  nodes: defineTable({
    node_id: v.string(),          // "ESP32_PARQUE_01"
    name: v.optional(v.string()),  // "Parque Central"
    location: v.optional(v.string()), // "San Juan de Miraflores"
    firmware: v.optional(v.string()),
    first_seen: v.number(),       // timestamp ms
    last_seen: v.number(),
    last_heartbeat: v.optional(v.number()),
    status: v.union(
      v.literal("online"),
      v.literal("offline"),
      v.literal("unknown")
    ),
    // Configuracion del dispositivo
    simulation_mode: v.optional(v.boolean()),  // false = sensores reales, true = datos simulados
  }).index("by_node_id", ["node_id"]),

  // -----------------------------------------------------------------
  // telemetry: lecturas individuales (append-only, TTL-friendly)
  // -----------------------------------------------------------------
  telemetry: defineTable({
    node_id: v.string(),
    timestamp: v.number(),         // epoch ms
    soil_moisture: v.number(),
    air_temperature: v.number(),
    air_humidity: v.number(),
    rain: v.number(),              // 0 = sin lluvia, 1 = lluvia detectada (sensor digital)
    hour_of_day: v.number(),
    month: v.number(),
    valve_decision: v.union(v.literal(0), v.literal(1)),
    source: v.string(),            // "edge_ai" | "override" | "schedule" | "heartbeat"
    firmware: v.optional(v.string()),
    received_at: v.number(),       // cuando llego al backend
  })
    .index("by_node", ["node_id", "timestamp"])
    .index("by_node_received", ["node_id", "received_at"]),

  // -----------------------------------------------------------------
  // state: ultima lectura conocida de cada nodo (cache rapido)
  // -----------------------------------------------------------------
  state: defineTable({
    node_id: v.string(),
    timestamp: v.number(),
    soil_moisture: v.number(),
    air_temperature: v.number(),
    air_humidity: v.number(),
    rain: v.number(),              // ultimo valor del sensor de lluvia (0 o 1)
    valve_state: v.union(v.literal(0), v.literal(1)),
    last_decision_source: v.string(),
    edge_signal: v.number(),
    updated_at: v.number(),
  }).index("by_node", ["node_id"]),

  // -----------------------------------------------------------------
  // commands: override activo (max 1 por nodo)
  // -----------------------------------------------------------------
  commands: defineTable({
    node_id: v.string(),
    active: v.boolean(),
    command: v.union(v.literal(0), v.literal(1)), // forzar OFF u ON
    source: v.string(),            // "manual" | "schedule"
    reason: v.optional(v.string()),
    until: v.optional(v.number()), // timestamp ms, null = indefinido
    created_at: v.number(),
    created_by: v.optional(v.string()),
  }).index("by_node", ["node_id"]),

    // -----------------------------------------------------------------
    // schedules: reglas recurrentes
    //   Un schedule tiene 1 o varios "triggers" (cada uno con dias/hora/duracion)
    //   Solo puede haber 1 schedule activo por nodo a la vez
    //   Cuando un schedule esta activo, la IA se desactiva
    // -----------------------------------------------------------------
    schedules: defineTable({
        node_id: v.string(),
        name: v.string(),
        enabled: v.boolean(),         // si esta activo
        // Cada trigger: { days: [0-6], hour: 0-23, minute: 0-59, duration_min: 1-60 }
        triggers: v.array(v.object({
            days: v.array(v.number()),
            hour: v.number(),
            minute: v.number(),
            duration_min: v.number(),
        })),
        // Mantener campos simples para compatibilidad hacia atras
        days: v.optional(v.array(v.number())),
        hour: v.optional(v.number()),
        minute: v.optional(v.number()),
        duration_min: v.optional(v.number()),
        created_at: v.number(),
    }).index("by_node", ["node_id"]),

  // -----------------------------------------------------------------
  // events: log de eventos importantes
  // -----------------------------------------------------------------
  events: defineTable({
    node_id: v.string(),
    type: v.string(),               // "override_set" | "schedule_triggered" | "node_offline" | ...
    message: v.string(),
    data: v.optional(v.any()),
    timestamp: v.number(),
  }).index("by_node_time", ["node_id", "timestamp"]),

  // -----------------------------------------------------------------
  // device_logs: log de bajo nivel del dispositivo
  //   Para que el frontend pueda ver en vivo las requests y errores del ESP32
  // -----------------------------------------------------------------
  device_logs: defineTable({
    node_id: v.string(),
    type: v.union(
      v.literal("request"),    // peticion HTTP saliente
      v.literal("response"),   // respuesta HTTP
      v.literal("error"),      // error
      v.literal("info"),       // info general
      v.literal("warn"),       // advertencia
    ),
    message: v.string(),
    data: v.optional(v.any()),     // JSON extra (status code, payload, etc.)
    timestamp: v.number(),
  })
    .index("by_node_time", ["node_id", "timestamp"])
    .index("by_type", ["type", "timestamp"]),
});
