"use client";
import { useQuery, useMutation } from "convex/react";
import { api } from "@/convex/_generated/api";
import { Id } from "@/convex/_generated/dataModel";
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Badge } from "@/components/ui/badge";
import { Tabs, TabsList, TabsTrigger, TabsContent } from "@/components/ui/tabs";
import { Separator } from "@/components/ui/separator";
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
import { cn } from "@/lib/utils";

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
  const [chartRange, setChartRange] = useState<number>(50);
  const chartRanges = [20, 50, 100, 200];
  type Telemetry = { timestamp: number; soil_moisture: number; air_temperature: number; air_humidity: number; valve_decision: 0 | 1; source: string; node_id: string };
  const telemetryAll = (useQuery as <T>(q: any, args: any) => T | undefined)(
    api.queries.getRecentTelemetry,
    { limit: 500 }
  ) as Telemetry[] | undefined;
  const telemetry = useMemo(() => {
    return (telemetryAll ?? []).filter((t) => t.node_id === nodeId);
  }, [telemetryAll, nodeId]);

  const telemetryForChart = useMemo(() => {
    return telemetry.slice(0, chartRange);
  }, [telemetry, chartRange]);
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

  const [editingScheduleId, setEditingScheduleId] = useState<Id<"schedules"> | null>(null);
  const [showScheduleForm, setShowScheduleForm] = useState(false);
  const [scheduleForm, setScheduleForm] = useState<{ name: string; triggers: Trigger[] }>({
    name: "",
    triggers: [{ days: [1, 3, 5], hour: 7, minute: 0, duration_min: 15 }],
  });
  const [savingSchedule, setSavingSchedule] = useState(false);

  const seriesData = useMemo(() => {
    return (telemetryForChart ?? [])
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
  }, [telemetryForChart]);

  const lastValve = telemetry?.[0]?.valve_decision ?? 0;
  const lastSoil = state?.soil_moisture ?? telemetry?.[0]?.soil_moisture ?? 0;
  const totalReadings = telemetry?.length ?? 0;
  const isOnline = node ? now > 0 && (now - node.last_seen) < 60000 : false;
  const activeSchedules = (schedules ?? []).filter((s) => s.enabled);

  const activeHours = command?.active && command.until
    ? Math.round((command.until - Date.now()) / 3600000)
    : 0;
  const is1h = activeHours > 0 && activeHours <= 2;
  const is24h = activeHours > 2;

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
  }
  async function deleteScheduleById(id: Id<"schedules">) {
    if (!confirm("Eliminar este schedule?")) return;
    await deleteSchedule({ id });
  }

  if (!node) {
    return (
      <div className="flex flex-col items-center justify-center py-20 gap-4 animate-in">
        <div className="text-center">
          <p className="text-foreground font-medium">Nodo no encontrado</p>
          <p className="text-sm text-muted-foreground mt-1">{nodeId}</p>
        </div>
        <Button asChild variant="outline">
          <Link href="/">
            <ArrowLeft className="h-4 w-4 mr-2" />
            Volver al dashboard
          </Link>
        </Button>
      </div>
    );
  }

  return (
    <div className="space-y-4 sm:space-y-5 animate-in">
      {/* Header */}
      <div>
        <Link
          href="/"
          className="text-xs text-muted-foreground hover:text-foreground inline-flex items-center gap-1 mb-3 transition-colors"
        >
          <ArrowLeft className="h-3 w-3" /> Volver
        </Link>
        <div className="flex items-start justify-between gap-3">
          <div className="min-w-0">
            <div className="flex items-center gap-2.5 flex-wrap">
              <h1 className="text-xl sm:text-2xl font-bold tracking-tight truncate">
                {node.node_id}
              </h1>
              <Badge variant={isOnline ? "success" : "danger"} className="gap-1 flex-shrink-0">
                <span className={cn(
                  "h-1.5 w-1.5 rounded-full",
                  isOnline ? "bg-green-500" : "bg-red-500"
                )} />
                {isOnline ? "online" : "offline"}
              </Badge>
            </div>
            <p className="text-xs text-muted-foreground mt-1">
              FW: <span className="font-mono">{node.firmware || "—"}</span>
              {" · "}
              {new Date(node.last_heartbeat).toLocaleString("es-PE", { timeZone: "America/Lima" })}
            </p>
          </div>
        </div>
      </div>

      {/* Tabs - scrollable on mobile */}
      <Tabs value={tab} onValueChange={(v) => setTab(v as Tab)}>
        <div className="overflow-x-auto scrollbar-thin -mx-4 px-4 sm:mx-0 sm:px-0">
          <TabsList className="w-full sm:w-auto justify-start">
            <TabsTrigger value="live" className="gap-1.5 text-xs">
              <Activity className="h-3.5 w-3.5" /> <span className="hidden sm:inline">Live</span><span className="sm:hidden">Live</span>
            </TabsTrigger>
            <TabsTrigger value="automation" className="gap-1.5 text-xs">
              <Power className="h-3.5 w-3.5" /> <span className="hidden sm:inline">Automatizacion</span><span className="sm:hidden">Auto</span>
            </TabsTrigger>
            <TabsTrigger value="debug" className="gap-1.5 text-xs">
              <Cpu className="h-3.5 w-3.5" /> Debug
            </TabsTrigger>
            <TabsTrigger value="history" className="gap-1.5 text-xs">
              <Clock className="h-3.5 w-3.5" /> <span className="hidden sm:inline">Historial</span><span className="sm:hidden">Hist.</span>
            </TabsTrigger>
          </TabsList>
        </div>

        {/* Override indicator */}
        {command?.active && (
          <Card className="border-amber-500/30 bg-amber-500/5">
            <CardContent className="p-3.5 sm:p-4 flex items-center justify-between flex-wrap gap-2">
              <div className="flex items-center gap-2">
                <span className="h-2 w-2 rounded-full bg-amber-500 animate-pulse flex-shrink-0" />
                <div className="text-sm">
                  <span className="text-amber-500 font-medium">IA pausada</span>
                  <span className="text-muted-foreground"> · {command.reason}</span>
                </div>
              </div>
              <Button size="sm" onClick={handleClearOverride} className="bg-green-600 hover:bg-green-700">
                Reanudar IA
              </Button>
            </CardContent>
          </Card>
        )}

        {/* TAB LIVE */}
        <TabsContent value="live" className="space-y-4 mt-4">
          <div className="flex items-center justify-between gap-2 flex-wrap">
            <div className="grid grid-cols-3 sm:grid-cols-5 gap-2 sm:gap-3 w-full sm:w-auto">
              <Kpi title="MOI" value={state ? `${state.soil_moisture.toFixed(1)}%` : "—"} icon={<Droplets className="h-4 w-4" />} accent={state && state.soil_moisture < 30 ? "red" : "green"} />
              <Kpi title="Temp" value={state ? `${state.air_temperature.toFixed(1)}°C` : "—"} icon={<Thermometer className="h-4 w-4" />} accent="muted" />
              <Kpi title="Hum" value={state ? `${state.air_humidity.toFixed(1)}%` : "—"} icon={<Activity className="h-4 w-4" />} accent="muted" />
              <Kpi title="Valvula" value={lastValve ? "ON" : "OFF"} icon={<Zap className="h-4 w-4" />} accent={lastValve ? "blue" : "muted"} />
              <Kpi title="Lecturas" value={String(totalReadings)} icon={<Gauge className="h-4 w-4" />} accent="muted" />
            </div>
            <div className="flex items-center gap-2">
              <span className="text-xs text-muted-foreground">Rango:</span>
              <div className="flex gap-0.5 bg-muted rounded-lg p-0.5">
                {chartRanges.map((r) => (
                  <button
                    key={r}
                    onClick={() => setChartRange(r)}
                    className={cn(
                      "px-2 py-1 rounded-md text-xs font-medium transition-all",
                      chartRange === r
                        ? "bg-background text-foreground shadow-sm"
                        : "text-muted-foreground hover:text-foreground"
                    )}
                  >
                    {r}
                  </button>
                ))}
              </div>
            </div>
          </div>

          <Card>
            <CardHeader className="pb-2">
              <CardTitle className="text-sm">Humedad del suelo</CardTitle>
            </CardHeader>
            <CardContent>
              {seriesData.length === 0 ? <Empty /> : (
                <ResponsiveContainer width="100%" height={220}>
                  <AreaChart data={seriesData}>
                    <XAxis dataKey="time" tick={{ fontSize: 10 }} interval="preserveStartEnd" stroke="hsl(var(--muted-foreground))" />
                    <YAxis domain={[0, 100]} tick={{ fontSize: 10 }} stroke="hsl(var(--muted-foreground))" />
                    <ReferenceLine y={30} stroke="#ef4444" strokeDasharray="3 3" />
                    <Tooltip contentStyle={{ background: "hsl(var(--card))", border: "1px solid hsl(var(--border))", borderRadius: 8 }}
                      labelFormatter={(_, p) => p && p[0]?.payload?.fullTime || ""} isAnimationActive={false} />
                    <Area type="monotone" dataKey="soil" stroke="#22c55e" fill="#22c55e" fillOpacity={0.15} strokeWidth={2} isAnimationActive={false} dot={false} />
                  </AreaChart>
                </ResponsiveContainer>
              )}
            </CardContent>
          </Card>

          <div className="grid grid-cols-1 sm:grid-cols-2 gap-4">
            <Card>
              <CardHeader className="pb-2">
                <CardTitle className="text-sm">Temperatura del aire</CardTitle>
              </CardHeader>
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
              <CardHeader className="pb-2">
                <CardTitle className="text-sm">Humedad del aire</CardTitle>
              </CardHeader>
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
        </TabsContent>

        {/* TAB AUTOMATIZACION */}
        <TabsContent value="automation" className="space-y-4 mt-4">
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Power className="h-4 w-4" /> Control de valvula
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-4">
              <div className="flex items-start justify-between flex-wrap gap-3">
                <p className="text-xs text-muted-foreground flex-1">
                  Activa un override temporal. La IA se desactiva hasta que termine o lo canceles.
                  {activeSchedules.length > 0 && (
                    <span className="block mt-1.5 text-amber-500">
                      Hay {activeSchedules.length} schedule(s) activo(s): {activeSchedules.map((s) => s.name).join(", ")}
                    </span>
                  )}
                </p>
                {command?.active && command.until && (
                  <div className="text-center px-4 py-2 rounded-xl bg-amber-500/10 border border-amber-500/20">
                    <div className="text-[10px] text-amber-500 uppercase tracking-wider font-medium">Tiempo restante</div>
                    <CountdownTimer targetTime={command.until} />
                  </div>
                )}
              </div>
              <div className="grid grid-cols-2 gap-2">
                <ValveButton
                  label="ON" hours={1}
                  active={!!(command?.active && command.command === 1 && is1h)}
                  color="blue"
                  onClick={() => handleForce(1, 1)}
                />
                <ValveButton
                  label="OFF" hours={1}
                  active={!!(command?.active && command.command === 0 && is1h)}
                  color="red"
                  onClick={() => handleForce(0, 1)}
                />
                <ValveButton
                  label="ON" hours={24}
                  active={!!(command?.active && command.command === 1 && is24h)}
                  color="blue"
                  onClick={() => handleForce(1, 24)}
                />
                <ValveButton
                  label="OFF" hours={24}
                  active={!!(command?.active && command.command === 0 && is24h)}
                  color="red"
                  onClick={() => handleForce(0, 24)}
                />
              </div>
              {command?.active && (
                <div className="p-3 rounded-xl bg-amber-500/10 border border-amber-500/20 text-sm">
                  <div className="flex items-center gap-2">
                    <span className="h-2 w-2 rounded-full bg-amber-500 animate-pulse" />
                    <span className="font-medium text-amber-500">Override activo</span>
                  </div>
                  <div className="text-xs text-muted-foreground mt-1">{command.reason}</div>
                </div>
              )}
              <Button onClick={handleClearOverride} variant="destructive" className="w-full" disabled={!command?.active}>
                Cancelar override
              </Button>
            </CardContent>
          </Card>

          <div className="flex items-center justify-between">
            <h2 className="text-base font-semibold">Schedules ({schedules?.length ?? 0})</h2>
            <Button
              onClick={() => { setShowScheduleForm(!showScheduleForm); resetScheduleForm(); }}
              size="sm"
              className={showScheduleForm ? "bg-muted text-foreground hover:bg-muted/80" : ""}
            >
              {showScheduleForm ? <X className="h-4 w-4 mr-1" /> : <Plus className="h-4 w-4 mr-1" />}
              {showScheduleForm ? "Cancelar" : "Nuevo"}
            </Button>
          </div>

          {showScheduleForm && (
            <Card className="border-primary/30">
              <CardHeader>
                <CardTitle className="text-sm">{editingScheduleId ? "Editar schedule" : "Nuevo schedule"}</CardTitle>
              </CardHeader>
              <CardContent className="space-y-4">
                <div>
                  <label className="text-xs text-muted-foreground font-medium">Nombre</label>
                  <Input value={scheduleForm.name} onChange={(e) => setScheduleForm({ ...scheduleForm, name: e.target.value })} className="mt-1.5" />
                </div>
                <div>
                  <div className="flex items-center justify-between mb-2">
                    <label className="text-xs text-muted-foreground font-medium">Triggers ({scheduleForm.triggers.length})</label>
                    <Button size="sm" variant="outline" onClick={addTrigger}><Plus className="h-3 w-3 mr-1" /> Agregar</Button>
                  </div>
                  <div className="space-y-3">
                    {scheduleForm.triggers.map((t, tIdx) => (
                      <div key={tIdx} className="bg-muted border border-border rounded-xl p-3 space-y-2.5">
                        <div className="flex items-center justify-between">
                          <div className="text-xs font-medium">Trigger #{tIdx + 1}</div>
                          <div className="flex gap-0.5">
                            <Button size="sm" variant="ghost" onClick={() => moveTrigger(tIdx, -1)} disabled={tIdx === 0} className="h-7 w-7 p-0"><ChevronUp className="h-3 w-3" /></Button>
                            <Button size="sm" variant="ghost" onClick={() => moveTrigger(tIdx, 1)} disabled={tIdx === scheduleForm.triggers.length - 1} className="h-7 w-7 p-0"><ChevronDown className="h-3 w-3" /></Button>
                            <Button size="sm" variant="ghost" onClick={() => removeTrigger(tIdx)} disabled={scheduleForm.triggers.length <= 1} className="h-7 w-7 p-0 text-red-500 hover:text-red-600"><Trash2 className="h-3 w-3" /></Button>
                          </div>
                        </div>
                        <div className="grid grid-cols-7 gap-1">
                          {DAY_NAMES.map((d, i) => (
                            <button
                              key={i}
                              onClick={() => toggleDayInTrigger(tIdx, i)}
                              className={cn(
                                "h-8 rounded-lg text-xs font-bold transition-all",
                                t.days.includes(i)
                                  ? "bg-primary text-primary-foreground shadow-sm"
                                  : "bg-background text-muted-foreground border border-border hover:border-primary/30"
                              )}
                            >
                              {d}
                            </button>
                          ))}
                        </div>
                        <div className="grid grid-cols-3 gap-2">
                          <div>
                            <label className="text-[10px] text-muted-foreground">Hora</label>
                            <Input type="number" min={0} max={23} value={t.hour} onChange={(e) => updateTrigger(tIdx, { hour: Math.min(23, Math.max(0, +e.target.value)) })} className="text-center h-9" />
                          </div>
                          <div>
                            <label className="text-[10px] text-muted-foreground">Min</label>
                            <Input type="number" min={0} max={59} step={5} value={t.minute} onChange={(e) => updateTrigger(tIdx, { minute: Math.min(59, Math.max(0, +e.target.value)) })} className="text-center h-9" />
                          </div>
                          <div>
                            <label className="text-[10px] text-muted-foreground">Duracion</label>
                            <Input type="number" min={1} max={60} value={t.duration_min} onChange={(e) => updateTrigger(tIdx, { duration_min: Math.min(60, Math.max(1, +e.target.value)) })} className="text-center h-9" />
                          </div>
                        </div>
                      </div>
                    ))}
                  </div>
                </div>
                <Button onClick={saveSchedule} disabled={savingSchedule} className="w-full">
                  {savingSchedule ? <Loader2 className="h-4 w-4 animate-spin mr-1" /> : <Save className="h-4 w-4 mr-1" />}
                  {editingScheduleId ? "Guardar cambios" : "Crear schedule"}
                </Button>
              </CardContent>
            </Card>
          )}

          {!schedules || schedules.length === 0 ? (
            <Card>
              <CardContent className="p-10 text-center">
                <div className="mx-auto mb-3 flex h-12 w-12 items-center justify-center rounded-2xl bg-muted">
                  <Calendar className="h-6 w-6 text-muted-foreground/50" />
                </div>
                <p className="text-sm font-medium text-foreground">Sin schedules</p>
                <p className="text-xs text-muted-foreground mt-1">Crea uno para automatizar el riego</p>
              </CardContent>
            </Card>
          ) : (
            <div className="grid grid-cols-1 sm:grid-cols-2 gap-4">
              {schedules.map((s) => {
                const triggers: Trigger[] = s.triggers || [];
                return (
                  <Card key={s._id} className={s.enabled ? "border-primary/30" : ""}>
                    <CardContent className="p-4 space-y-3">
                      <div className="flex items-start justify-between">
                        <div className="flex items-center gap-2">
                          <h3 className="font-semibold text-sm">{s.name}</h3>
                          {s.enabled && (
                            <Badge variant="success" className="text-[10px] px-1.5 py-0 gap-1">
                              <Power className="h-2.5 w-2.5" /> activo
                            </Badge>
                          )}
                        </div>
                        <div className="flex gap-0.5">
                          <Button size="sm" variant="ghost" onClick={() => startEditSchedule(s)} className="h-8 w-8 p-0"><Edit3 className="h-4 w-4" /></Button>
                          <Button size="sm" variant="ghost" onClick={() => deleteScheduleById(s._id)} className="h-8 w-8 p-0 text-red-500 hover:text-red-600"><Trash2 className="h-4 w-4" /></Button>
                        </div>
                      </div>
                      {triggers.map((t, tIdx) => {
                        const allDays = t.days.length === 7;
                        return (
                          <div key={tIdx} className="flex items-center gap-3 text-sm bg-muted rounded-lg p-2.5">
                            <div className="flex items-center gap-1.5">
                              {t.hour < 12 ? <Sunrise className="h-3.5 w-3.5 text-amber-500" /> : <Sunset className="h-3.5 w-3.5 text-orange-500" />}
                              <span className="font-mono text-base font-bold tabular-nums">
                                {String(t.hour).padStart(2, "0")}:{String(t.minute).padStart(2, "0")}
                              </span>
                            </div>
                            <div className="flex items-center gap-1 text-muted-foreground text-xs">
                              <Droplets className="h-3 w-3" /><span>{t.duration_min}m</span>
                            </div>
                            <div className="flex-1 flex flex-wrap gap-1">
                              {allDays ? (
                                <Badge variant="info" className="text-[10px]">todos</Badge>
                              ) : (
                                t.days.map((d) => (
                                  <span key={d} className="text-[10px] px-1.5 py-0.5 rounded-md bg-muted text-muted-foreground">
                                    {DAY_NAMES[d]}
                                  </span>
                                ))
                              )}
                            </div>
                          </div>
                        );
                      })}
                      <Button
                        onClick={() => toggleScheduleActive(s._id, !!s.enabled)}
                        className={cn("w-full", s.enabled ? "bg-amber-600 hover:bg-amber-700" : "")}
                        variant={s.enabled ? "default" : "default"}
                      >
                        <Power className="h-4 w-4 mr-1" /> {s.enabled ? "Desactivar" : "Activar"}
                      </Button>
                    </CardContent>
                  </Card>
                );
              })}
            </div>
          )}
        </TabsContent>

        {/* TAB DEBUG */}
        <TabsContent value="debug" className="space-y-4 mt-4">
          <Card className="border-green-500/20">
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Activity className="h-4 w-4 text-green-500" /> Estado actual
              </CardTitle>
            </CardHeader>
            <CardContent>
              <div className="grid grid-cols-2 sm:grid-cols-5 gap-3">
                <StatCard icon={<Droplets className="h-5 w-5 text-blue-500" />} value={`${state?.soil_moisture.toFixed(1) ?? "—"}%`} label="MOI Suelo" />
                <StatCard icon={<Thermometer className="h-5 w-5 text-orange-500" />} value={`${state?.air_temperature.toFixed(1) ?? "—"}°C`} label="Temperatura" />
                <StatCard icon={<Activity className="h-5 w-5 text-cyan-500" />} value={`${state?.air_humidity.toFixed(1) ?? "—"}%`} label="Humedad Aire" />
                <StatCard
                  icon={<Zap className={cn("h-5 w-5", lastValve ? "text-blue-500" : "text-muted-foreground")} />}
                  value={lastValve ? "ON" : "OFF"}
                  label="Valvula"
                  valueClass={lastValve ? "text-blue-500" : ""}
                />
                <StatCard
                  icon={<span className={cn("inline-block h-3 w-3 rounded-full", isOnline ? "bg-green-500" : "bg-red-500")} />}
                  value={isOnline ? "Online" : "Offline"}
                  label="Conexion"
                  valueClass={isOnline ? "text-green-500" : "text-red-500"}
                />
              </div>
            </CardContent>
          </Card>

          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Cpu className="h-4 w-4" /> Informacion del dispositivo
              </CardTitle>
            </CardHeader>
            <CardContent>
              <div className="grid grid-cols-2 sm:grid-cols-4 gap-4 text-sm">
                <Info label="Node ID" value={node.node_id} mono />
                <Info label="Firmware" value={node.firmware || "—"} mono />
                <Info label="Estado" value={isOnline ? "online" : "offline"} valueClass={isOnline ? "text-green-500" : "text-red-500"} />
                <Info label="Ultimo seen" value={node.last_seen ? new Date(node.last_seen).toLocaleString("es-PE", { timeZone: "America/Lima" }) : "—"} />
              </div>
            </CardContent>
          </Card>

          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Power className="h-4 w-4" /> Modo de operacion
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-4">
              <div className="flex items-center justify-between flex-wrap gap-3">
                <div className="flex-1 min-w-0">
                  <div className="text-sm font-medium">
                    {deviceConfig?.simulation_mode ? "Modo simulacion" : "Modo sensores reales"}
                  </div>
                  <div className="text-xs text-muted-foreground mt-0.5">
                    {deviceConfig?.simulation_mode
                      ? "El ESP32 genera datos simulados aleatorios (sin hardware)."
                      : "El ESP32 lee los sensores fisicos conectados."}
                  </div>
                </div>
                <div className="flex items-center gap-2">
                  <Badge variant={deviceConfig?.simulation_mode ? "warning" : "success"}>
                    {deviceConfig?.simulation_mode ? "SIMULACION" : "REAL"}
                  </Badge>
                  <Button
                    onClick={() => setSimulationMode({ node_id: nodeId, enabled: !deviceConfig?.simulation_mode })}
                    variant={deviceConfig?.simulation_mode ? "default" : "outline"}
                    size="sm"
                  >
                    Cambiar a {deviceConfig?.simulation_mode ? "REAL" : "SIM"}
                  </Button>
                </div>
              </div>
              <p className="text-xs text-muted-foreground">
                Por defecto el ESP32 usa sensores reales. Activa simulacion solo para pruebas sin hardware.
              </p>
            </CardContent>
          </Card>

          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center gap-2">
                <Zap className="h-4 w-4" /> Control manual de valvula
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-4">
              <div className="flex items-center justify-between flex-wrap gap-3">
                <p className="text-xs text-muted-foreground flex-1">
                  Fuerza el estado de la valvula. La IA se desactiva hasta que termine.
                </p>
                {command?.active && command.until && (
                  <div className="text-center px-4 py-2 rounded-xl bg-amber-500/10 border border-amber-500/20">
                    <div className="text-[10px] text-amber-500 uppercase tracking-wider font-medium">Tiempo restante</div>
                    <CountdownTimer targetTime={command.until} />
                  </div>
                )}
              </div>
              <div className="grid grid-cols-2 gap-2">
                <ValveButton label="ON" hours={1} active={!!(command?.active && command.command === 1 && is1h)} color="blue" onClick={() => handleForce(1, 1)} />
                <ValveButton label="OFF" hours={1} active={!!(command?.active && command.command === 0 && is1h)} color="red" onClick={() => handleForce(0, 1)} />
                <ValveButton label="ON" hours={24} active={!!(command?.active && command.command === 1 && is24h)} color="blue" onClick={() => handleForce(1, 24)} />
                <ValveButton label="OFF" hours={24} active={!!(command?.active && command.command === 0 && is24h)} color="red" onClick={() => handleForce(0, 24)} />
              </div>
              {command?.active && (
                <div className="p-3 rounded-xl bg-amber-500/10 border border-amber-500/20 text-sm">
                  <div className="flex items-center gap-2">
                    <span className="h-2 w-2 rounded-full bg-amber-500 animate-pulse" />
                    <span className="font-medium text-amber-500">Override activo</span>
                  </div>
                  <div className="text-xs text-muted-foreground mt-1">{command.reason}</div>
                </div>
              )}
              <Button onClick={handleClearOverride} variant="destructive" className="w-full" disabled={!command?.active}>
                Cancelar override
              </Button>
            </CardContent>
          </Card>

          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center justify-between">
                <span className="flex items-center gap-2">
                  <Activity className="h-4 w-4" /> Logs en vivo
                </span>
                <Badge variant="secondary" className="font-mono text-[10px]">
                  {deviceLogs?.length ?? 0}
                </Badge>
              </CardTitle>
            </CardHeader>
            <CardContent>
              {!deviceLogs || deviceLogs.length === 0 ? (
                <p className="text-sm text-muted-foreground py-10 text-center">
                  Sin logs. El ESP32 enviara logs cuando haga requests.
                </p>
              ) : (
                <div className="max-h-96 overflow-y-auto scrollbar-thin space-y-0.5 font-mono text-[11px]">
                  {deviceLogs.map((log) => (
                    <div key={log._id} className="flex items-start gap-2 py-1.5 border-b border-border/50 last:border-0">
                      <span className="text-muted-foreground whitespace-nowrap tabular-nums">
                        {new Date(log.timestamp).toLocaleTimeString("es-PE", { timeZone: "America/Lima", hour12: false })}
                      </span>
                      <span
                        className={cn(
                          "font-medium whitespace-nowrap",
                          log.type === "error" ? "text-red-500" :
                          log.type === "warn" ? "text-amber-500" :
                          log.type === "response" ? "text-blue-500" :
                          log.type === "request" ? "text-cyan-500" :
                          "text-muted-foreground"
                        )}
                        style={{ minWidth: 56 }}
                      >
                        [{log.type}]
                      </span>
                      <span className="flex-1 min-w-0">{log.message}</span>
                      {log.data && <span className="text-muted-foreground text-[10px] truncate max-w-[100px]">{log.data}</span>}
                    </div>
                  ))}
                </div>
              )}
            </CardContent>
          </Card>
        </TabsContent>

        {/* TAB HISTORIAL */}
        <TabsContent value="history" className="mt-4">
          <Card>
            <CardHeader>
              <CardTitle className="text-sm flex items-center justify-between">
                <span>Historial completo</span>
                <Badge variant="secondary" className="font-mono text-[10px]">
                  {totalReadings} lecturas
                </Badge>
              </CardTitle>
            </CardHeader>
            <CardContent>
              {!telemetry || telemetry.length === 0 ? <Empty /> : (
                <div className="overflow-x-auto scrollbar-thin -mx-5 px-5 sm:mx-0 sm:px-0">
                  <table className="w-full text-xs">
                    <thead className="sticky top-0 bg-card">
                      <tr className="text-muted-foreground border-b border-border">
                        <th className="text-left py-2 px-2 font-medium">Hora Lima</th>
                        <th className="text-right py-2 px-2 font-medium">MOI %</th>
                        <th className="text-right py-2 px-2 font-medium">T °C</th>
                        <th className="text-right py-2 px-2 font-medium">H %</th>
                        <th className="text-center py-2 px-2 font-medium">V</th>
                        <th className="text-left py-2 px-2 font-medium">Fuente</th>
                      </tr>
                    </thead>
                    <tbody>
                      {telemetry.map((t, i) => (
                        <tr key={i} className="border-b border-border/50 hover:bg-muted/50 transition-colors">
                          <td className="py-1.5 px-2 font-mono tabular-nums whitespace-nowrap">
                            {new Date(t.timestamp).toLocaleString("es-PE", { timeZone: "America/Lima" })}
                          </td>
                          <td className={cn("text-right px-2 tabular-nums", t.soil_moisture < 30 ? "text-red-500 font-medium" : "")}>
                            {t.soil_moisture.toFixed(1)}
                          </td>
                          <td className="text-right px-2 tabular-nums">{t.air_temperature.toFixed(1)}</td>
                          <td className="text-right px-2 tabular-nums">{t.air_humidity.toFixed(1)}</td>
                          <td className="text-center px-2">
                            <span className={cn("font-medium", t.valve_decision ? "text-blue-500" : "text-muted-foreground")}>
                              {t.valve_decision ? "ON" : "OFF"}
                            </span>
                          </td>
                          <td className="px-2">
                            <Badge
                              variant={
                                t.source === "edge_ai" ? "success" :
                                t.source === "override" ? "warning" :
                                t.source === "schedule" ? "info" :
                                "secondary"
                              }
                              className="text-[10px]"
                            >
                              {t.source}
                            </Badge>
                          </td>
                        </tr>
                      ))}
                    </tbody>
                  </table>
                </div>
              )}
            </CardContent>
          </Card>
        </TabsContent>
      </Tabs>
    </div>
  );
}

