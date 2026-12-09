import { Activity, AlertTriangle, Cpu, Radio, Server, Wifi, WifiOff } from "lucide-react";
import type { DeviceInfo } from "../types/telemetry";
import { cn, formatUptime, isTelemetryStale, stateBadgeVariant } from "../lib/utils";
import { Badge } from "./ui/badge";

interface ConnectionHeaderProps {
  devices: DeviceInfo[];
  selectedDeviceId: string;
  onSelectDevice: (id: string) => void;
  backendConnected: boolean;
  mqttConnected: boolean;
  wsConnected: boolean;
  lastTelemetryAt: string | null;
  nowMs: number;
}

function StatusPill({
  label,
  ok,
  icon: Icon,
}: {
  label: string;
  ok: boolean;
  icon: typeof Activity;
}) {
  return (
    <div
      className={cn(
        "flex items-center gap-1.5 rounded border px-2.5 py-1 font-mono text-[11px]",
        ok
          ? "border-emerald-500/30 bg-emerald-500/10 text-emerald-300"
          : "border-rose-500/40 bg-rose-500/10 text-rose-300",
      )}
    >
      <Icon className="h-3.5 w-3.5" />
      <span>{label}:</span>
      <span className="font-semibold">{ok ? "ONLINE" : "OFFLINE"}</span>
    </div>
  );
}

export function ConnectionHeader({
  devices,
  selectedDeviceId,
  onSelectDevice,
  backendConnected,
  mqttConnected,
  wsConnected,
  lastTelemetryAt,
  nowMs,
}: ConnectionHeaderProps) {
  const activeDevice = devices.find((d) => d.device_id === selectedDeviceId);
  const espOnline = Boolean(activeDevice?.online);
  const stale = isTelemetryStale(lastTelemetryAt, nowMs);

  return (
    <header className="border-b border-slate-800 bg-[#0c1220] px-4 py-3">
      <div className="mx-auto flex max-w-[1600px] flex-wrap items-center justify-between gap-3">
        <div className="flex items-center gap-3">
          <div className="flex h-9 w-9 items-center justify-center rounded-md border border-sky-500/30 bg-sky-500/10 text-sky-400">
            <Cpu className="h-5 w-5" />
          </div>
          <div>
            <div className="flex items-center gap-2">
              <h1 className="text-sm font-bold tracking-wide text-slate-100">
                USOS RELIABILITY & TELEMETRY NOC
              </h1>
              {activeDevice && (
                <Badge variant={stateBadgeVariant(activeDevice.latest_health_state)}>
                  {activeDevice.latest_health_state}
                </Badge>
              )}
            </div>
            <p className="font-mono text-[11px] text-slate-400">
              {activeDevice
                ? `${activeDevice.board} • fw v${activeDevice.fw_version} • uptime ${formatUptime(activeDevice.uptime_ms)}`
                : "No device registered"}
            </p>
          </div>
        </div>

        <div className="flex flex-wrap items-center gap-2">
          {devices.length > 0 && (
            <select
              aria-label="Select device"
              value={selectedDeviceId}
              onChange={(e) => onSelectDevice(e.target.value)}
              className="rounded border border-slate-700 bg-slate-900 px-2.5 py-1 font-mono text-xs text-slate-200 focus:border-sky-500 focus:outline-none"
            >
              {devices.map((d) => (
                <option key={d.device_id} value={d.device_id}>
                  {d.device_id}
                </option>
              ))}
            </select>
          )}

          <StatusPill label="ESP32" ok={espOnline} icon={espOnline ? Wifi : WifiOff} />
          <StatusPill label="MQTT" ok={mqttConnected} icon={Radio} />
          <StatusPill label="BACKEND" ok={backendConnected} icon={Server} />
          <StatusPill label="WS" ok={wsConnected} icon={Activity} />
        </div>
      </div>

      <div className="mx-auto mt-2 flex max-w-[1600px] flex-wrap items-center justify-between gap-2 text-[11px] font-mono">
        <div className="text-slate-400">
          Last telemetry:{" "}
          <span className="text-slate-200">
            {lastTelemetryAt ? new Date(lastTelemetryAt).toLocaleTimeString() : "Never"}
          </span>
        </div>
        {lastTelemetryAt && stale && (
          <div className="flex items-center gap-1.5 rounded border border-amber-500/40 bg-amber-500/10 px-2 py-0.5 text-amber-300">
            <AlertTriangle className="h-3.5 w-3.5" />
            <span>STALE TELEMETRY (&gt;10s since last packet — local ESP32 continues autonomously)</span>
          </div>
        )}
      </div>
    </header>
  );
}
