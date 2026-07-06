"use client";
import { useQuery } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card";
import Link from "next/link";
import { useEffect, useState } from "react";
import {
  Activity, Cpu, Droplets, Thermometer, Wifi, ArrowRight,
  Zap, Sprout, Cloud, AlertTriangle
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
    <div className="space-y-6">
      {/* Hero - sin degradados */}
      <div className="border border-border bg-card rounded-2xl p-8">
        <div className="flex items-center justify-between flex-wrap gap-4">
          <div>
            <div className="flex items-center gap-2 text-xs text-muted-foreground mb-2">
              <span className="font-mono">{now}</span>
              <span>·</span>
              <span>America/Lima (UTC-5)</span>
            </div>
            <h1 className="text-4xl font-bold tracking-tight">
              ParqueRiego <span className="text-muted-foreground font-normal">· Cono Sur</span>
            </h1>
            <p className="text-muted-foreground mt-2 text-sm">
              Sistema de riego inteligente con <b className="text-foreground">Edge AI</b> (DT-12, 99.90% acc)
            </p>
          </div>
          <div className="flex items-center gap-3">
            <div className="text-right">
              <div className="text-3xl font-bold text-green-500">{online}</div>
              <div className="text-xs text-muted-foreground uppercase tracking-wider">online</div>
            </div>
            <div className="w-12 h-12 rounded-xl bg-green-500/10 flex items-center justify-center border border-green-500/30">
              <Sprout className="w-6 h-6 text-green-500" />
            </div>
          </div>
        </div>
      </div>

      {/* KPIs globales - sin degradados */}
      <div className="grid grid-cols-2 md:grid-cols-4 gap-4">
        <Kpi title="Nodos online" value={`${online} / ${totalNodes}`} icon={<Wifi className="w-5 h-5" />} accent="green" />
        <Kpi title="Valvulas ON" value={String(valvesOn)} icon={<Zap className="w-5 h-5" />} accent={valvesOn > 0 ? "blue" : "muted"} />
        <Kpi title="Humedad suelo (prom)" value={states && states.length > 0 ? `${avgSoil.toFixed(1)}%` : "—"} icon={<Droplets className="w-5 h-5" />} accent={minSoil < 30 ? "red" : "green"} />
        <Kpi title="Temperatura (prom)" value={states && states.length > 0 ? `${avgTemp.toFixed(1)}°C` : "—"} icon={<Thermometer className="w-5 h-5" />} accent="amber" />
      </div>

      {/* Lista de nodos */}
      <Card>
        <CardHeader>
          <CardTitle className="text-sm flex items-center gap-2">
            <Cpu className="w-4 h-4" /> Nodos ({totalNodes})
          </CardTitle>
        </CardHeader>
        <CardContent>
          {!nodes || nodes.length === 0 ? (
            <div className="py-8 text-center text-muted-foreground text-sm">
              <Cloud className="w-10 h-10 mx-auto mb-3 opacity-30" />
              <p>Sin nodos aún.</p>
              <p className="text-xs mt-1">Esperando primer POST /telemetry del ESP32…</p>
            </div>
          ) : (
            <div className="divide-y divide-border">
              {nodes.map((n) => {
                const s = states?.find((st) => st.node_id === n.node_id);
                const online = Date.now() - n.last_seen < 60000;
                const lowSoil = s && s.soil_moisture < 30;
                return (
                  <Link key={n._id} href={`/nodes/${encodeURIComponent(n.node_id)}`}>
                    <div className="py-4 px-3 -mx-3 rounded-lg hover:bg-secondary transition-colors flex items-center justify-between group">
                      <div className="flex items-center gap-3">
                        <div className={
                          "w-10 h-10 rounded-lg flex items-center justify-center border " +
                          (online ? "bg-green-500/10 border-green-500/30" : "bg-secondary border-border")
                        }>
                          <Sprout className={"w-5 h-5 " + (online ? "text-green-500" : "text-muted-foreground")} />
                        </div>
                        <div>
                          <div className="flex items-center gap-2">
                            <span className="font-medium">{n.node_id}</span>
                            <span className={
                              "text-[10px] px-1.5 py-0.5 rounded uppercase tracking-wider " +
                              (online ? "bg-green-500/10 text-green-500" : "bg-red-500/10 text-red-500")
                            }>
                              {online ? "online" : "offline"}
                            </span>
                            {lowSoil && (
                              <span className="text-[10px] px-1.5 py-0.5 rounded uppercase tracking-wider bg-amber-500/10 text-amber-500 inline-flex items-center gap-1">
                                <AlertTriangle className="w-2.5 h-2.5" /> suelo bajo
                              </span>
                            )}
                          </div>
                          <div className="text-xs text-muted-foreground mt-0.5">
                            FW: <span className="font-mono">{n.firmware || "—"}</span>
                            {s && <> · MOI <b className={s.soil_moisture < 30 ? "text-red-500" : "text-foreground"}>{s.soil_moisture.toFixed(1)}%</b> · {s.air_temperature.toFixed(1)}°C</>}
                          </div>
                        </div>
                      </div>
                      <ArrowRight className="w-4 h-4 text-muted-foreground group-hover:text-foreground group-hover:translate-x-1 transition-transform" />
                    </div>
                  </Link>
                );
              })}
            </div>
          )}
        </CardContent>
      </Card>

      {/* Eventos recientes */}
      {events && events.length > 0 && (
        <Card>
          <CardHeader>
            <CardTitle className="text-sm flex items-center gap-2">
              <Activity className="w-4 h-4" /> Eventos recientes
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="space-y-1.5">
              {events.map((e) => (
                <div key={e._id} className="text-xs flex items-center gap-2 text-muted-foreground">
                  <span className="font-mono text-[10px]">
                    {new Date(e.timestamp).toLocaleTimeString("es-PE", { timeZone: "America/Lima", hour12: false })}
                  </span>
                  <span className={
                    e.type === "schedule_triggered" ? "text-blue-500" :
                    e.type === "schedule_activated" ? "text-green-500" :
                    e.type === "schedule_deactivated" ? "text-amber-500" :
                    "text-foreground"
                  }>
                    {e.type}
                  </span>
                  <span className="truncate">{e.message}</span>
                  <span className="ml-auto text-[10px]">{e.node_id}</span>
                </div>
              ))}
            </div>
          </CardContent>
        </Card>
      )}
    </div>
  );
}

// KPI - sin degradados
function Kpi({ title, value, icon, accent }: { title: string; value: string; icon: React.ReactNode; accent: "green" | "blue" | "red" | "amber" | "muted" }) {
  const colors = {
    green: { text: "text-green-500", border: "border-green-500/30" },
    blue:  { text: "text-blue-500",  border: "border-blue-500/30" },
    red:   { text: "text-red-500",   border: "border-red-500/30" },
    amber: { text: "text-amber-500", border: "border-amber-500/30" },
    muted: { text: "text-muted-foreground", border: "border-border" },
  };
  const c = colors[accent];
  return (
    <div className={`rounded-xl bg-card border ${c.border} p-4 h-28 flex flex-col justify-between`}>
      <div className="flex items-start justify-between">
        <div className="text-xs text-muted-foreground uppercase tracking-wider truncate">{title}</div>
        <div className={`w-8 h-8 rounded-lg bg-secondary flex items-center justify-center flex-shrink-0 ${c.text}`}>
          {icon}
        </div>
      </div>
      <div className={`font-bold text-2xl ${c.text} tabular-nums whitespace-nowrap`}>{value}</div>
    </div>
  );
}