function ValveButton({
  label,
  hours,
  active,
  color,
  onClick,
}: {
  label: string;
  hours: number;
  active: boolean;
  color: "blue" | "red";
  onClick: () => void;
}) {
  return (
    <Button
      onClick={onClick}
      variant={active ? "default" : "outline"}
      className={cn(
        "font-bold h-11",
        active && color === "blue" && "bg-blue-600 hover:bg-blue-700 border-blue-600 ring-2 ring-blue-400/50",
        active && color === "red" && "bg-red-600 hover:bg-red-700 border-red-600 ring-2 ring-red-400/50",
        !active && "text-muted-foreground"
      )}
    >
      {label} {hours}h
    </Button>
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
  accent: "green" | "blue" | "red" | "muted";
}) {
  const accentStyles = {
    green: "text-green-600 dark:text-green-400",
    blue: "text-blue-600 dark:text-blue-400",
    red: "text-red-600 dark:text-red-400",
    muted: "text-muted-foreground",
  };
  const iconStyles = {
    green: "text-green-600 dark:text-green-400",
    blue: "text-blue-600 dark:text-blue-400",
    red: "text-red-600 dark:text-red-400",
    muted: "text-muted-foreground",
  };

  return (
    <div className="rounded-xl bg-muted/50 border border-border p-2.5 sm:p-3">
      <div className="flex items-center justify-between mb-1.5">
        <span className="text-[10px] text-muted-foreground uppercase tracking-wider font-medium truncate max-w-[65%]">
          {title}
        </span>
        <span className={cn("flex-shrink-0", iconStyles[accent])}>{icon}</span>
      </div>
      <div className={cn("text-base sm:text-lg font-bold tabular-nums whitespace-nowrap", accentStyles[accent])}>
        {value}
      </div>
    </div>
  );
}

