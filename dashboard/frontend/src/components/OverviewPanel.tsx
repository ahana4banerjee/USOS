import { Activity, AlertOctagon, Cpu, HardDrive, HeartPulse, ShieldCheck } from "lucide-react";
import type { DeviceInfo, HealthSnapshot, RecoveryEvent, RuntimeMetric } from "../types/telemetry";
import { formatBytes, formatUptime, stateBadgeVariant } from "../lib/utils";
import { Badge } from "./ui/badge";
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card";

interface OverviewPanelProps {
  device?: DeviceInfo;
  latestHealth?: HealthSnapshot;
  latestRuntime?: RuntimeMetric;
  latestRecovery?: RecoveryEvent;
  activeSensorCount: number;
}

const FACTORS: Array<{ key: keyof Pick<HealthSnapshot, "factor_comm" | "factor_validity" | "factor_latency" | "factor_freshness" | "factor_runtime" | "factor_memory">; label: string }> = [
  { key: "factor_comm", label: "Communication" },
  { key: "factor_validity", label: "Value Validity" },
  { key: "factor_latency", label: "Latency" },
  { key: "factor_freshness", label: "Freshness" },
  { key: "factor_runtime", label: "Runtime" },
  { key: "factor_memory", label: "Memory" },
];

export function OverviewPanel({
  device,
  latestHealth,
  latestRuntime,
  latestRecovery,
  activeSensorCount,
}: OverviewPanelProps) {
  const score = latestHealth?.score ?? device?.latest_health_score ?? 0;
  const state = latestHealth?.state ?? device?.latest_health_state ?? "UNKNOWN";

  return (
    <div className="space-y-3">
      <div className="grid grid-cols-2 gap-3 md:grid-cols-3 lg:grid-cols-6">
        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>System Health</span>
              <HeartPulse className="h-3.5 w-3.5 text-emerald-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="flex items-baseline gap-2">
              <span className="font-mono text-2xl font-bold text-slate-100">{score}</span>
              <span className="font-mono text-xs text-slate-400">/100</span>
            </div>
            <Badge className="mt-1.5" variant={stateBadgeVariant(state)}>
              {state}
            </Badge>
          </CardContent>
        </Card>

        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>Active Sensors</span>
              <Activity className="h-3.5 w-3.5 text-sky-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="font-mono text-2xl font-bold text-slate-100">{activeSensorCount}</div>
            <p className="mt-1 font-mono text-[11px] text-slate-400">
              {latestHealth ? `${latestHealth.degraded_count} deg / ${latestHealth.faulted_count} flt` : "Registered"}
            </p>
          </CardContent>
        </Card>

        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>Active Faults</span>
              <AlertOctagon className="h-3.5 w-3.5 text-rose-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="font-mono text-2xl font-bold text-slate-100">
              {device?.active_faults_count ?? 0}
            </div>
            <p className="mt-1 font-mono text-[11px] text-slate-400">Total recorded</p>
          </CardContent>
        </Card>

        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>Recovery Status</span>
              <ShieldCheck className="h-3.5 w-3.5 text-sky-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <Badge variant={stateBadgeVariant(latestRecovery?.state ?? "IDLE")}>
              {latestRecovery?.state ?? "IDLE"}
            </Badge>
            <p className="mt-1.5 truncate font-mono text-[11px] text-slate-400">
              {latestRecovery ? `${latestRecovery.component}: ${latestRecovery.tier}` : "No active recovery"}
            </p>
          </CardContent>
        </Card>

        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>CPU Utilization</span>
              <Cpu className="h-3.5 w-3.5 text-amber-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="font-mono text-2xl font-bold text-slate-100">
              {latestRuntime ? `${latestRuntime.cpu_pct.toFixed(1)}%` : "—"}
            </div>
            <p className="mt-1 font-mono text-[11px] text-slate-400">
              {latestRuntime ? `${latestRuntime.task_count} FreeRTOS tasks` : "No runtime sample"}
            </p>
          </CardContent>
        </Card>

        <Card>
          <CardHeader className="pb-1">
            <CardTitle className="flex items-center justify-between">
              <span>Free Heap</span>
              <HardDrive className="h-3.5 w-3.5 text-emerald-400" />
            </CardTitle>
          </CardHeader>
          <CardContent>
            <div className="font-mono text-2xl font-bold text-slate-100">
              {latestRuntime ? formatBytes(latestRuntime.free_heap) : "—"}
            </div>
            <p className="mt-1 font-mono text-[11px] text-slate-400">
              Uptime {formatUptime(latestRuntime?.uptime_ms ?? device?.uptime_ms)}
            </p>
          </CardContent>
        </Card>
      </div>

      <Card>
        <CardHeader className="pb-2">
          <CardTitle>Health Factor Breakdown (0–100)</CardTitle>
        </CardHeader>
        <CardContent>
          <div className="grid grid-cols-2 gap-3 sm:grid-cols-3 lg:grid-cols-6">
            {FACTORS.map(({ key, label }) => {
              const val = latestHealth ? latestHealth[key] : 0;
              const barColor =
                val >= 80 ? "bg-emerald-500" : val >= 50 ? "bg-amber-500" : "bg-rose-500";
              return (
                <div key={key} className="rounded border border-slate-800 bg-slate-900/50 p-2.5">
                  <div className="flex items-center justify-between text-[11px]">
                    <span className="text-slate-400">{label}</span>
                    <span className="font-mono font-semibold text-slate-200">{val}</span>
                  </div>
                  <div className="mt-1.5 h-1.5 w-full overflow-hidden rounded bg-slate-800">
                    <div className={`h-full ${barColor}`} style={{ width: `${Math.min(100, Math.max(0, val))}%` }} />
                  </div>
                </div>
              );
            })}
          </div>
        </CardContent>
      </Card>
    </div>
  );
}
