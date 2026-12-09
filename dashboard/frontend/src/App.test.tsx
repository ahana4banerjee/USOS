import { fireEvent, render, screen, waitFor } from "@testing-library/react";
import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import App from "./App";

class MockWebSocket {
  static instances: MockWebSocket[] = [];
  onopen: (() => void) | null = null;
  onclose: (() => void) | null = null;
  onerror: (() => void) | null = null;
  onmessage: ((ev: { data: string }) => void) | null = null;
  constructor(public url: string) {
    MockWebSocket.instances.push(this);
    setTimeout(() => this.onopen?.(), 0);
  }
  close() {}
}

function mockFetchRoutes(overrides?: Record<string, unknown>) {
  return vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    const json = (data: unknown) =>
      ({ ok: true, status: 200, json: async () => data }) as Response;

    if (url.includes("/api/health")) {
      return json(overrides?.health ?? { status: "ok", mqtt_connected: true });
    }
    if (url.includes("/api/devices/esp32-01/health")) {
      return json([
        {
          device_id: "esp32-01",
          seq: 1,
          device_ts_ms: 1000,
          received_at: new Date().toISOString(),
          score: 92,
          state: "HEALTHY",
          degraded_count: 0,
          faulted_count: 0,
          factor_comm: 100,
          factor_validity: 95,
          factor_latency: 90,
          factor_freshness: 100,
          factor_runtime: 90,
          factor_memory: 90,
          components_json: [],
        },
      ]);
    }
    if (url.includes("/api/devices/esp32-01/sensors")) {
      return json({
        metadata: [
          {
            sensor_idx: 0,
            sensor_id: "dht_main",
            sensor_type: "DHT22",
            bus: "GPIO",
            pin_or_addr: 4,
            min_ms: 2000,
            max_ms: 10000,
            req_ms: 0,
            adaptive_allowed: true,
            cache_enabled: false,
          },
        ],
        latest: {
          dht_main: {
            sensor_id: "dht_main",
            sensor_idx: 0,
            device_ts_ms: 1000,
            received_at: new Date().toISOString(),
            value: 25.4,
            status_code: 0,
            comm_ok: true,
            latency_us: 3200,
            interval_ms: 2500,
            health_score: 100,
            health_state: "HEALTHY",
            success_reads: 5,
            error_reads: 0,
            timeout_count: 0,
            cache_hits: 0,
            cache_misses: 5,
          },
        },
        history: [],
      });
    }
    if (url.includes("/api/devices/esp32-01/runtime")) {
      return json([
        {
          device_id: "esp32-01",
          seq: 2,
          device_ts_ms: 1000,
          received_at: new Date().toISOString(),
          uptime_ms: 12000,
          task_count: 6,
          cpu_pct: 1.4,
          free_heap: 258048,
          min_heap: 250000,
          usos_ram: 12400,
          obs_q_depth: 0,
          obs_q_peak: 2,
          obs_q_drops: 0,
          tel_q_depth: 1,
          tel_q_hwm: 3,
          tel_p_coal: 0,
          tel_p_drop: 0,
          tel_c_drop: 0,
          tel_stack_hwm: 1800,
          tasks_json: [{ name: "usos_task", state: 2, cpu_pct: 0.4, hwm: 1668 }],
        },
      ]);
    }
    if (url.includes("/api/devices/esp32-01/faults")) {
      return json([
        {
          device_id: "esp32-01",
          seq: 3,
          device_ts_ms: 1200,
          received_at: new Date().toISOString(),
          component: "bmp_env",
          component_id: 1,
          fault_type: "COMM_FAILURE",
          severity: "ERROR",
          status_code: -1,
          context_value: 3,
        },
      ]);
    }
    if (url.includes("/api/devices/esp32-01/recovery")) {
      return json([
        {
          device_id: "esp32-01",
          seq: 4,
          device_ts_ms: 1300,
          received_at: new Date().toISOString(),
          component: "bmp_env",
          component_id: 1,
          state: "ISOLATED",
          tier: "ISOLATED",
          fault_type: "COMM_FAILURE",
          attempt: 5,
          result: "VERIFY_FAILED",
          isolated: true,
        },
      ]);
    }
    if (url.includes("/api/devices/esp32-01/adaptive")) {
      return json([
        {
          device_id: "esp32-01",
          seq: 5,
          device_ts_ms: 1400,
          received_at: new Date().toISOString(),
          component: "dht_main",
          component_id: 0,
          old_ms: 2000,
          new_ms: 2500,
          old_mode: "NORMAL",
          new_mode: "STABLE",
          reason: "STABLE_SIGNAL",
        },
      ]);
    }
    if (url.includes("/api/devices")) {
      return json(
        overrides?.devices ?? [
          {
            device_id: "esp32-01",
            board: "ESP32",
            fw_version: "0.7.0",
            online: true,
            uptime_ms: 12000,
            latest_health_score: 92,
            latest_health_state: "HEALTHY",
            active_faults_count: 1,
            last_seen_at: new Date().toISOString(),
          },
        ],
      );
    }
    return json({});
  });
}

describe("USOS NOC Dashboard", () => {
  beforeEach(() => {
    MockWebSocket.instances = [];
    vi.stubGlobal("WebSocket", MockWebSocket);
  });

  afterEach(() => {
    vi.unstubAllGlobals();
  });

  it("renders all dashboard sections with REST data and live WebSocket updates", async () => {
    vi.stubGlobal("fetch", mockFetchRoutes());
    render(<App />);

    await waitFor(() => expect(screen.getByText("92")).toBeInTheDocument());
    expect(screen.getByText(/Communication/i)).toBeInTheDocument();
    expect(screen.getByText(/MQTT:/i)).toBeInTheDocument();

    // Switch through all tabs
    fireEvent.click(screen.getByRole("button", { name: /Sensors/i }));
    expect(await screen.findByText("dht_main")).toBeInTheDocument();
    expect(screen.getByText(/25.40 °C/i)).toBeInTheDocument();

    // Simulate live WebSocket sensor update
    const ws = MockWebSocket.instances[0];
    ws.onmessage?.({
      data: JSON.stringify({
        type: "sensors_batch",
        device_id: "esp32-01",
        ts_ms: 2000,
        received_at: new Date().toISOString(),
        items: [{ id: "dht_main", idx: 0, val: 27.8, rc: 0, comm_ok: true, lat_us: 3000, interval_ms: 2500, score: 100, state: "HEALTHY" }],
      }),
    });
    expect(await screen.findByText(/27.80 °C/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole("button", { name: /Runtime/i }));
    expect(await screen.findByText("usos_task")).toBeInTheDocument();

    fireEvent.click(screen.getByRole("button", { name: /Faults & Recovery/i }));
    expect(await screen.findByText("COMM_FAILURE")).toBeInTheDocument();
    expect(screen.getByText("ISOLATED")).toBeInTheDocument();

    fireEvent.click(screen.getByRole("button", { name: /Adaptive/i }));
    expect(await screen.findByText("STABLE_SIGNAL")).toBeInTheDocument();
  });

  it("displays disconnected and empty states safely without crashing", async () => {
    vi.stubGlobal(
      "fetch",
      vi.fn().mockRejectedValue(new Error("Connection refused")),
    );
    render(<App />);

    expect(await screen.findByText(/Backend connection error/i)).toBeInTheDocument();
    expect(screen.getByText(/No device registered/i)).toBeInTheDocument();
  });
});