function Empty() {
  return (
    <div className="py-12 text-center">
      <p className="text-sm text-muted-foreground">Sin datos aun. Esperando lecturas</p>
    </div>
  );
}

function Info({ label, value, mono, valueClass }: { label: string; value: string; mono?: boolean; valueClass?: string }) {
  return (
    <div>
      <div className="text-[10px] text-muted-foreground uppercase tracking-wider font-medium">{label}</div>
      <div className={cn("text-sm mt-0.5 truncate", mono && "font-mono", valueClass || "text-foreground")}>
        {value}
      </div>
    </div>
  );
}

function StatCard({ icon, value, label, valueClass }: { icon: React.ReactNode; value: string; label: string; valueClass?: string }) {
  return (
    <div className="text-center p-3 rounded-xl bg-muted/50 border border-border">
      <div className="flex justify-center mb-1.5">{icon}</div>
      <div className={cn("text-xl sm:text-2xl font-bold tabular-nums", valueClass || "text-foreground")}>{value}</div>
      <div className="text-[10px] text-muted-foreground uppercase tracking-wider font-medium mt-0.5">{label}</div>
    </div>
  );
}

function CountdownTimer({ targetTime }: { targetTime: number }) {
  const [remaining, setRemaining] = useState(0);
  useEffect(() => {
    const update = () => {
      const diff = Math.max(0, targetTime - Date.now());
      setRemaining(diff);
    };
    update();
    const t = setInterval(update, 1000);
    return () => clearInterval(t);
  }, [targetTime]);

  const hours = Math.floor(remaining / 3600000);
  const minutes = Math.floor((remaining % 3600000) / 60000);
  const seconds = Math.floor((remaining % 60000) / 1000);

  if (remaining === 0) return <span className="text-lg font-bold text-muted-foreground tabular-nums">--:--:--</span>;

  return (
    <span className="text-lg font-bold font-mono text-amber-500 tabular-nums">
      {String(hours).padStart(2, "0")}:{String(minutes).padStart(2, "0")}:{String(seconds).padStart(2, "0")}
    </span>
  );
}
