"use client";
import { useQuery } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card";
import { Badge } from "@/components/ui/badge";
import Link from "next/link";
import { useEffect, useState } from "react";
import {
  Activity, Cpu, Droplets, Thermometer, Wifi, ArrowRight,
  Zap, Sprout, Cloud, AlertTriangle, ChevronRight
} from "lucide-react";

export default function Dashboard() {
  const states = useQuery(api.queries.listStates);
  const stats = useQuery(api.queries.getStats);
  const nodes = useQuery(api.queries.listNodes);
  const events = useQuery(api.queries.listEvents, { limit: 10 });

  const [now, setNow] = useState("");
  useEffect(() => {
    const t = setInterval(() => {
      setNow(new Date().toLocaleTimeString("es-PE", { timeZone: "America/Lima", hour12: false }));
    }, 1000);
    return () => clearInterval(t);
  }, []);

  const online = stats?.online_nodes ?? 0;
  const totalNodes = stats?.total_nodes ?? 0;
  const valvesOn = stats?.valves_on ?? 0;

  const avgSoil = states && states.length > 0
    ? states.reduce((a, s) => a + s.soil_moisture, 0) / states.length : 0;
  const avgTemp = states && states.length > 0
    ? states.reduce((a, s) => a + s.air_temperature, 0) / states.length : 0;
  const minSoil = states && states.length > 0
    ? Math.min(...states.map(s => s.soil_moisture)) : 0;

  return (
    <div className="space-y-5 sm:space-y-6 animate-in">
      {/* Hero */}
      <Card className="relative overflow-hidden border-primary/20 bg-gradient-to-br from-primary/5 via-card to-card">
        <CardContent className="p-5 sm:p-8">
          <div className="flex items-start justify-between gap-4">
            <div className="flex-1 min-w-0">
              <div className="flex items-center gap-2 text-xs text-muted-foreground mb-3">
                <span className="font-mono tabular-nums">{now}</span>
                <span className="text-border">·</span>
                <span>America/Lima (UTC-5)</span>
              </div>
              <h1 className="text-2xl sm:text-3xl lg:text-4xl font-bold tracking-tight">
                ParqueRiego
              </h1>
              <p className="text-lg sm:text-xl text-muted-foreground font-medium mt-0.5">
                Cono Sur
              </p>
              <p className="text-muted-foreground mt-3 text-sm max-w-md leading-relaxed">
                Sistema de riego inteligente con{" "}
                <span className="font-semibold text-foreground">Edge AI</span> (DT-12,
                99.90% acc)
              </p>
            </div>
            <div className="flex flex-col items-center gap-2">
              <div className="flex h-14 w-14 sm:h-16 sm:w-16 items-center justify-center rounded-2xl bg-primary/10 border border-primary/20">
                <Sprout className="h-7 w-7 sm:h-8 sm:w-8 text-primary" />
              </div>
              <div className="text-center">
                <div className="text-2xl sm:text-3xl font-bold text-primary tabular-nums">
                  {online}
                </div>
                <div className="text-[10px] text-muted-foreground uppercase tracking-widest font-medium">
                  online
                </div>
              </div>
            </div>
          </div>
        </CardContent>
      </Card>

      {/* KPIs */}
      <div className="grid grid-cols-2 gap-3 sm:gap-4 lg:grid-cols-4">
        <Kpi
          title="Nodos online"
          value={`${online} / ${totalNodes}`}
          icon={<Wifi className="h-4 w-4" />}
          accent="green"
        />
        <Kpi
          title="Valvulas ON"
          value={String(valvesOn)}
          icon={<Zap className="h-4 w-4" />}
          accent={valvesOn > 0 ? "blue" : "muted"}
        />
        <Kpi
          title="Humedad suelo"
          value={states && states.length > 0 ? `${avgSoil.toFixed(1)}%` : "—"}
          icon={<Droplets className="h-4 w-4" />}
          accent={minSoil < 30 ? "red" : "green"}
        />
        <Kpi
          title="Temperatura"
          value={states && states.length > 0 ? `${avgTemp.toFixed(1)}°C` : "—"}
          icon={<Thermometer className="h-4 w-4" />}
          accent="amber"
        />
      </div>

      {/* Nodos */}
      <Card>
        <CardHeader className="pb-3">
          <CardTitle className="text-sm flex items-center justify-between">
            <span className="flex items-center gap-2">
              <Cpu className="h-4 w-4" /> Nodos
            </span>
            <Badge variant="secondary" className="font-mono">
              {totalNodes}
            </Badge>
          </CardTitle>
        </CardHeader>
        <CardContent className="p-0">
          {!nodes || nodes.length === 0 ? (
            <div className="px-5 py-12 text-center">
              <div className="mx-auto mb-4 flex h-12 w-12 items-center justify-center rounded-2xl bg-muted">
                <Cloud className="h-6 w-6 text-muted-foreground/50" />
              </div>
              <p className="text-sm font-medium text-foreground">Sin nodos aun</p>
              <p className="text-xs text-muted-foreground mt-1">
                Esperando primer POST /telemetry del ESP32
              </p>
            </div>
          ) : (
            <div className="divide-y divide-border">
              {nodes.map((n) => {
                const s = states?.find((st) => st.node_id === n.node_id);
                const isOnline = Date.now() - n.last_seen < 60000;
                const lowSoil = s && s.soil_moisture < 30;
                return (
                  <Link key={n._id} href={`/nodes/${encodeURIComponent(n.node_id)}`}>
                    <div className="flex items-center gap-3 px-5 py-3.5 transition-colors hover:bg-secondary/50 group">
                      <div
                        className={
                          "flex h-10 w-10 flex-shrink-0 items-center justify-center rounded-xl border transition-colors " +
                          (isOnline
                            ? "bg-primary/10 border-primary/20"
                            : "bg-muted border-border")
                        }
                      >
                        <Sprout
                          className={
                            "h-5 w-5 " +
                            (isOnline ? "text-primary" : "text-muted-foreground")
                          }
                        />
                      </div>
                      <div className="flex-1 min-w-0">
                        <div className="flex items-center gap-2 flex-wrap">
                          <span className="font-medium text-sm truncate">
                            {n.node_id}
                          </span>
                          <Badge
                            variant={isOnline ? "success" : "danger"}
                            className="text-[10px] px-1.5 py-0"
                          >
                            {isOnline ? "online" : "offline"}
                          </Badge>
                          {lowSoil && (
                            <Badge variant="warning" className="text-[10px] px-1.5 py-0 gap-1">
                              <AlertTriangle className="h-2.5 w-2.5" />
                              suelo bajo
                            </Badge>
                          )}
                        </div>
                        <div className="text-xs text-muted-foreground mt-0.5 truncate">
                          FW: <span className="font-mono">{n.firmware || "—"}</span>
                          {s && (
                            <>
                              {" · MOI "}
                              <span
                                className={
                                  "font-medium " +
                                  (s.soil_moisture < 30
                                    ? "text-red-500"
                                    : "text-foreground")
                                }
                              >
                                {s.soil_moisture.toFixed(1)}%
                              </span>
                              {" · "}
                              {s.air_temperature.toFixed(1)}°C
                            </>
                          )}
                        </div>
                      </div>
                      <ChevronRight className="h-4 w-4 text-muted-foreground/50 group-hover:text-foreground transition-colors flex-shrink-0" />
                    </div>
                  </Link>
                );
              })}
            </div>
          )}
        </CardContent>
      </Card>

      {/* Eventos */}
      {events && events.length > 0 && (
        <Card>
          <CardHeader className="pb-3">
            <CardTitle className="text-sm flex items-center gap-2">
              <Activity className="h-4 w-4" /> Eventos recientes
            </CardTitle>
          </CardHeader>
          <CardContent className="p-0">
            <div className="divide-y divide-border">
              {events.map((e) => (
                <div
                  key={e._id}
                  className="flex items-center gap-2 px-5 py-2.5 text-xs"
                >
                  <span className="font-mono text-[11px] tabular-nums text-muted-foreground whitespace-nowrap">
                    {new Date(e.timestamp).toLocaleTimeString("es-PE", {
                      timeZone: "America/Lima",
                      hour12: false,
                    })}
                  </span>
                  <span
                    className={
                      e.type === "schedule_triggered"
                        ? "text-blue-500"
                        : e.type === "schedule_activated"
                        ? "text-green-500"
                        : e.type === "schedule_deactivated"
                        ? "text-amber-500"
                        : "text-foreground"
                    }
                  >
                    {e.type}
                  </span>
                  <span className="truncate text-muted-foreground">{e.message}</span>
                  <span className="ml-auto text-[10px] text-muted-foreground whitespace-nowrap">
                    {e.node_id}
                  </span>
                </div>
              ))}
            </div>
          </CardContent>
        </Card>
      )}
    </div>
  );
}

