import { useCallback, useEffect, useState } from "react";
import { Activity, Cpu, Gauge, HeartPulse, ShieldAlert } from "lucide-react";
import { api, buildWsUrl } from "./api/client";
import { AdaptivePanel } from "./components/AdaptivePanel";
import { ConnectionHeader } from "./components/ConnectionHeader";
import { FaultRecoveryPanel } from "./components/FaultRecoveryPanel";
import { OverviewPanel } from "./components/OverviewPanel";
import { RuntimePanel } from "./components/RuntimePanel";
import { SensorPanel } from "./components/SensorPanel";
import type {
  AdaptiveEvent,
  DeviceInfo,
  FaultEvent,
  HealthSnapshot,
  RecoveryEvent,
  RuntimeMetric,
  SensorMetadata,
  SensorReading,
} from "./types/telemetry";

type TabId = "overview" | "sensors" | "runtime" | "faults" | "adaptive";

const TABS: Array<{ id: TabId; label: string; icon: typeof HeartPulse }> = [
  { id: "overview", label: "Overview", icon: HeartPulse },
  { id: "sensors", label: "Sensors", icon: Activity },
  { id: "runtime", label: "Runtime", icon: Cpu },
  { id: "faults", label: "Faults & Recovery", icon: ShieldAlert },
  { id: "adaptive", label: "Adaptive", icon: Gauge },
];

