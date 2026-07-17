"use client";
import { useQuery } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card";
import { Button } from "@/components/ui/button";
import { Badge } from "@/components/ui/badge";
import { Separator } from "@/components/ui/separator";
import { useEffect, useState } from "react";
import { Bug, Send, Database, Activity, Terminal } from "lucide-react";

export default function DebugPage() {
  const nodes = useQuery(api.queries.listNodes);
  const states = useQuery(api.queries.listStates);
  const events = useQuery(api.queries.listEvents, { limit: 50 });

  const [pingResult, setPingResult] = useState<string>("");
  const [loading, setLoading] = useState<string | null>(null);

  const testHttp = async (path: string) => {
    setLoading(path);
    const url = process.env.NEXT_PUBLIC_CONVEX_URL || "";
    const t0 = performance.now();
    try {
      const resp = await fetch(`${url}${path}`);
      const dt = (performance.now() - t0).toFixed(0);
      const text = await resp.text();
      setPingResult(`${path} → ${resp.status} (${dt}ms): ${text.substring(0, 100)}`);
    } catch (e: any) {
      setPingResult(`${path} → ERROR: ${e.message}`);
    } finally {
      setLoading(null);
    }
  };

  return (
    <div className="space-y-5 sm:space-y-6 animate-in">
      <header>
        <h1 className="text-2xl sm:text-3xl font-bold tracking-tight">Debug</h1>
        <p className="text-sm text-muted-foreground mt-1">
          Inspeccion de bajo nivel del sistema
        </p>
      </header>

      <Card>
        <CardHeader>
          <CardTitle className="text-sm flex items-center gap-2">
            <Terminal className="h-4 w-4" /> Convex HTTP endpoints
          </CardTitle>
        </CardHeader>
        <CardContent className="space-y-4">
          <div className="flex flex-wrap gap-2">
            <Button onClick={() => testHttp("/")} variant="outline" size="sm" disabled={!!loading}>
              GET /
            </Button>
            <Button onClick={() => testHttp("/commands?node_id=ESP32_PARQUE_01")} variant="outline" size="sm" disabled={!!loading}>
              GET /commands
            </Button>
            <Button onClick={() => testHttp("/schedules?node_id=ESP32_PARQUE_01")} variant="outline" size="sm" disabled={!!loading}>
              GET /schedules
            </Button>
            <Button
              onClick={async () => {
                setLoading("POST");
                try {
                  await fetch(`${process.env.NEXT_PUBLIC_CONVEX_URL}/telemetry`, {
                    method: "POST",
                    headers: { "Content-Type": "application/json" },
                    body: JSON.stringify({
                      node_id: "ESP32_TEST", soil_moisture: 42, air_temperature: 25, air_humidity: 60,
                      hour_of_day: 12, month: 6, valve_decision: 0, source: "test",
                      timestamp: new Date().toISOString(),
                    }),
                  });
                  setPingResult("POST /telemetry enviado correctamente");
                } catch (e: any) {
                  setPingResult(`POST /telemetry → ERROR: ${e.message}`);
                } finally {
                  setLoading(null);
                }
              }}
              variant="outline"
              size="sm"
              disabled={!!loading}
            >
              <Send className="h-3 w-3 mr-1" /> POST /telemetry
            </Button>
          </div>
          <div className="text-xs font-mono p-3.5 rounded-xl bg-muted border border-border min-h-[44px] break-all">
            {loading ? (
              <span className="text-muted-foreground animate-pulse">Ejecutando...</span>
            ) : (
              pingResult || <span className="text-muted-foreground">Click a un endpoint para probarlo</span>
            )}
          </div>
        </CardContent>
      </Card>

      <Card>
        <CardHeader>
          <CardTitle className="text-sm flex items-center gap-2">
            <Database className="h-4 w-4" /> Estado raw de la BD
          </CardTitle>
        </CardHeader>
        <CardContent className="space-y-4">
          <div>
            <div className="flex items-center gap-2 mb-2">
              <h3 className="text-xs font-medium">Nodos</h3>
              <Badge variant="secondary" className="font-mono text-[10px]">{nodes?.length ?? 0}</Badge>
            </div>
            <pre className="p-3.5 rounded-xl bg-muted border border-border overflow-auto max-h-40 text-xs font-mono scrollbar-thin">
              {JSON.stringify(nodes ?? [], null, 2)}
            </pre>
          </div>
          <Separator />
          <div>
            <div className="flex items-center gap-2 mb-2">
              <h3 className="text-xs font-medium">States</h3>
              <Badge variant="secondary" className="font-mono text-[10px]">{states?.length ?? 0}</Badge>
            </div>
            <pre className="p-3.5 rounded-xl bg-muted border border-border overflow-auto max-h-40 text-xs font-mono scrollbar-thin">
              {JSON.stringify(states ?? [], null, 2)}
            </pre>
          </div>
        </CardContent>
      </Card>

      <Card>
        <CardHeader>
          <CardTitle className="text-sm flex items-center gap-2">
            <Activity className="h-4 w-4" /> Eventos recientes
            <Badge variant="secondary" className="font-mono text-[10px] ml-auto">{events?.length ?? 0}</Badge>
          </CardTitle>
        </CardHeader>
        <CardContent>
          {!events || events.length === 0 ? (
            <p className="text-sm text-muted-foreground py-10 text-center">Sin eventos.</p>
          ) : (
            <div className="divide-y divide-border/50 text-xs">
              {events.map((e) => (
                <div key={e._id} className="py-2.5 flex items-start justify-between gap-3">
                  <div className="flex-1 min-w-0">
                    <span className="font-mono text-muted-foreground tabular-nums">
                      {new Date(e.timestamp).toLocaleTimeString("es-PE", { timeZone: "America/Lima" })}
                    </span>
                    <span className="ml-2 font-medium">{e.type}</span>
                    <span className="ml-2 text-muted-foreground truncate">{e.message}</span>
                  </div>
                  <span className="text-[10px] text-muted-foreground whitespace-nowrap flex-shrink-0">{e.node_id}</span>
                </div>
              ))}
            </div>
          )}
        </CardContent>
      </Card>
    </div>
  );
}
