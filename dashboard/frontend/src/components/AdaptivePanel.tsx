import { useMemo } from "react";
import { CartesianGrid, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from "recharts";
import type { AdaptiveEvent, SensorMetadata, SensorReading } from "../types/telemetry";
import { Badge } from "./ui/badge";
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card";
import { Table, TableBody, TableCell, TableHead, TableHeader, TableRow } from "./ui/table";

interface AdaptivePanelProps {
  metadata: SensorMetadata[];
  latestBySensor: Record<string, SensorReading>;
  adaptiveEvents: AdaptiveEvent[];
}

export function AdaptivePanel({ metadata, latestBySensor, adaptiveEvents }: AdaptivePanelProps) {
  const chartData = useMemo(() => {
    return adaptiveEvents
      .slice(0, 30)
      .reverse()
      .map((a) => ({
        ts: new Date(a.received_at).toLocaleTimeString(),
        oldMs: a.old_ms,
        newMs: a.new_ms,
        label: `${a.component} (${a.reason})`,
      }));
  }, [adaptiveEvents]);

  return (
    <div className="space-y-3">
      <div className="grid grid-cols-1 gap-3 md:grid-cols-2 xl:grid-cols-4">
        {metadata.map((m) => {
          const r = latestBySensor[m.sensor_id];
          const latestAdapt = adaptiveEvents.find((a) => a.component === m.sensor_id);
          return (
            <Card key={m.sensor_id}>
              <CardHeader className="pb-1">
                <div className="flex items-center justify-between">
                  <CardTitle className="text-slate-200">{m.sensor_id}</CardTitle>
                  <Badge variant={m.adaptive_allowed ? "healthy" : "neutral"}>
                    {m.adaptive_allowed ? (latestAdapt?.new_mode ?? "ADAPTIVE") : "FIXED"}
                  </Badge>
                </div>
              </CardHeader>
              <CardContent className="font-mono text-xs space-y-1">
                <div className="text-lg font-bold text-sky-300">
                  {r?.interval_ms ?? (m.adaptive_allowed ? m.min_ms : m.req_ms)} ms
                </div>
                <div className="text-[11px] text-slate-400">
                  Bounds: {m.adaptive_allowed ? `${m.min_ms}–${m.max_ms} ms` : `Fixed ${m.req_ms} ms`}
                </div>
                {latestAdapt && (
                  <div className="text-[11px] text-slate-300">
                    Prev: {latestAdapt.old_ms} ms ({latestAdapt.reason})
                  </div>
                )}
              </CardContent>
            </Card>
          );
        })}
      </div>

      <div className="grid grid-cols-1 gap-3 lg:grid-cols-2">
        <Card>
          <CardHeader><CardTitle>Sampling Interval Transitions (ms)</CardTitle></CardHeader>
          <CardContent className="h-56">
            {chartData.length === 0 ? (
              <div className="flex h-full items-center justify-center font-mono text-xs text-slate-500">
                No adaptive interval changes recorded yet
              </div>
            ) : (
              <ResponsiveContainer width="100%" height="100%">
                <LineChart data={chartData}>
                  <CartesianGrid stroke="#1e293b" strokeDasharray="3 3" />
                  <XAxis dataKey="ts" stroke="#64748b" tick={{ fontSize: 10 }} />
                  <YAxis stroke="#64748b" tick={{ fontSize: 10 }} />
                  <Tooltip contentStyle={{ backgroundColor: "#0f172a", borderColor: "#334155", fontSize: "12px" }} />
                  <Line type="stepAfter" dataKey="newMs" name="New Interval (ms)" stroke="#38bdf8" strokeWidth={2} isAnimationActive={false} />
                  <Line type="stepAfter" dataKey="oldMs" name="Prev Interval (ms)" stroke="#64748b" strokeDasharray="4 4" isAnimationActive={false} />
                </LineChart>
              </ResponsiveContainer>
            )}
          </CardContent>
        </Card>

        <Card>
          <CardHeader><CardTitle>Adaptation Trace History</CardTitle></CardHeader>
          <CardContent>
            <Table>
              <TableHeader>
                <TableRow>
                  <TableHead>Time</TableHead>
                  <TableHead>Sensor</TableHead>
                  <TableHead>Interval</TableHead>
                  <TableHead>Mode</TableHead>
                  <TableHead>Reason</TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {adaptiveEvents.length === 0 ? (
                  <TableRow>
                    <TableCell colSpan={5} className="text-center text-slate-500">
                      No adaptation events yet
                    </TableCell>
                  </TableRow>
                ) : (
                  adaptiveEvents.slice(0, 20).map((a, i) => (
                    <TableRow key={`${a.seq}-${a.component}-${i}`}>
                      <TableCell className="text-slate-400">{new Date(a.received_at).toLocaleTimeString()}</TableCell>
                      <TableCell className="text-sky-300">{a.component}</TableCell>
                      <TableCell>{a.old_ms} → {a.new_ms} ms</TableCell>
                      <TableCell>{a.new_mode}</TableCell>
                      <TableCell className="text-slate-300">{a.reason}</TableCell>
                    </TableRow>
                  ))
                )}
              </TableBody>
            </Table>
          </CardContent>
        </Card>
      </div>
    </div>
  );
}