function Kpi({
  title,
  value,
  icon,
  accent,
}: {
  title: string;
  value: string;
  icon: React.ReactNode;
  accent: "green" | "blue" | "red" | "amber" | "muted";
}) {
  const accentStyles = {
    green: {
      icon: "text-green-600 dark:text-green-400 bg-green-500/10 border-green-500/20",
      value: "text-green-600 dark:text-green-400",
    },
    blue: {
      icon: "text-blue-600 dark:text-blue-400 bg-blue-500/10 border-blue-500/20",
      value: "text-blue-600 dark:text-blue-400",
    },
    red: {
      icon: "text-red-600 dark:text-red-400 bg-red-500/10 border-red-500/20",
      value: "text-red-600 dark:text-red-400",
    },
    amber: {
      icon: "text-amber-600 dark:text-amber-400 bg-amber-500/10 border-amber-500/20",
      value: "text-amber-600 dark:text-amber-400",
    },
    muted: {
      icon: "text-muted-foreground bg-muted border-border",
      value: "text-foreground",
    },
  };
  const s = accentStyles[accent];

  return (
    <Card className="group">
      <CardContent className="p-3.5 sm:p-4">
        <div className="flex items-start justify-between mb-3">
          <span className="text-[11px] text-muted-foreground uppercase tracking-wider font-medium truncate max-w-[70%]">
            {title}
          </span>
          <div
            className={`flex h-7 w-7 flex-shrink-0 items-center justify-center rounded-lg border ${s.icon}`}
          >
            {icon}
          </div>
        </div>
        <div
          className={`text-xl sm:text-2xl font-bold tabular-nums whitespace-nowrap ${s.value}`}
        >
          {value}
        </div>
      </CardContent>
    </Card>
  );
}
