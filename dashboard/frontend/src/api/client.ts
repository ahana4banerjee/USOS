import type {
  AdaptiveEvent,
  DeviceInfo,
  FaultEvent,
  HealthSnapshot,
  RecoveryEvent,
  RuntimeMetric,
  SensorMetadata,
  SensorReading,
} from "../types/telemetry";

const API_BASE = import.meta.env.VITE_API_BASE_URL ?? "";

async function fetchJson<T>(path: string): Promise<T> {
  const res = await fetch(`${API_BASE}${path}`);
  if (!res.ok) {
    throw new Error(`HTTP ${res.status} on ${path}`);
  }
  return res.json() as Promise<T>;
}

export interface BackendHealth {
  status: string;
  mqtt_connected: boolean;
}

export interface SensorsResponse {
  metadata: SensorMetadata[];
  latest: Record<string, SensorReading>;
  history: SensorReading[];
}

export const api = {
  getBackendHealth: () => fetchJson<BackendHealth>("/api/health"),
  getDevices: () => fetchJson<DeviceInfo[]>("/api/devices"),
  getDeviceHealth: (deviceId: string, limit = 30) =>
    fetchJson<HealthSnapshot[]>(`/api/devices/${encodeURIComponent(deviceId)}/health?limit=${limit}`),
  getDeviceSensors: (deviceId: string, limit = 120) =>
    fetchJson<SensorsResponse>(`/api/devices/${encodeURIComponent(deviceId)}/sensors?limit=${limit}`),
  getDeviceRuntime: (deviceId: string, limit = 40) =>
    fetchJson<RuntimeMetric[]>(`/api/devices/${encodeURIComponent(deviceId)}/runtime?limit=${limit}`),
  getDeviceFaults: (deviceId: string, limit = 50) =>
    fetchJson<FaultEvent[]>(`/api/devices/${encodeURIComponent(deviceId)}/faults?limit=${limit}`),
  getDeviceRecovery: (deviceId: string, limit = 50) =>
    fetchJson<RecoveryEvent[]>(`/api/devices/${encodeURIComponent(deviceId)}/recovery?limit=${limit}`),
  getDeviceAdaptive: (deviceId: string, limit = 50) =>
    fetchJson<AdaptiveEvent[]>(`/api/devices/${encodeURIComponent(deviceId)}/adaptive?limit=${limit}`),
};

export function buildWsUrl(): string {
  const custom = import.meta.env.VITE_WS_URL as string | undefined;
  if (custom) return custom;
  const proto = window.location.protocol === "https:" ? "wss:" : "ws:";
  return `${proto}//${window.location.host}/ws/live`;
}
