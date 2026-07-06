"use client";
import { useQuery, useMutation } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Id } from "@/convex/_generated/dataModel";
import { Card, CardContent, CardHeader, CardTitle, Button, Input } from "@/components/ui/card";
import {
  Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis, Area, AreaChart, ReferenceLine
} from "recharts";
import {
  Activity, ArrowLeft, Calendar, Clock, Cpu, Droplets, Edit3, Gauge,
  Loader2, Power, Save, Sunrise, Sunset, Thermometer, Trash2,
  Wifi, X, Zap, ChevronUp, ChevronDown, Plus
} from "lucide-react";
import Link from "next/link";
import { useEffect, useMemo, useState } from "react";
import { useParams } from "next/navigation";

const DAY_NAMES = ["D", "L", "M", "X", "J", "V", "S"];

type Trigger = {
  days: number[];
  hour: number;
  minute: number;
  duration_min: number;
};

type Tab = "live" | "automation" | "debug" | "history";

export default function NodeDetailPage() {
  const params = useParams();
  const nodeId = decodeURIComponent(params.id as string);

  const node = useQuery(api.queries.getNode, { node_id: nodeId });
  const state = useQuery(api.queries.getState, { node_id: nodeId });
  type Telemetry = { timestamp: number; soil_moisture: number; air_temperature: number; air_humidity: number; valve_decision: 0 | 1; source: string; node_id: string };
  const telemetryAll = (useQuery as <T>(q: any, args: any) => T | undefined)(
    api.queries.getRecentTelemetry,
    { limit: 500 }
  ) as Telemetry[] | undefined;
  const telemetry = useMemo(() => {
    return (telemetryAll ?? []).filter((t) => t.node_id === nodeId).slice(0, 200);
  }, [telemetryAll, nodeId]);
  const command = useQuery(api.queries.getActiveCommand, { node_id: nodeId });
  const schedules = useQuery(api.queries.listSchedules, { node_id: nodeId });
  const events = useQuery(api.queries.listEventsByNode, { node_id: nodeId, limit: 50 });
  const deviceConfig = useQuery(api.queries.getDeviceConfig, { node_id: nodeId });
  const deviceLogs = useQuery(api.queries.getDeviceLogs, { node_id: nodeId, limit: 100 });

  const setCommand = useMutation(api.mutations.setCommand);
  const clearCommand = useMutation(api.mutations.clearCommand);
  const createSchedule = useMutation(api.mutations.createSchedule);
  const updateSchedule = useMutation(api.mutations.updateSchedule);
  const deleteSchedule = useMutation(api.mutations.deleteSchedule);
  const setActiveSchedule = useMutation(api.mutations.setActiveSchedule);
  const setSimulationMode = useMutation(api.mutations.setSimulationMode);

  const [tab, setTab] = useState<Tab>("live");
  const [now, setNow] = useState(0);
  useEffect(() => {
    const t = setInterval(() => setNow(Date.now()), 1000);
    return () => clearInterval(t);
  }, []);

  // Auto-refresh: Convex se suscribe via WebSocket, no necesita polling manual.
  // Pero si la tab es Debug, refrescamos el cliente cada 5s para que el usuario
  // vea el "latido" del auto-refresh (los logs llegan via WS, asi que ya se actualizan).

  const [editingScheduleId, setEditingScheduleId] = useState<Id<"schedules"> | null>(null);
  const [showScheduleForm, setShowScheduleForm] = useState(false);
  const [scheduleForm, setScheduleForm] = useState<{ name: string; triggers: Trigger[] }>({
    name: "",
    triggers: [{ days: [1, 3, 5], hour: 7, minute: 0, duration_min: 15 }],
  });
  const [savingSchedule, setSavingSchedule] = useState(false);

  const seriesData = useMemo(() => {
    return (telemetry ?? [])
      .slice()
      .reverse()
      .map((t) => {
        const d = new Date(t.timestamp);
        return {
          time: d.toLocaleTimeString("es-PE", {
            hour: "2-digit", minute: "2-digit", second: "2-digit",
            hour12: false, timeZone: "America/Lima",
          }),
          fullTime: d.toLocaleString("es-PE", { timeZone: "America/Lima" }),
          soil: t.soil_moisture,
          temp: t.air_temperature,
          hum: t.air_humidity,
          valve: t.valve_decision,
        };
      });
  }, [telemetry]);

  const lastValve = telemetry?.[0]?.valve_decision ?? 0;
  const lastSoil = state?.soil_moisture ?? telemetry?.[0]?.soil_moisture ?? 0;
  const totalReadings = telemetry?.length ?? 0;
  const isOnline = node ? now > 0 && (now - node.last_seen) < 60000 : false;
  const activeSchedules = (schedules ?? []).filter((s) => s.enabled);

  async function handleForce(cmd: 0 | 1, hours: number) {
    await setCommand({
      node_id: nodeId,
      active: true,
      command: cmd,
      source: "manual",
      reason: `Override ${cmd === 1 ? "ON" : "OFF"} por ${hours}h desde web`,
      until: Date.now() + hours * 3600 * 1000,
      created_by: "web-ui",
    });
  }
  async function handleClearOverride() {
    await clearCommand({ node_id: nodeId });
  }

  function resetScheduleForm() {
    setScheduleForm({
      name: "Riego " + ((schedules?.length || 0) + 1),
      triggers: [{ days: [1, 3, 5], hour: 7, minute: 0, duration_min: 15 }],
    });
    setEditingScheduleId(null);
  }
  function toggleDayInTrigger(tIdx: number, d: number) {
    const t = scheduleForm.triggers[tIdx];
    const newDays = t.days.includes(d) ? t.days.filter((x) => x !== d) : [...t.days, d].sort();
    const newTriggers = [...scheduleForm.triggers];
    newTriggers[tIdx] = { ...t, days: newDays };
    setScheduleForm({ ...scheduleForm, triggers: newTriggers });
  }
  function updateTrigger(tIdx: number, patch: Partial<Trigger>) {
    const newTriggers = [...scheduleForm.triggers];
    newTriggers[tIdx] = { ...newTriggers[tIdx], ...patch };
    setScheduleForm({ ...scheduleForm, triggers: newTriggers });
  }
  function addTrigger() { setScheduleForm({ ...scheduleForm, triggers: [...scheduleForm.triggers, { days: [1, 3, 5], hour: 7, minute: 0, duration_min: 15 }] }); }
  function removeTrigger(tIdx: number) {
    if (scheduleForm.triggers.length <= 1) return;
    setScheduleForm({ ...scheduleForm, triggers: scheduleForm.triggers.filter((_, i) => i !== tIdx) });
  }
  function moveTrigger(tIdx: number, dir: -1 | 1) {
    const newIdx = tIdx + dir;
    if (newIdx < 0 || newIdx >= scheduleForm.triggers.length) return;
    const newTriggers = [...scheduleForm.triggers];
    [newTriggers[tIdx], newTriggers[newIdx]] = [newTriggers[newIdx], newTriggers[tIdx]];
    setScheduleForm({ ...scheduleForm, triggers: newTriggers });
  }
  function startEditSchedule(s: any) {
    setEditingScheduleId(s._id);
    setScheduleForm({
      name: s.name,
      triggers: s.triggers && s.triggers.length > 0 ? s.triggers : [{ days: [1, 3, 5], hour: 7, minute: 0, duration_min: 15 }],
    });
    setShowScheduleForm(true);
  }
  async function saveSchedule() {
    if (!scheduleForm.name.trim()) { alert("Nombre requerido"); return; }
    setSavingSchedule(true);
    try {
      if (editingScheduleId) {
        await updateSchedule({ id: editingScheduleId, name: scheduleForm.name, triggers: scheduleForm.triggers });
      } else {
        await createSchedule({
          node_id: nodeId,
          name: scheduleForm.name,
          enabled: false,
          triggers: scheduleForm.triggers,
        });
      }
      setShowScheduleForm(false);
      resetScheduleForm();
    } finally {
      setSavingSchedule(false);
    }
  }
  async function toggleScheduleActive(id: Id<"schedules">, currentActive: boolean) {
    await setActiveSchedule({ id, active: !currentActive });
    // Si activamos un schedule, limpiamos el override manual (la IA se pausa)
    if (!currentActive) {
      // Esperar un momento para que la mutación complete
      // El override y los schedules se complementan
    }
  }
  async function deleteScheduleById(id: Id<"schedules">) {
    if (!confirm("Eliminar este schedule?")) return;
    await deleteSchedule({ id });
  }

  if (!node) {
    return (
      <div className="text-center py-12">
        <p className="text-muted-foreground">Nodo no encontrado: {nodeId}</p>
        <Link href="/" className="text-primary hover:underline">← Volver al dashboard</Link>
      </div>
    );
  }

  return (
    <div className="space-y-4">
      {/* Header */}
      <div className="flex items-start justify-between flex-wrap gap-3">
        <div>
          <Link href="/" className="text-xs text-muted-foreground hover:text-foreground inline-flex items-center gap-1 mb-2">
            <ArrowLeft className="w-3 h-3" /> Volver
          </Link>
          <div className="flex items-center gap-3">
            <h1 className="text-2xl font-bold tracking-tight">{node.node_id}</h1>
            <span className={
              "px-2 py-0.5 rounded text-xs font-medium inline-flex items-center gap-1 border " +
              (isOnline ? "bg-green-500/10 text-green-500 border-green-500/30" : "bg-red-500/10 text-red-500 border-red-500/30")
            }>
              <span className={isOnline ? "inline-block w-1.5 h-1.5 rounded-full bg-green-500" : "inline-block w-1.5 h-1.5 rounded-full bg-red-500"} />
              {isOnline ? "online" : "offline"}
            </span>
          </div>
          <p className="text-xs text-muted-foreground mt-0.5">
            FW: <span className="font-mono">{node.firmware || "—"}</span>
            {" · "}Último heartbeat: {new Date(node.last_heartbeat).toLocaleString("es-PE", { timeZone: "America/Lima" })}
          </p>
        </div>
        {/* Tabs - 4 tabs */}
        <div className="flex gap-1 p-1 bg-secondary rounded-lg">
          <TabBtn active={tab === "live"} onClick={() => setTab("live")} icon={<Activity className="w-3.5 h-3.5" />} label="Live" />
          <TabBtn active={tab === "automation"} onClick={() => setTab("automation")} icon={<Power className="w-3.5 h-3.5" />} label="Automatizacion" />
          <TabBtn active={tab === "debug"} onClick={() => setTab("debug")} icon={<Cpu className="w-3.5 h-3.5" />} label="Debug" />
          <TabBtn active={tab === "history"} onClick={() => setTab("history")} icon={<Clock className="w-3.5 h-3.5" />} label="Historial" />
        </div>
      </div>

      {/* Indicador de override activo */}
      {command?.active && (
        <Card className="border-amber-500/50 bg-amber-500/5">
          <CardContent className="p-3 flex items-center justify-between flex-wrap gap-2">
            <div className="text-sm">
              <span className="text-amber-500 font-medium">IA pausada</span> · {command.reason}
            </div>
            <Button size="sm" onClick={handleClearOverride} className="bg-green-600">
              Reanudar IA
            </Button>
          </CardContent>
        </Card>
      )}

      {/* TAB LIVE */}
      {tab === "live" && (
        <div className="space-y-4">
          <div className="grid grid-cols-2 md:grid-cols-5 gap-3">
            <Kpi title="MOI" value={state ? `${state.soil_moisture.toFixed(1)}%` : "—"} icon={<Droplets className="w-4 h-4" />} accent={state && state.soil_moisture < 30 ? "red" : "green"} />
            <Kpi title="Temp" value={state ? `${state.air_temperature.toFixed(1)}°C` : "—"} icon={<Thermometer className="w-4 h-4" />} accent="muted" />
            <Kpi title="Hum" value={state ? `${state.air_humidity.toFixed(1)}%` : "—"} icon={<Activity className="w-4 h-4" />} accent="muted" />
            <Kpi title="Valvula" value={lastValve ? "ON" : "OFF"} icon={<Zap className="w-4 h-4" />} accent={lastValve ? "blue" : "muted"} />
            <Kpi title="Lecturas" value={String(totalReadings)} icon={<Gauge className="w-4 h-4" />} accent="muted" />
          </div>

          <Card>
            <CardHeader><CardTitle className="text-sm">Humedad del suelo</CardTitle></CardHeader>
            <CardContent>
              {seriesData.length === 0 ? <Empty /> : (
                <ResponsiveContainer width="100%" height={220}>
                  <AreaChart data={seriesData}>
                    <XAxis dataKey="time" tick={{ fontSize: 10 }} interval="preserveStartEnd" stroke="hsl(var(--muted-foreground))" />
                    <YAxis domain={[0, 100]} tick={{ fontSize: 10 }} stroke="hsl(var(--muted-foreground))" />
                    <ReferenceLine y={30} stroke="#ef4444" strokeDasharray="3 3" />
                    <Tooltip contentStyle={{ background: "hsl(var(--card))", border: "1px solid hsl(var(--border))", borderRadius: 8 }}
                      labelFormatter={(_, p) => p && p[0]?.payload?.fullTime || ""} isAnimationActive={false} />
                    <Area type="monotone" dataKey="soil" stroke="#22c55e" fill="#22c55e" fillOpacity={0.2} strokeWidth={2} isAnimationActive={false} dot={false} />
                  </AreaChart>
                </ResponsiveContainer>
              )}
            </CardContent>
          </Card>

          <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
            <Card>
              <CardHeader><CardTitle className="text-sm">Temperatura del aire</CardTitle></CardHeader>
              <CardContent>
                {seriesData.length === 0 ? <Empty /> : (
                  <ResponsiveContainer width="100%" height={180}>
                    <LineChart data={seriesData}>
                      <XAxis dataKey="time" tick={{ fontSize: 10 }} interval="preserveStartEnd" stroke="hsl(var(--muted-foreground))" />
                      <YAxis domain={[0, 50]} tick={{ fontSize: 10 }} stroke="hsl(var(--muted-foreground))" />
                      <Tooltip contentStyle={{ background: "hsl(var(--card))", border: "1px solid hsl(var(--border))", borderRadius: 8 }}
                        labelFormatter={(_, p) => p && p[0]?.payload?.fullTime || ""} isAnimationActive={false} />
                      <Line type="monotone" dataKey="temp" stroke="#f59e0b" strokeWidth={2} dot={false} isAnimationActive={false} />
                    </LineChart>
                  </ResponsiveContainer>
                )}
              </CardContent>
            </Card>
            <Card>
              <CardHeader><CardTitle className="text-sm">Humedad del aire</CardTitle></CardHeader>
              <CardContent>
                {seriesData.length === 0 ? <Empty /> : (
                  <ResponsiveContainer width="100%" height={180}>
                    <LineChart data={seriesData}>
                      <XAxis dataKey="time" tick={{ fontSize: 10 }} interval="preserveStartEnd" stroke="hsl(var(--muted-foreground))" />
                      <YAxis domain={[0, 100]} tick={{ fontSize: 10 }} stroke="hsl(var(--muted-foreground))" />
                      <Tooltip contentStyle={{ background: "hsl(var(--card))", border: "1px solid hsl(var(--border))", borderRadius: 8 }}
                        labelFormatter={(_, p) => p && p[0]?.payload?.fullTime || ""} isAnimationActive={false} />
                      <Line type="monotone" dataKey="hum" stroke="#3b82f6" strokeWidth={2} dot={false} isAnimationActive={false} />
                    </LineChart>
                  </ResponsiveContainer>
                )}
              </CardContent>
            </Card>
          </div>
        </div>
      )}

      {/* TAB AUTOMATIZACION (Control + Schedules combinados) */}
      {tab === "automation" && (
        <div className="space-y-4">
          {/* Override manual */}
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Power className="w-4 h-4" /> Override manual
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-3">
              <p className="text-xs text-muted-foreground">
                Activa un override temporal. La IA se desactiva hasta que termine o lo canceles.
                {activeSchedules.length > 0 && (
                  <span className="block mt-1 text-amber-500">
                    ⚠ Hay {activeSchedules.length} schedule(s) activo(s): {activeSchedules.map((s) => s.name).join(", ")}
                  </span>
                )}
              </p>
              <div className="grid grid-cols-2 md:grid-cols-4 gap-2">
                <Button onClick={() => handleForce(1, 1)} className="bg-blue-600">Forzar ON 1h</Button>
                <Button onClick={() => handleForce(0, 1)} variant="outline">Forzar OFF 1h</Button>
                <Button onClick={() => handleForce(1, 24)} className="bg-blue-700">Forzar ON 24h</Button>
                <Button onClick={() => handleForce(0, 24)} variant="outline">Forzar OFF 24h</Button>
              </div>
              <Button onClick={handleClearOverride} variant="destructive" className="w-full" disabled={!command?.active}>
                Cancelar override
              </Button>
            </CardContent>
          </Card>

          {/* Schedules */}
          <div className="flex items-center justify-between">
            <h2 className="text-lg font-semibold">Schedules ({schedules?.length ?? 0})</h2>
            <Button onClick={() => { setShowScheduleForm(!showScheduleForm); resetScheduleForm(); }} className="bg-blue-600">
              {showScheduleForm ? <><X className="w-4 h-4 mr-1" /> Cancelar</> : <><Plus className="w-4 h-4 mr-1" /> Nuevo</>}
            </Button>
          </div>

          {showScheduleForm && (
            <Card className="border-blue-500/30">
              <CardHeader>
                <CardTitle className="text-sm">{editingScheduleId ? "Editar schedule" : "Nuevo schedule"}</CardTitle>
              </CardHeader>
              <CardContent className="space-y-4">
                <div>
                  <label className="text-xs text-muted-foreground">Nombre</label>
                  <Input value={scheduleForm.name} onChange={(e) => setScheduleForm({ ...scheduleForm, name: e.target.value })} className="mt-1" />
                </div>
                <div>
                  <div className="flex items-center justify-between mb-2">
                    <label className="text-xs text-muted-foreground">Triggers ({scheduleForm.triggers.length})</label>
                    <Button size="sm" variant="outline" onClick={addTrigger}><Plus className="w-3 h-3 mr-1" /> Agregar</Button>
                  </div>
                  <div className="space-y-3">
                    {scheduleForm.triggers.map((t, tIdx) => (
                      <div key={tIdx} className="bg-secondary border border-border rounded-lg p-3 space-y-2">
                        <div className="flex items-center justify-between">
                          <div className="text-xs font-medium">Trigger #{tIdx + 1}</div>
                          <div className="flex gap-1">
                            <Button size="sm" variant="ghost" onClick={() => moveTrigger(tIdx, -1)} disabled={tIdx === 0}><ChevronUp className="w-3 h-3" /></Button>
                            <Button size="sm" variant="ghost" onClick={() => moveTrigger(tIdx, 1)} disabled={tIdx === scheduleForm.triggers.length - 1}><ChevronDown className="w-3 h-3" /></Button>
                            <Button size="sm" variant="ghost" onClick={() => removeTrigger(tIdx)} disabled={scheduleForm.triggers.length <= 1} className="text-red-500"><Trash2 className="w-3 h-3" /></Button>
                          </div>
                        </div>
                        <div className="grid grid-cols-7 gap-1">
                          {DAY_NAMES.map((d, i) => (
                            <button key={i} onClick={() => toggleDayInTrigger(tIdx, i)} className={
                              "h-8 rounded text-sm font-bold " + (t.days.includes(i) ? "bg-blue-500 text-white" : "bg-secondary text-muted-foreground border border-border")
                            }>{d}</button>
                          ))}
                        </div>
                        <div className="grid grid-cols-3 gap-2">
                          <Input type="number" min={0} max={23} value={t.hour} onChange={(e) => updateTrigger(tIdx, { hour: Math.min(23, Math.max(0, +e.target.value)) })} className="text-center" />
                          <Input type="number" min={0} max={59} step={5} value={t.minute} onChange={(e) => updateTrigger(tIdx, { minute: Math.min(59, Math.max(0, +e.target.value)) })} className="text-center" />
                          <Input type="number" min={1} max={60} value={t.duration_min} onChange={(e) => updateTrigger(tIdx, { duration_min: Math.min(60, Math.max(1, +e.target.value)) })} className="text-center" />
                        </div>
                      </div>
                    ))}
                  </div>
                </div>
                <Button onClick={saveSchedule} disabled={savingSchedule} className="w-full bg-blue-600">
                  {savingSchedule ? <Loader2 className="w-4 h-4 animate-spin" /> : <Save className="w-4 h-4 mr-1" />}
                  {editingScheduleId ? "Guardar cambios" : "Crear schedule"}
                </Button>
              </CardContent>
            </Card>
          )}

          {!schedules || schedules.length === 0 ? (
            <Card><CardContent className="p-8 text-center text-muted-foreground">
              <Calendar className="w-10 h-10 mx-auto mb-2 opacity-30" /> Sin schedules
            </CardContent></Card>
          ) : (
            <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
              {schedules.map((s) => {
                const triggers: Trigger[] = s.triggers || [];
                return (
                  <Card key={s._id} className={s.enabled ? "border-green-500/50" : ""}>
                    <CardContent className="p-4 space-y-3">
                      <div className="flex items-start justify-between">
                        <div className="flex items-center gap-2">
                          <h3 className="font-semibold">{s.name}</h3>
                          {s.enabled && <span className="text-[10px] px-1.5 py-0.5 rounded uppercase bg-green-500/10 text-green-500 inline-flex items-center gap-1"><Power className="w-2.5 h-2.5" /> activo</span>}
                        </div>
                        <div className="flex gap-1">
                          <Button size="sm" variant="ghost" onClick={() => startEditSchedule(s)}><Edit3 className="w-4 h-4" /></Button>
                          <Button size="sm" variant="ghost" onClick={() => deleteScheduleById(s._id)} className="text-red-500"><Trash2 className="w-4 h-4" /></Button>
                        </div>
                      </div>
                      {triggers.map((t, tIdx) => {
                        const allDays = t.days.length === 7;
                        return (
                          <div key={tIdx} className="flex items-center gap-3 text-sm bg-secondary rounded p-2">
                            <div className="flex items-center gap-1">
                              {t.hour < 12 ? <Sunrise className="w-3 h-3 text-amber-500" /> : <Sunset className="w-3 h-3 text-orange-500" />}
                              <span className="font-mono text-lg font-bold">{String(t.hour).padStart(2, "0")}:{String(t.minute).padStart(2, "0")}</span>
                            </div>
                            <div className="flex items-center gap-1 text-muted-foreground">
                              <Droplets className="w-3 h-3" /><span>{t.duration_min}m</span>
                            </div>
                            <div className="flex-1 flex flex-wrap gap-1">
                              {allDays ? <span className="text-[10px] px-1.5 py-0.5 rounded bg-blue-500/10 text-blue-500">todos</span> :
                                t.days.map((d) => <span key={d} className="text-[10px] px-1.5 py-0.5 rounded bg-secondary text-muted-foreground">{DAY_NAMES[d]}</span>)}
                            </div>
                          </div>
                        );
                      })}
                      <Button onClick={() => toggleScheduleActive(s._id, !!s.enabled)} className={s.enabled ? "w-full bg-amber-600" : "w-full bg-green-600"}>
                        <Power className="w-4 h-4 mr-1" /> {s.enabled ? "Desactivar" : "Activar"}
                      </Button>
                    </CardContent>
                  </Card>
                );
              })}
            </div>
          )}
        </div>
      )}

      {/* TAB DEBUG */}
      {tab === "debug" && (
        <div className="space-y-4">
          {/* Info del dispositivo */}
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Cpu className="w-4 h-4" /> Dispositivo
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-3">
              <div className="grid grid-cols-2 md:grid-cols-4 gap-3 text-sm">
                <Info label="Node ID" value={node.node_id} mono />
                <Info label="Firmware" value={node.firmware || "—"} mono />
                <Info label="Estado" value={isOnline ? "online" : "offline"} valueClass={isOnline ? "text-green-500" : "text-red-500"} />
                <Info label="Último seen" value={node.last_seen ? new Date(node.last_seen).toLocaleString("es-PE", { timeZone: "America/Lima" }) : "—"} />
              </div>
            </CardContent>
          </Card>

          {/* Modo de operacion */}
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Power className="w-4 h-4" /> Modo de operacion
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-3">
              <div className="flex items-center justify-between flex-wrap gap-3">
                <div>
                  <div className="text-sm font-medium">
                    {deviceConfig?.simulation_mode ? "Modo simulacion" : "Modo sensores reales"}
                  </div>
                  <div className="text-xs text-muted-foreground mt-0.5">
                    {deviceConfig?.simulation_mode
                      ? "El ESP32 genera datos simulados aleatorios (sin hardware)."
                      : "El ESP32 lee los sensores fisicos conectados (sin hardware: valores en 0)."}
                  </div>
                </div>
                <div className="flex items-center gap-2">
                  <span className={"text-xs font-medium " + (deviceConfig?.simulation_mode ? "text-amber-500" : "text-green-500")}>
                    {deviceConfig?.simulation_mode ? "SIMULACION" : "REAL"}
                  </span>
                  <Button
                    onClick={() => setSimulationMode({ node_id: nodeId, enabled: !deviceConfig?.simulation_mode })}
                    variant={deviceConfig?.simulation_mode ? "default" : "outline"}
                    className={deviceConfig?.simulation_mode ? "bg-amber-600" : ""}
                  >
                    Cambiar a {deviceConfig?.simulation_mode ? "REAL" : "SIMULACION"}
                  </Button>
                </div>
              </div>
              <p className="text-xs text-muted-foreground">
                Por defecto el ESP32 usa sensores reales. Activa simulacion solo para pruebas sin hardware.
                El cambio se sincroniza con el ESP32 en menos de 60s.
              </p>
            </CardContent>
          </Card>

          {/* Control manual de valvula */}
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Zap className="w-4 h-4" /> Control manual de valvula
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-3">
              <p className="text-xs text-muted-foreground">
                Fuerza el estado de la valvula. La IA se desactiva hasta que termine.
              </p>
              <div className="grid grid-cols-2 md:grid-cols-4 gap-2">
                <Button onClick={() => handleForce(1, 1)} className="bg-blue-600">ON 1h</Button>
                <Button onClick={() => handleForce(0, 1)} variant="outline">OFF 1h</Button>
                <Button onClick={() => handleForce(1, 24)} className="bg-blue-700">ON 24h</Button>
                <Button onClick={() => handleForce(0, 24)} variant="outline">OFF 24h</Button>
              </div>
              <Button onClick={handleClearOverride} variant="destructive" className="w-full" disabled={!command?.active}>
                Cancelar override
              </Button>
              {command?.active && (
                <div className="text-xs text-amber-500 p-2 rounded bg-amber-500/10 border border-amber-500/30">
                  Override activo: {command.reason} (vence {command.until ? new Date(command.until).toLocaleString("es-PE", { timeZone: "America/Lima" }) : "indefinido"})
                </div>
              )}
            </CardContent>
          </Card>

          {/* Live logs del dispositivo */}
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center justify-between">
                <span className="flex items-center gap-2">
                  <Activity className="w-4 h-4" /> Logs en vivo
                </span>
                <span className="text-xs text-muted-foreground font-normal">
                  {deviceLogs?.length ?? 0} entradas (auto-refresh 5s)
                </span>
              </CardTitle>
            </CardHeader>
            <CardContent>
              {!deviceLogs || deviceLogs.length === 0 ? (
                <p className="text-sm text-muted-foreground py-8 text-center">
                  Sin logs. El ESP32 enviara logs cuando haga requests (cada ~10-30s).
                </p>
              ) : (
                <div className="max-h-96 overflow-y-auto space-y-1 font-mono text-[11px]">
                  {deviceLogs.map((log) => (
                    <div key={log._id} className="flex items-start gap-2 py-1 border-b border-border">
                      <span className="text-muted-foreground whitespace-nowrap">
                        {new Date(log.timestamp).toLocaleTimeString("es-PE", { timeZone: "America/Lima", hour12: false })}
                      </span>
                      <span className={
                        log.type === "error" ? "text-red-500 font-bold" :
                        log.type === "warn" ? "text-amber-500" :
                        log.type === "response" ? "text-blue-500" :
                        log.type === "request" ? "text-cyan-500" :
                        "text-muted-foreground"
                      } style={{ minWidth: 60 }}>
                        [{log.type}]
                      </span>
                      <span className="flex-1">{log.message}</span>
                      {log.data && <span className="text-muted-foreground text-[10px]">{log.data}</span>}
                    </div>
                  ))}
                </div>
              )}
            </CardContent>
          </Card>
        </div>
      )}

      {/* TAB HISTORIAL */}
      {tab === "history" && (
        <Card>
          <CardHeader>
            <CardTitle className="text-sm flex items-center justify-between">
              <span>Últimas 20 lecturas</span>
              <span className="text-xs text-muted-foreground font-normal">{totalReadings} total</span>
            </CardTitle>
          </CardHeader>
          <CardContent>
            {!telemetry || telemetry.length === 0 ? <Empty /> : (
              <div className="overflow-x-auto max-h-96 overflow-y-auto">
                <table className="w-full text-xs">
                  <thead className="sticky top-0 bg-card">
                    <tr className="text-muted-foreground border-b border-border">
                      <th className="text-left py-2 px-2">Hora Lima</th>
                      <th className="text-right py-2 px-2">MOI %</th>
                      <th className="text-right py-2 px-2">T °C</th>
                      <th className="text-right py-2 px-2">H %</th>
                      <th className="text-center py-2 px-2">V</th>
                      <th className="text-left py-2 px-2">Fuente</th>
                    </tr>
                  </thead>
                  <tbody>
                    {telemetry.slice(0, 20).map((t, i) => (
                      <tr key={i} className="border-b border-border">
                        <td className="py-1.5 px-2 font-mono">{new Date(t.timestamp).toLocaleString("es-PE", { timeZone: "America/Lima" })}</td>
                        <td className={"text-right px-2 " + (t.soil_moisture < 30 ? "text-red-500" : "")}>{t.soil_moisture.toFixed(1)}</td>
                        <td className="text-right px-2">{t.air_temperature.toFixed(1)}</td>
                        <td className="text-right px-2">{t.air_humidity.toFixed(1)}</td>
                        <td className="text-center px-2"><span className={t.valve_decision ? "text-blue-500" : "text-muted-foreground"}>{t.valve_decision ? "ON" : "OFF"}</span></td>
                        <td className="px-2">
                          <span className={"px-1.5 py-0.5 rounded text-[10px] " +
                            (t.source === "edge_ai" ? "bg-green-500/10 text-green-500" :
                             t.source === "override" ? "bg-amber-500/10 text-amber-500" :
                             t.source === "schedule" ? "bg-blue-500/10 text-blue-500" :
                             "bg-secondary text-muted-foreground")}>
                            {t.source}
                          </span>
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            )}
          </CardContent>
        </Card>
      )}
    </div>
  );
}

function TabBtn({ active, onClick, icon, label }: { active: boolean; onClick: () => void; icon: React.ReactNode; label: string }) {
  return (
    <button
      onClick={onClick}
      className={
        "px-3 py-1.5 rounded-md text-xs font-medium inline-flex items-center gap-1 transition-colors " +
        (active ? "bg-primary text-primary-foreground" : "text-muted-foreground hover:text-foreground hover:bg-secondary")
      }
    >
      {icon} {label}
    </button>
  );
}

function Kpi({ title, value, icon, accent }: { title: string; value: string; icon: React.ReactNode; accent: "green" | "blue" | "red" | "muted" }) {
  const colorMap = {
    green: "text-green-500",
    blue:  "text-blue-500",
    red:   "text-red-500",
    muted: "text-muted-foreground",
  };
  const borderMap = {
    green: "border-green-500/30",
    blue:  "border-blue-500/30",
    red:   "border-red-500/30",
    muted: "border-border",
  };
  return (
    <Card className={`h-20 ${borderMap[accent]}`}>
      <CardContent className="p-3 h-full flex flex-col justify-between">
        <div className="flex items-center justify-between text-[10px] text-muted-foreground uppercase tracking-wider">
          <span className="truncate">{title}</span>
          <span className={colorMap[accent] + " flex-shrink-0"}>{icon}</span>
        </div>
        <div className="text-lg font-bold tabular-nums whitespace-nowrap truncate">{value}</div>
      </CardContent>
    </Card>
  );
}

function Empty() {
  return <p className="text-sm text-muted-foreground py-12 text-center">Sin datos aún. Esperando lecturas…</p>;
}

function Info({ label, value, mono, valueClass }: { label: string; value: string; mono?: boolean; valueClass?: string }) {
  return (
    <div>
      <div className="text-[10px] text-muted-foreground uppercase tracking-wider">{label}</div>
      <div className={(mono ? "font-mono " : "") + "text-sm mt-0.5 " + (valueClass || "text-foreground")}>{value}</div>
    </div>
  );
}
