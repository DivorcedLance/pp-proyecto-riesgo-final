"use client";
import { useQuery } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card";
import { useEffect, useState } from "react";

export default function DebugPage() {
  const nodes = useQuery(api.queries.listNodes);
  const states = useQuery(api.queries.listStates);
  const events = useQuery(api.queries.listEvents, { limit: 50 });

  const [pingResult, setPingResult] = useState<string>("");
  const [polling, setPolling] = useState(true);

  useEffect(() => {
    if (!polling) return;
    const t = setInterval(() => setPingResult(new Date().toLocaleTimeString("es-PE")), 1000);
    return () => clearInterval(t);
  }, [polling]);

  const testHttp = async (path: string) => {
    const url = process.env.NEXT_PUBLIC_CONVEX_URL || "";
    const t0 = performance.now();
    try {
      const resp = await fetch(`${url}${path}`);
      const dt = (performance.now() - t0).toFixed(0);
      const text = await resp.text();
      setPingResult(`${path} → ${resp.status} (${dt}ms): ${text.substring(0, 100)}`);
    } catch (e: any) {
      setPingResult(`${path} → ERROR: ${e.message}`);
    }
  };

  return (
    <div className="space-y-6">
      <header>
        <h1 className="text-3xl font-bold tracking-tight">Debug</h1>
        <p className="text-muted-foreground">Inspeccion de bajo nivel del sistema</p>
      </header>

      <Card>
        <CardHeader><CardTitle className="text-sm">Convex HTTP endpoints</CardTitle></CardHeader>
        <CardContent className="space-y-3">
          <div className="flex flex-wrap gap-2">
            <Button onClick={() => testHttp("/")} variant="outline">GET /</Button>
            <Button onClick={() => testHttp("/commands?node_id=ESP32_PARQUE_01")} variant="outline">GET /commands</Button>
            <Button onClick={() => testHttp("/schedules?node_id=ESP32_PARQUE_01")} variant="outline">GET /schedules</Button>
            <Button onClick={async () => {
              await fetch(`${process.env.NEXT_PUBLIC_CONVEX_URL}/telemetry`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({
                  node_id: "ESP32_TEST", soil_moisture: 42, air_temperature: 25, air_humidity: 60,
                  hour_of_day: 12, month: 6, valve_decision: 0, source: "test",
                  timestamp: new Date().toISOString(),
                }),
              });
              setPingResult("POST /telemetry enviado");
            }} variant="outline">POST /telemetry (test)</Button>
          </div>
          <div className="text-sm font-mono p-3 rounded bg-secondary border border-border">
            {pingResult || "Click a un endpoint para probarlo."}
          </div>
        </CardContent>
      </Card>

      <Card>
        <CardHeader><CardTitle className="text-sm">Estado raw de la BD</CardTitle></CardHeader>
        <CardContent>
          <div className="text-xs space-y-2">
            <div>
              <b>Nodos ({nodes?.length ?? 0}):</b>
              <pre className="mt-1 p-2 rounded bg-secondary overflow-auto max-h-32">
                {JSON.stringify(nodes ?? [], null, 2)}
              </pre>
            </div>
            <div>
              <b>States ({states?.length ?? 0}):</b>
              <pre className="mt-1 p-2 rounded bg-secondary overflow-auto max-h-32">
                {JSON.stringify(states ?? [], null, 2)}
              </pre>
            </div>
          </div>
        </CardContent>
      </Card>

      <Card>
        <CardHeader><CardTitle className="text-sm">Eventos recientes ({events?.length ?? 0})</CardTitle></CardHeader>
        <CardContent>
          {!events || events.length === 0 ? (
            <p className="text-sm text-muted-foreground">Sin eventos.</p>
          ) : (
            <div className="divide-y divide-border text-xs">
              {events.map((e) => (
                <div key={e._id} className="py-2 flex justify-between gap-4">
                  <div>
                    <span className="font-mono text-muted-foreground">{new Date(e.timestamp).toLocaleTimeString("es-PE", { timeZone: "America/Lima" })}</span>
                    <span className="ml-2 font-medium">{e.type}</span>
                    <span className="ml-2 text-muted-foreground">{e.message}</span>
                  </div>
                  <span className="text-muted-foreground">{e.node_id}</span>
                </div>
              ))}
            </div>
          )}
        </CardContent>
      </Card>
    </div>
  );
}

function Button({ className, ...props }: any) {
  return <button className={"px-3 py-1.5 text-xs rounded border border-border hover:bg-secondary " + (className || "")} {...props} />;
}
