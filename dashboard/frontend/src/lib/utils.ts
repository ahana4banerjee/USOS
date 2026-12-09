import { clsx, type ClassValue } from "clsx";
import { twMerge } from "tailwind-merge";

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs));
}

export function sensorUnit(sensorType?: string): string {
  switch (sensorType) {
    case "DHT22":
      return "°C";
    case "BMP280":
      return "hPa";
    case "HCSR04":
      return "cm";
    case "LDR":
      return "ADC";
    default:
      return "";
  }
}

export function stateBadgeVariant(state?: string): "healthy" | "degraded" | "fault" | "recovery" | "isolated" | "neutral" {
  switch (state?.toUpperCase()) {
    case "HEALTHY":
    case "PASSED":
    case "VERIFY_PASSED":
    case "SUCCESS":
      return "healthy";
    case "DEGRADED":
      return "degraded";
    case "FAULT":
    case "ERROR":
    case "CRITICAL":
    case "FAILED":
    case "VERIFY_FAILED":
      return "fault";
    case "RECOVERY":
    case "EXECUTING":
    case "VERIFYING":
    case "COOLDOWN":
      return "recovery";
    case "ISOLATED":
      return "isolated";
    default:
      return "neutral";
  }
}

export function taskStateLabel(state: number): string {
  switch (state) {
    case 0:
      return "RUN";
    case 1:
      return "READY";
    case 2:
      return "BLOCK";
    case 3:
      return "SUSP";
    case 4:
      return "DEL";
    default:
      return `S${state}`;
  }
}

export function formatUptime(ms?: number): string {
  if (ms === undefined || ms === null || Number.isNaN(ms)) return "—";
  const sec = Math.floor(ms / 1000);
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = sec % 60;
  if (h > 0) return `${h}h ${m}m ${s}s`;
  if (m > 0) return `${m}m ${s}s`;
  return `${s}s`;
}

export function formatBytes(bytes?: number): string {
  if (bytes === undefined || bytes === null || Number.isNaN(bytes)) return "—";
  if (bytes >= 1024 * 1024) return `${(bytes / (1024 * 1024)).toFixed(2)} MB`;
  if (bytes >= 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${bytes} B`;
}

export function isTelemetryStale(lastSeenIso: string | null | undefined, nowMs: number): boolean {
  if (!lastSeenIso) return true;
  const t = Date.parse(lastSeenIso);
  if (Number.isNaN(t)) return true;
  return nowMs - t > 10000;
}