export function App() {
  const [activeTab, setActiveTab] = useState<TabId>("overview");
  const [devices, setDevices] = useState<DeviceInfo[]>([]);
  const [selectedDeviceId, setSelectedDeviceId] = useState<string>("");
  const [backendConnected, setBackendConnected] = useState<boolean>(false);
  const [mqttConnected, setMqttConnected] = useState<boolean>(false);
  const [wsConnected, setWsConnected] = useState<boolean>(false);
  const [loading, setLoading] = useState<boolean>(true);
  const [errorMsg, setErrorMsg] = useState<string | null>(null);
  const [lastTelemetryAt, setLastTelemetryAt] = useState<string | null>(null);
  const [nowMs, setNowMs] = useState<number>(() => Date.now());

  const [metadata, setMetadata] = useState<SensorMetadata[]>([]);
  const [latestSensors, setLatestSensors] = useState<Record<string, SensorReading>>({});
  const [sensorHistory, setSensorHistory] = useState<SensorReading[]>([]);
  const [healthHistory, setHealthHistory] = useState<HealthSnapshot[]>([]);
  const [runtimeHistory, setRuntimeHistory] = useState<RuntimeMetric[]>([]);
  const [faults, setFaults] = useState<FaultEvent[]>([]);
  const [recoveries, setRecoveries] = useState<RecoveryEvent[]>([]);
  const [adaptiveEvents, setAdaptiveEvents] = useState<AdaptiveEvent[]>([]);

  useEffect(() => {
    const id = window.setInterval(() => setNowMs(Date.now()), 2000);
    return () => window.clearInterval(id);
  }, []);

  const loadDeviceData = useCallback(async (devId: string) => {
    if (!devId) return;
    const [healthRes, sensorsRes, runtimeRes, faultsRes, recRes, adaptRes] = await Promise.all([
      api.getDeviceHealth(devId),
      api.getDeviceSensors(devId),
      api.getDeviceRuntime(devId),
      api.getDeviceFaults(devId),
      api.getDeviceRecovery(devId),
      api.getDeviceAdaptive(devId),
    ]);
    setHealthHistory(healthRes);
    setMetadata(sensorsRes.metadata);
    setLatestSensors(sensorsRes.latest);
    setSensorHistory(sensorsRes.history);
    setRuntimeHistory(runtimeRes);
    setFaults(faultsRes);
    setRecoveries(recRes);
    setAdaptiveEvents(adaptRes);
  }, []);

  const bootstrap = useCallback(async () => {
    try {
      setLoading(true);
      const [bh, devs] = await Promise.all([api.getBackendHealth(), api.getDevices()]);
      setBackendConnected(bh.status === "ok");
      setMqttConnected(bh.mqtt_connected);
      setDevices(devs);
      setErrorMsg(null);

      if (devs.length > 0) {
        const targetId = devs[0].device_id;
        setSelectedDeviceId(targetId);
        const targetDev = devs.find((d) => d.device_id === targetId);
        if (targetDev?.last_seen_at) {
          setLastTelemetryAt(targetDev.last_seen_at);
        }
        await loadDeviceData(targetId);
      }
    } catch (err) {
      setBackendConnected(false);
      setErrorMsg(err instanceof Error ? err.message : "Backend unreachable");
    } finally {
      setLoading(false);
    }
  }, [loadDeviceData]);

  useEffect(() => {
    void bootstrap();
  }, [bootstrap]);

  useEffect(() => {
    let ws: WebSocket | null = null;
    let timer: number | null = null;
    let disposed = false;

    const connect = () => {
      if (disposed) return;
      try {
        ws = new WebSocket(buildWsUrl());
      } catch {
        setWsConnected(false);
        timer = window.setTimeout(connect, 3000);
        return;
      }

      ws.onopen = () => setWsConnected(true);
      ws.onclose = () => {
        setWsConnected(false);
        if (!disposed) {
          timer = window.setTimeout(connect, 3000);
        }
      };
      ws.onerror = () => setWsConnected(false);
      ws.onmessage = (event) => {
        try {
          const msg = JSON.parse(event.data as string);
          if (msg.type === "ws_connected" || msg.type === "pong") {
            setMqttConnected(Boolean(msg.mqtt_connected));
            setBackendConnected(true);
            return;
          }
          if (msg.received_at) {
            setLastTelemetryAt(msg.received_at as string);
          }

          const msgDev = msg.device_id as string | undefined;
          if (!msgDev) return;

          if (msg.type === "device_status") {
            setDevices((prev) =>
              prev.map((d) => (d.device_id === msgDev ? { ...d, online: Boolean(msg.online) } : d)),
            );
          }

          if (msgDev !== selectedDeviceId && selectedDeviceId !== "") return;

          if (msg.type === "sensors_batch" && Array.isArray(msg.items)) {
            const receivedAt = (msg.received_at as string) || new Date().toISOString();
            const incoming: SensorReading[] = msg.items.map((it: Record<string, unknown>) => ({
              device_id: msgDev,
              sensor_id: String(it.id),
              sensor_idx: Number(it.idx ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: receivedAt,
              value: Number(it.val ?? 0),
              status_code: Number(it.rc ?? 0),
              comm_ok: Boolean(it.comm_ok),
              latency_us: Number(it.lat_us ?? 0),
              interval_ms: Number(it.interval_ms ?? 0),
              health_score: Number(it.score ?? 0),
              health_state: String(it.state ?? "HEALTHY"),
              success_reads: Number(it.ok_cnt ?? 0),
              error_reads: Number(it.err_cnt ?? 0),
              timeout_count: Number(it.to_cnt ?? 0),
              cache_hits: Number(it.cache_hits ?? 0),
              cache_misses: Number(it.cache_misses ?? 0),
            }));
            setLatestSensors((prev) => {
              const next = { ...prev };
              for (const r of incoming) next[r.sensor_id] = r;
              return next;
            });
            setSensorHistory((prev) => [...incoming, ...prev].slice(0, 200));
          } else if (msg.type === "health_update") {
            const snap: HealthSnapshot = {
              device_id: msgDev,
              seq: Number(msg.seq ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: (msg.received_at as string) || new Date().toISOString(),
              score: Number(msg.score ?? 0),
              state: String(msg.state ?? "HEALTHY"),
              degraded_count: Number(msg.degraded ?? 0),
              faulted_count: Number(msg.faulted ?? 0),
              factor_comm: Number(msg.factors?.comm ?? 100),
              factor_validity: Number(msg.factors?.validity ?? 100),
              factor_latency: Number(msg.factors?.latency ?? 100),
              factor_freshness: Number(msg.factors?.freshness ?? 100),
              factor_runtime: Number(msg.factors?.runtime ?? 100),
              factor_memory: Number(msg.factors?.memory ?? 100),
              components_json: Array.isArray(msg.components) ? msg.components : [],
            };
            setHealthHistory((prev) => [snap, ...prev].slice(0, 60));
            setDevices((prev) =>
              prev.map((d) =>
                d.device_id === msgDev
                  ? { ...d, latest_health_score: snap.score, latest_health_state: snap.state, online: true }
                  : d,
              ),
            );
          } else if (msg.type === "runtime_update") {
            const rm: RuntimeMetric = {
              device_id: msgDev,
              seq: Number(msg.seq ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: (msg.received_at as string) || new Date().toISOString(),
              uptime_ms: Number(msg.uptime_ms ?? 0),
              task_count: Number(msg.task_count ?? 0),
              cpu_pct: Number(msg.cpu_pct ?? 0),
              free_heap: Number(msg.free_heap ?? 0),
              min_heap: Number(msg.min_heap ?? 0),
              usos_ram: Number(msg.usos_ram ?? 0),
              obs_q_depth: Number(msg.obs_q?.depth ?? 0),
              obs_q_peak: Number(msg.obs_q?.peak ?? 0),
              obs_q_drops: Number(msg.obs_q?.drops ?? 0),
              tel_q_depth: Number(msg.tel_q?.depth ?? 0),
              tel_q_hwm: Number(msg.tel_q?.hwm ?? 0),
              tel_p_coal: Number(msg.tel_q?.p_coal ?? 0),
              tel_p_drop: Number(msg.tel_q?.p_drop ?? 0),
              tel_c_drop: Number(msg.tel_q?.c_drop ?? 0),
              tel_stack_hwm: Number(msg.tel_q?.stack_hwm ?? 0),
              tasks_json: Array.isArray(msg.tasks) ? msg.tasks : [],
            };
            setRuntimeHistory((prev) => [rm, ...prev].slice(0, 60));
          } else if (msg.type === "fault_event") {
            const fe: FaultEvent = {
              device_id: msgDev,
              seq: Number(msg.seq ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: (msg.received_at as string) || new Date().toISOString(),
              component: String(msg.comp ?? "unknown"),
              component_id: Number(msg.comp_id ?? 0),
              fault_type: String(msg.fault ?? "UNKNOWN"),
              severity: String(msg.sev ?? "ERROR"),
              status_code: Number(msg.rc ?? 0),
              context_value: Number(msg.ctx ?? 0),
            };
            setFaults((prev) => [fe, ...prev].slice(0, 100));
          } else if (msg.type === "recovery_event") {
            const re: RecoveryEvent = {
              device_id: msgDev,
              seq: Number(msg.seq ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: (msg.received_at as string) || new Date().toISOString(),
              component: String(msg.comp ?? "unknown"),
              component_id: Number(msg.comp_id ?? 0),
              state: String(msg.state ?? "IDLE"),
              tier: String(msg.tier ?? "NONE"),
              fault_type: String(msg.fault ?? "NONE"),
              attempt: Number(msg.attempt ?? 0),
              result: String(msg.result ?? "UNKNOWN"),
              isolated: Boolean(msg.isolated),
            };
            setRecoveries((prev) => [re, ...prev].slice(0, 100));
          } else if (msg.type === "adaptive_event") {
            const ae: AdaptiveEvent = {
              device_id: msgDev,
              seq: Number(msg.seq ?? 0),
              device_ts_ms: Number(msg.ts_ms ?? 0),
              received_at: (msg.received_at as string) || new Date().toISOString(),
              component: String(msg.comp ?? "unknown"),
              component_id: Number(msg.comp_id ?? 0),
              old_ms: Number(msg.old_ms ?? 0),
              new_ms: Number(msg.new_ms ?? 0),
              old_mode: String(msg.old_mode ?? "NORMAL"),
              new_mode: String(msg.new_mode ?? "NORMAL"),
              reason: String(msg.reason ?? "INIT"),
            };
            setAdaptiveEvents((prev) => [ae, ...prev].slice(0, 100));
          }
        } catch {
          /* Ignore malformed WS frames */
        }
      };
    };

    connect();
    return () => {
      disposed = true;
      if (timer !== null) window.clearTimeout(timer);
      if (ws !== null) ws.close();
    };
  }, [selectedDeviceId]);

  const activeDevice = devices.find((d) => d.device_id === selectedDeviceId);

  return (
    <div className="min-h-screen bg-[#090d16] text-slate-100">
      <ConnectionHeader
        devices={devices}
        selectedDeviceId={selectedDeviceId}
        onSelectDevice={(id) => {
          setSelectedDeviceId(id);
          void loadDeviceData(id);
        }}
        backendConnected={backendConnected}
        mqttConnected={mqttConnected}
        wsConnected={wsConnected}
        lastTelemetryAt={lastTelemetryAt}
        nowMs={nowMs}
      />

      <main className="mx-auto max-w-[1600px] space-y-4 p-4">
        <nav className="flex flex-wrap gap-1.5 border-b border-slate-800 pb-2">
          {TABS.map(({ id, label, icon: Icon }) => {
            const active = activeTab === id;
            return (
              <button
                key={id}
                type="button"
                onClick={() => setActiveTab(id)}
                className={`flex items-center gap-1.5 rounded-md px-3 py-1.5 font-mono text-xs transition-colors ${
                  active
                    ? "border border-sky-500/40 bg-sky-500/15 text-sky-300"
                    : "border border-transparent text-slate-400 hover:bg-slate-800/60 hover:text-slate-200"
                }`}
              >
                <Icon className="h-3.5 w-3.5" />
                <span>{label}</span>
              </button>
            );
          })}
        </nav>

        {errorMsg && (
          <div className="rounded border border-rose-500/40 bg-rose-500/10 p-3 font-mono text-xs text-rose-300">
            Backend connection error: {errorMsg}. Verify FastAPI is running on port 8000.
          </div>
        )}

        {loading ? (
          <div className="rounded border border-slate-800 bg-[#0f1623] p-8 text-center font-mono text-xs text-slate-400">
            Loading telemetry state...
          </div>
        ) : (
          <>
            {activeTab === "overview" && (
              <OverviewPanel
                device={activeDevice}
                latestHealth={healthHistory[0]}
                latestRuntime={runtimeHistory[0]}
                latestRecovery={recoveries[0]}
                activeSensorCount={metadata.length || Object.keys(latestSensors).length}
              />
            )}
            {activeTab === "sensors" && (
              <SensorPanel
                metadata={metadata}
                latestBySensor={latestSensors}
                history={sensorHistory}
              />
            )}
            {activeTab === "runtime" && <RuntimePanel runtimeHistory={runtimeHistory} />}
            {activeTab === "faults" && (
              <FaultRecoveryPanel faults={faults} recoveries={recoveries} />
            )}
            {activeTab === "adaptive" && (
              <AdaptivePanel
                metadata={metadata}
                latestBySensor={latestSensors}
                adaptiveEvents={adaptiveEvents}
              />
            )}
          </>
        )}
      </main>
    </div>
  );
}

export default App;
