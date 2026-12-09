export type HealthState = "HEALTHY" | "DEGRADED" | "FAULT" | "RECOVERY" | "ISOLATED" | string;

export interface DeviceInfo {
  device_id: string;
  board: string;
  fw_version: string;
  online: boolean;
  uptime_ms: number;
  latest_health_score: number;
  latest_health_state: HealthState;
  active_faults_count: number;
  last_seen_at: string | null;
}

export interface SensorMetadata {
  sensor_idx: number;
  sensor_id: string;
  sensor_type: string;
  bus: string;
  pin_or_addr: number;
  min_ms: number;
  max_ms: number;
  req_ms: number;
  adaptive_allowed: boolean;
  cache_enabled: boolean;
}

export interface SensorReading {
  id?: number;
  device_id?: string;
  sensor_id: string;
  sensor_idx: number;
  seq?: number;
  device_ts_ms: number;
  received_at: string;
  value: number;
  status_code: number;
  comm_ok: boolean;
  latency_us: number;
  interval_ms: number;
  health_score: number;
  health_state: HealthState;
  success_reads: number;
  error_reads: number;
  timeout_count: number;
  cache_hits: number;
  cache_misses: number;
}

export interface HealthSnapshot {
  id?: number;
  device_id: string;
  seq: number;
  device_ts_ms: number;
  received_at: string;
  score: number;
  state: HealthState;
  degraded_count: number;
  faulted_count: number;
  factor_comm: number;
  factor_validity: number;
  factor_latency: number;
  factor_freshness: number;
  factor_runtime: number;
  factor_memory: number;
  components_json: Array<{
    id: string;
    idx: number;
    score: number;
    state: HealthState;
    faults: number;
  }>;
}

export interface TaskSnapshot {
  name: string;
  state: number;
  cpu_pct: number;
  hwm: number;
}

export interface RuntimeMetric {
  id?: number;
  device_id: string;
  seq: number;
  device_ts_ms: number;
  received_at: string;
  uptime_ms: number;
  task_count: number;
  cpu_pct: number;
  free_heap: number;
  min_heap: number;
  usos_ram: number;
  obs_q_depth: number;
  obs_q_peak: number;
  obs_q_drops: number;
  tel_q_depth: number;
  tel_q_hwm: number;
  tel_p_coal: number;
  tel_p_drop: number;
  tel_c_drop: number;
  tel_stack_hwm: number;
  tasks_json: TaskSnapshot[];
}

export interface FaultEvent {
  id?: number;
  device_id: string;
  seq: number;
  device_ts_ms: number;
  received_at: string;
  component: string;
  component_id: number;
  fault_type: string;
  severity: string;
  status_code: number;
  context_value: number;
}

export interface RecoveryEvent {
  id?: number;
  device_id: string;
  seq: number;
  device_ts_ms: number;
  received_at: string;
  component: string;
  component_id: number;
  state: string;
  tier: string;
  fault_type: string;
  attempt: number;
  result: string;
  isolated: boolean;
}

export interface AdaptiveEvent {
  id?: number;
  device_id: string;
  seq: number;
  device_ts_ms: number;
  received_at: string;
  component: string;
  component_id: number;
  old_ms: number;
  new_ms: number;
  old_mode: string;
  new_mode: string;
  reason: string;
}
