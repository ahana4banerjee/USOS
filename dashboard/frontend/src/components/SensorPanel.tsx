import { useMemo, useState } from "react";
import { CartesianGrid, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from "recharts";
import type { SensorMetadata, SensorReading } from "../types/telemetry";
import { sensorUnit, stateBadgeVariant } from "../lib/utils";
import { Badge } from "./ui/badge";
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card";

interface SensorPanelProps {
  metadata: SensorMetadata[];
  latestBySensor: Record<string, SensorReading>;
  history: SensorReading[];
}

export function SensorPanel({ metadata, latestBySensor, history }: SensorPanelProps) {
  const sensorIds = useMemo(() => {
    const ids = metadata.map((m) => m.sensor_id);
    for (const k of Object.keys(latestBySensor)) {
      if (!ids.includes(k)) ids.push(k);
    }
    return ids;
  }, [metadata, latestBySensor]);

  const [selectedSensor, setSelectedSensor] = useState<string>("");
  const activeSensorId = selectedSensor && sensorIds.includes(selectedSensor) ? selectedSensor : sensorIds[0] ?? "";

  const chartData = useMemo(() => {
    return history
      .filter((r) => r.sensor_id === activeSensorId)
      .slice(0, 40)
      .reverse()
      .map((r) => ({
        ts: new Date(r.received_at).toLocaleTimeString(),
        val: Number(r.value.toFixed(2)),
        interval: r.interval_ms,
      }));
  }, [history, activeSensorId]);

  const activeMeta = metadata.find((m) => m.sensor_id === activeSensorId);

  return (
    <div className="space-y-3">
      <div className="grid grid-cols-1 gap-3 md:grid-cols-2 xl:grid-cols-4">
        {sensorIds.length === 0 ? (
          <Card className="col-span-full">
            <CardContent className="py-6 text-center font-mono text-xs text-slate-400">
              No sensors registered yet. Waiting for device registration telemetry...
            </CardContent>
          </Card>
        ) : (
          sensorIds.map((sid) => {
            const meta = metadata.find((m) => m.sensor_id === sid);
            const r = latestBySensor[sid];
            const unit = sensorUnit(meta?.sensor_type);
            const totalReads = (r?.success_reads ?? 0) + (r?.error_reads ?? 0);
            const commPct = totalReads > 0 ? Math.round(((r?.success_reads ?? 0) / totalReads) * 100) : 100;
            const isSelected = sid === activeSensorId;

            return (
              <Card
                key={sid}
                onClick={() => setSelectedSensor(sid)}
                className={`cursor-pointer transition-colors ${
                  isSelected ? "border-sky-500/60 bg-slate-900/90" : "hover:border-slate-700"
                }`}
              >
                <CardHeader className="pb-1">
                  <div className="flex items-center justify-between">
                    <CardTitle className="text-slate-200">{sid}</CardTitle>
                    <Badge variant={stateBadgeVariant(r?.health_state)}>{r?.health_state ?? "PENDING"}</Badge>
                  </div>
                  <p className="font-mono text-[11px] text-slate-400">
                    {meta?.sensor_type ?? "SENSOR"} • {meta?.bus ?? "BUS"} ({meta?.adaptive_allowed === false ? "FIXED" : "ADAPTIVE"})
                  </p>
                </CardHeader>
                <CardContent className="space-y-2">
                  <div className="flex items-baseline justify-between">
                    <span className="font-mono text-2xl font-bold text-slate-100">
                      {r ? `${r.value.toFixed(2)} ${unit}` : "—"}
                    </span>
                    <span className="font-mono text-xs text-slate-400">
                      Score: <strong className="text-slate-200">{r?.health_score ?? "—"}</strong>
                    </span>
                  </div>
                  <div className="grid grid-cols-2 gap-x-2 gap-y-1 border-t border-slate-800 pt-2 font-mono text-[11px] text-slate-400">
                    <span>Comm Quality: <strong className="text-slate-200">{commPct}%</strong></span>
                    <span>Interval: <strong className="text-sky-300">{r?.interval_ms ?? "—"} ms</strong></span>
                    <span>Latency: <strong className="text-slate-200">{r?.latency_us ?? 0} us</strong></span>
                    <span>Errors: <strong className={r && r.error_reads > 0 ? "text-rose-400" : "text-slate-200"}>{r?.error_reads ?? 0}</strong></span>
                  </div>
                </CardContent>
              </Card>
            );
          })
        )}
      </div>

      {activeSensorId && (
        <Card>
          <CardHeader className="flex flex-row items-center justify-between">
            <CardTitle>
              Historical Readings — {activeSensorId} ({sensorUnit(activeMeta?.sensor_type) || "raw"})
            </CardTitle>
            <span className="font-mono text-[11px] text-slate-400">{chartData.length} samples</span>
          </CardHeader>
          <CardContent className="h-56">
            {chartData.length === 0 ? (
              <div className="flex h-full items-center justify-center font-mono text-xs text-slate-500">
                No historical samples for {activeSensorId}
              </div>
            ) : (
              <ResponsiveContainer width="100%" height="100%">
                <LineChart data={chartData}>
                  <CartesianGrid stroke="#1e293b" strokeDasharray="3 3" />
                  <XAxis dataKey="ts" stroke="#64748b" tick={{ fontSize: 10 }} />
                  <YAxis stroke="#64748b" tick={{ fontSize: 10 }} />
                  <Tooltip
                    contentStyle={{ backgroundColor: "#0f172a", borderColor: "#334155", fontSize: "12px" }}
                  />
                  <Line
                    type="monotone"
                    dataKey="val"
                    name={activeSensorId}
                    stroke="#38bdf8"
                    strokeWidth={2}
                    dot={false}
                    isAnimationActive={false}
                  />
                </LineChart>
              </ResponsiveContainer>
            )}
          </CardContent>
        </Card>
      )}
    </div>
  );
}
