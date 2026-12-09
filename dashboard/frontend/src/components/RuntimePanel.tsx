import { useMemo } from "react";
import { CartesianGrid, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from "recharts";
import type { RuntimeMetric } from "../types/telemetry";
import { formatBytes, taskStateLabel } from "../lib/utils";
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card";
import { Table, TableBody, TableCell, TableHead, TableHeader, TableRow } from "./ui/table";

interface RuntimePanelProps {
  runtimeHistory: RuntimeMetric[];
}

export function RuntimePanel({ runtimeHistory }: RuntimePanelProps) {
  const latest = runtimeHistory[0];

  const chartData = useMemo(() => {
    return runtimeHistory
      .slice(0, 30)
      .reverse()
      .map((r) => ({
        ts: new Date(r.received_at).toLocaleTimeString(),
        cpu: Number(r.cpu_pct.toFixed(1)),
        heapKb: Math.round(r.free_heap / 1024),
      }));
  }, [runtimeHistory]);

  return (
    <div className="space-y-3">
      <div className="grid grid-cols-2 gap-3 md:grid-cols-4">
        <Card>
          <CardHeader className="pb-1"><CardTitle>Free / Min Heap</CardTitle></CardHeader>
          <CardContent className="font-mono text-sm">
            <div className="text-lg font-bold text-slate-100">{formatBytes(latest?.free_heap)}</div>
            <div className="text-[11px] text-slate-400">Min: {formatBytes(latest?.min_heap)}</div>
          </CardContent>
        </Card>
        <Card>
          <CardHeader className="pb-1"><CardTitle>USOS Static RAM</CardTitle></CardHeader>
          <CardContent className="font-mono text-sm">
            <div className="text-lg font-bold text-slate-100">{formatBytes(latest?.usos_ram)}</div>
            <div className="text-[11px] text-slate-400">Tasks: {latest?.task_count ?? 0}</div>
          </CardContent>
        </Card>
        <Card>
          <CardHeader className="pb-1"><CardTitle>Observation Queue</CardTitle></CardHeader>
          <CardContent className="font-mono text-sm">
            <div className="text-lg font-bold text-slate-100">
              {latest ? `${latest.obs_q_depth} / peak ${latest.obs_q_peak}` : "—"}
            </div>
            <div className="text-[11px] text-slate-400">Drops: {latest?.obs_q_drops ?? 0}</div>
          </CardContent>
        </Card>
        <Card>
          <CardHeader className="pb-1"><CardTitle>Telemetry Queue</CardTitle></CardHeader>
          <CardContent className="font-mono text-sm">
            <div className="text-lg font-bold text-slate-100">
              {latest ? `${latest.tel_q_depth} / hwm ${latest.tel_q_hwm}` : "—"}
            </div>
            <div className="text-[11px] text-slate-400">
              Coal: {latest?.tel_p_coal ?? 0} • Drops: {(latest?.tel_p_drop ?? 0) + (latest?.tel_c_drop ?? 0)}
            </div>
          </CardContent>
        </Card>
      </div>

      <div className="grid grid-cols-1 gap-3 lg:grid-cols-2">
        <Card>
          <CardHeader><CardTitle>CPU % & Free Heap (KB) History</CardTitle></CardHeader>
          <CardContent className="h-56">
            {chartData.length === 0 ? (
              <div className="flex h-full items-center justify-center font-mono text-xs text-slate-500">
                No runtime snapshots received yet
              </div>
            ) : (
              <ResponsiveContainer width="100%" height="100%">
                <LineChart data={chartData}>
                  <CartesianGrid stroke="#1e293b" strokeDasharray="3 3" />
                  <XAxis dataKey="ts" stroke="#64748b" tick={{ fontSize: 10 }} />
                  <YAxis yAxisId="left" stroke="#f59e0b" tick={{ fontSize: 10 }} />
                  <YAxis yAxisId="right" orientation="right" stroke="#10b981" tick={{ fontSize: 10 }} />
                  <Tooltip contentStyle={{ backgroundColor: "#0f172a", borderColor: "#334155", fontSize: "12px" }} />
                  <Line yAxisId="left" type="monotone" dataKey="cpu" name="CPU %" stroke="#f59e0b" dot={false} isAnimationActive={false} />
                  <Line yAxisId="right" type="monotone" dataKey="heapKb" name="Heap KB" stroke="#10b981" dot={false} isAnimationActive={false} />
                </LineChart>
              </ResponsiveContainer>
            )}
          </CardContent>
        </Card>

        <Card>
          <CardHeader><CardTitle>FreeRTOS Task Table</CardTitle></CardHeader>
          <CardContent>
            <Table>
              <TableHeader>
                <TableRow>
                  <TableHead>Task</TableHead>
                  <TableHead>State</TableHead>
                  <TableHead>CPU %</TableHead>
                  <TableHead>Stack HWM</TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {!latest || latest.tasks_json.length === 0 ? (
                  <TableRow>
                    <TableCell colSpan={4} className="text-center text-slate-500">
                      No task snapshots available
                    </TableCell>
                  </TableRow>
                ) : (
                  latest.tasks_json.map((t, idx) => (
                    <TableRow key={`${t.name}-${idx}`}>
                      <TableCell className="text-sky-300">{t.name}</TableCell>
                      <TableCell>{taskStateLabel(t.state)}</TableCell>
                      <TableCell>{t.cpu_pct < 0 ? "N/A" : `${t.cpu_pct.toFixed(1)}%`}</TableCell>
                      <TableCell>{t.hwm} B</TableCell>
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
