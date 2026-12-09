import type { FaultEvent, RecoveryEvent } from "../types/telemetry";
import { stateBadgeVariant } from "../lib/utils";
import { Badge } from "./ui/badge";
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card";
import { Table, TableBody, TableCell, TableHead, TableHeader, TableRow } from "./ui/table";

interface FaultRecoveryPanelProps {
  faults: FaultEvent[];
  recoveries: RecoveryEvent[];
}

export function FaultRecoveryPanel({ faults, recoveries }: FaultRecoveryPanelProps) {
  return (
    <div className="grid grid-cols-1 gap-3 lg:grid-cols-2">
      <Card>
        <CardHeader className="flex flex-row items-center justify-between">
          <CardTitle>Fault Timeline</CardTitle>
          <span className="font-mono text-[11px] text-slate-400">{faults.length} events</span>
        </CardHeader>
        <CardContent>
          <Table>
            <TableHeader>
              <TableRow>
                <TableHead>Time</TableHead>
                <TableHead>Component</TableHead>
                <TableHead>Fault</TableHead>
                <TableHead>Severity</TableHead>
                <TableHead>RC / Ctx</TableHead>
              </TableRow>
            </TableHeader>
            <TableBody>
              {faults.length === 0 ? (
                <TableRow>
                  <TableCell colSpan={5} className="text-center text-slate-500">
                    No faults recorded
                  </TableCell>
                </TableRow>
              ) : (
                faults.slice(0, 25).map((f, i) => (
                  <TableRow key={`${f.seq}-${f.component}-${i}`}>
                    <TableCell className="text-slate-400">{new Date(f.received_at).toLocaleTimeString()}</TableCell>
                    <TableCell className="text-sky-300">{f.component}</TableCell>
                    <TableCell>{f.fault_type}</TableCell>
                    <TableCell>
                      <Badge variant={stateBadgeVariant(f.severity)}>{f.severity}</Badge>
                    </TableCell>
                    <TableCell className="text-slate-400">{f.status_code} / {f.context_value}</TableCell>
                  </TableRow>
                ))
              )}
            </TableBody>
          </Table>
        </CardContent>
      </Card>

      <Card>
        <CardHeader className="flex flex-row items-center justify-between">
          <CardTitle>Recovery & Isolation Log</CardTitle>
          <span className="font-mono text-[11px] text-slate-400">{recoveries.length} actions</span>
        </CardHeader>
        <CardContent>
          <Table>
            <TableHeader>
              <TableRow>
                <TableHead>Time</TableHead>
                <TableHead>Component</TableHead>
                <TableHead>Tier / Attempt</TableHead>
                <TableHead>State</TableHead>
                <TableHead>Result</TableHead>
              </TableRow>
            </TableHeader>
            <TableBody>
              {recoveries.length === 0 ? (
                <TableRow>
                  <TableCell colSpan={5} className="text-center text-slate-500">
                    No recovery events recorded
                  </TableCell>
                </TableRow>
              ) : (
                recoveries.slice(0, 25).map((r, i) => (
                  <TableRow key={`${r.seq}-${r.component}-${i}`}>
                    <TableCell className="text-slate-400">{new Date(r.received_at).toLocaleTimeString()}</TableCell>
                    <TableCell className="text-sky-300">{r.component}</TableCell>
                    <TableCell>{r.tier} #{r.attempt}</TableCell>
                    <TableCell>
                      <Badge variant={stateBadgeVariant(r.isolated ? "ISOLATED" : r.state)}>
                        {r.isolated ? "ISOLATED" : r.state}
                      </Badge>
                    </TableCell>
                    <TableCell>
                      <Badge variant={stateBadgeVariant(r.result)}>{r.result}</Badge>
                    </TableCell>
                  </TableRow>
                ))
              )}
            </TableBody>
          </Table>
        </CardContent>
      </Card>
    </div>
  );
}
