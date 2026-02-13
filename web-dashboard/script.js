const ipInput = document.getElementById("ip");
const saveIpBtn = document.getElementById("saveIp");

const moistureEl = document.getElementById("moisture");
const pumpEl = document.getElementById("pump");
const autoEl = document.getElementById("auto");
const logEl = document.getElementById("log");

const thresholdInput = document.getElementById("threshold");
const setThresholdBtn = document.getElementById("setThreshold");

const autoOnBtn = document.getElementById("autoOn");
const autoOffBtn = document.getElementById("autoOff");
const waterNowBtn = document.getElementById("waterNow");
const mockToggleBtn = document.getElementById("mockToggle");

// NEW (must exist in HTML)
const modeTag = document.getElementById("modeTag");
const testConnBtn = document.getElementById("testConn");

let base = "";
const API = {
  status: "/api/status",
  auto: "/api/auto?enabled=",
  threshold: "/api/threshold?value=",
  water: "/api/water?seconds="
};

let useMock = true;

// -------- utilities ----------
function log(msg) {
  logEl.textContent = msg;
}

function updateModeUI() {
  // Mode label
  if (modeTag) modeTag.textContent = useMock ? "Mode: MOCK" : "Mode: LIVE (ESP)";

  // Toggle button label: show what you'll switch TO
  // If currently mock -> button suggests live, and vice versa
  mockToggleBtn.textContent = useMock ? "Use Live ESP" : "Use Mock Data";
}

function loadSavedIp() {
  const saved = localStorage.getItem("esp_ip");
  if (saved) {
    ipInput.value = saved;
    base = `http://${saved}`;
  }
}
loadSavedIp();
updateModeUI();

saveIpBtn.addEventListener("click", () => {
  const ip = ipInput.value.trim();
  if (!ip) return log("Please enter ESP IP (later). For now, use mock data.");

  localStorage.setItem("esp_ip", ip);
  base = `http://${ip}`;
  log("Saved IP: " + base);
});

// -------- mock engine ----------
let mock = {
  moisture: 65,
  autoMode: true,
  threshold: 40,
  pump: false
};

function mockTick() {
  // moisture slowly changes
  const drift = (Math.random() * 6) - 3; // -3..+3
  mock.moisture = Math.max(0, Math.min(100, mock.moisture + drift));

  // auto logic
  if (mock.autoMode && mock.moisture < mock.threshold) mock.pump = true;
  if (mock.autoMode && mock.moisture >= mock.threshold + 5) mock.pump = false; // hysteresis
}

// -------- real API (later) ----------
async function api(path) {
  if (!base) throw new Error("Set ESP IP first (Save IP).");

  const url = base + path;
  const res = await fetch(url, { cache: "no-store" });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  return res.json();
}

function render(data) {
  moistureEl.textContent = Math.round(data.moisture);
  pumpEl.textContent = data.pump ? "ON" : "OFF";
  autoEl.textContent = data.autoMode ? "ON" : "OFF";

  // ✅ Don't overwrite the input while you're typing
  if (document.activeElement !== thresholdInput) {
    thresholdInput.value = data.threshold;
  }
}

function validateStatusPayload(data) {
  const required = ["moisture", "autoMode", "threshold", "pump"];

  for (const key of required) {
    if (!(key in data)) {
      throw new Error(`Bad JSON: missing "${key}"`);
    }
  }

  // basic type checks (flexible but safe)
  if (typeof data.moisture !== "number") throw new Error(`Bad JSON: "moisture" must be number`);
  if (typeof data.threshold !== "number") throw new Error(`Bad JSON: "threshold" must be number`);
  if (typeof data.autoMode !== "boolean") throw new Error(`Bad JSON: "autoMode" must be boolean`);
  if (typeof data.pump !== "boolean") throw new Error(`Bad JSON: "pump" must be boolean`);
}

// -------- refresh loop ----------
async function refresh() {
  try {
    if (useMock) {
      mockTick();
      render(mock);
      log("Mock mode: running (no hardware needed).");
    } else {
      const data = await api(API.status);
validateStatusPayload(data);
render(data);
      log("Live mode: connected to ESP ✅");
    }
   } catch (e) {
    if (useMock) {
      log("Mock mode: running (no hardware needed).");
      return;
    }

    const msg = String(e.message || "");

    if (msg.includes("Set ESP IP first")) {
      log("LIVE error ❌ No IP saved. Enter ESP IP and click Save.");
    } else if (msg.includes("Failed to fetch")) {
      log("LIVE error ❌ Can't reach ESP. Check: same Wi-Fi + correct IP + ESP is ON.");
    } else if (msg.includes("HTTP 404")) {
      log("LIVE error ❌ Endpoint not found. ESP must support /api/status.");
    } else if (msg.includes("Bad JSON")) {
      log("LIVE error ❌ " + msg + " (ESP response format is wrong).");
    } else if (msg.includes("HTTP")) {
      log("LIVE error ❌ Server responded: " + msg);
    } else {
      log("LIVE error ❌ " + msg);
    }
  }

}

// -------- buttons ----------
mockToggleBtn.addEventListener("click", () => {
  useMock = !useMock;
  updateModeUI();

  if (useMock) {
    log("Switched to MOCK mode.");
  } else {
    log("Switched to LIVE mode. Enter ESP IP and click Save.");
  }
});

setThresholdBtn.addEventListener("click", async () => {
  const v = Number(thresholdInput.value || 40);

  if (useMock) {
    mock.threshold = Math.max(1, Math.min(99, v));
    log("Mock threshold updated.");
    return;
  }

  try {
    await api(`${API.threshold}${encodeURIComponent(v)}`);
    log("Threshold updated (LIVE).");
  } catch (e) {
    log("Error: " + e.message);
  }
});

autoOnBtn.addEventListener("click", async () => {
  if (useMock) {
    mock.autoMode = true;
    log("Mock: Auto ON");
    return;
  }

  try {
    await api(`${API.auto}1`);
    log("Auto ON (LIVE)");
  } catch (e) {
    log("Error: " + e.message);
  }
});

autoOffBtn.addEventListener("click", async () => {
  if (useMock) {
    mock.autoMode = false;
    mock.pump = false;
    log("Mock: Auto OFF");
    return;
  }

  try {
    await api(`${API.auto}0`);
    log("Auto OFF (LIVE)");
  } catch (e) {
    log("Error: " + e.message);
  }
});

waterNowBtn.addEventListener("click", async () => {
  if (useMock) {
    mock.pump = true;
    log("Mock: Manual watering for 5s");
    setTimeout(() => {
      mock.pump = false;
    }, 5000);
    return;
  }

  try {
    await api(`${API.water}5`);
    log("Manual watering for 5s (LIVE)");
  } catch (e) {
    log("Error: " + e.message);
  }
});

// NEW: Connection test button
if (testConnBtn) {
  testConnBtn.addEventListener("click", async () => {
    if (useMock) return log("You're in MOCK mode. Switch to LIVE first.");

    try {
      const data = await api(API.status);
      validateStatusPayload(data); // ✅ ADD THIS LINE
      log(`Connected ✅ Moisture: ${data.moisture}% | Pump: ${data.pump ? "ON" : "OFF"}`);
    } catch (e) {
      log("Connection failed ❌ Check IP + same Wi-Fi. (" + e.message + ")");
    }
  });
}


// start
refresh();
setInterval(refresh, 1500);
