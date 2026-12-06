let cache = null;

const elStatus = document.getElementById("engine-status");
const elLog = document.getElementById("log");
const elPolicy = document.getElementById("policy");
const elCapacity = document.getElementById("capacity");
const elKey = document.getElementById("key-input");
const elVal = document.getElementById("val-input");
const elTtl = document.getElementById("ttl-input");

function appendLog(msg) {
  const ts = new Date().toLocaleTimeString();
  elLog.textContent = `[${ts}] ${msg}\n` + elLog.textContent;
}

function refreshStats() {
  if (!cache) return;
  const s = JSON.parse(cache.statsJson());
  document.getElementById("stat-size").textContent = `${s.size} / ${s.capacity}`;
  const hitRate = s.hit_rate * 100;
  document.getElementById("stat-hitrate").textContent = `${hitRate.toFixed(1)}%`;
  document.getElementById("hit-meter").style.width = `${Math.min(100, hitRate)}%`;
  document.getElementById("stat-hits").textContent = s.hits;
  document.getElementById("stat-misses").textContent = s.misses;
  document.getElementById("stat-evictions").textContent = s.evictions;
  document.getElementById("stat-expirations").textContent = s.expirations;
}

function initUI() {
  document.getElementById("btn-reset").addEventListener("click", () => {
    const cap = Math.max(1, parseInt(elCapacity.value || "4", 10));
    cache.reset(elPolicy.value, cap);
    document.getElementById("engine-mode").textContent = elPolicy.value.toUpperCase();
    appendLog(`RESET policy=${elPolicy.value.toUpperCase()} capacity=${cap}`);
    refreshStats();
  });

  document.getElementById("btn-put").addEventListener("click", () => {
    const k = elKey.value.trim();
    if (!k) return;
    const v = elVal.value;
    const ttl = Math.max(0, parseFloat(elTtl.value || "0"));
    const ok = cache.put(k, v, ttl);
    appendLog(`PUT "${k}" = "${v}"${ttl > 0 ? ` (ttl=${ttl}ms)` : ""} -> ${ok ? "OK" : "REJECTED"}`);
    refreshStats();
  });

  document.getElementById("btn-get").addEventListener("click", () => {
    const k = elKey.value.trim();
    if (!k) return;
    const res = cache.get(k);
    appendLog(`GET "${k}" -> ${res === "__MISS__" ? "(nil)" : `"${res}"`}`);
    refreshStats();
  });

  document.getElementById("btn-erase").addEventListener("click", () => {
    const k = elKey.value.trim();
    if (!k) return;
    const ok = cache.erase(k);
    appendLog(`ERASE "${k}" -> ${ok ? "ERASED" : "NOT_FOUND"}`);
    refreshStats();
  });

  document.getElementById("btn-clear").addEventListener("click", () => {
    cache.clear();
    appendLog("CLEAR");
    refreshStats();
  });

  document.getElementById("btn-purge").addEventListener("click", () => {
    const purged = cache.purgeExpired();
    appendLog(`PURGE_EXPIRED -> ${purged} removed`);
    refreshStats();
  });

  document.getElementById("btn-skewed").addEventListener("click", () => {
    const cap = Math.max(1, parseInt(elCapacity.value || "4", 10));
    cache.reset(elPolicy.value, cap);
    let hits = 0;
    for (let i = 0; i < 100; i++) {
      // 80% accesses target hot keys [0..cap-1], 20% target cold keys [cap..cap*4]
      const isHot = (i % 5) !== 0;
      const keyNum = isHot ? (i % cap) : (cap + (i % (cap * 3)));
      const k = `k${keyNum}`;
      if (cache.get(k) === "__MISS__") {
        cache.put(k, `v${keyNum}`, 0);
      } else {
        hits++;
      }
    }
    appendLog(`SKEWED 100 ops (${elPolicy.value.toUpperCase()}, cap=${cap}) -> ${hits} hits`);
    refreshStats();
  });

  // Periodic TTL sweep in place of std::jthread in single-threaded browser WASM.
  setInterval(() => {
    if (!cache) return;
    const purged = cache.purgeExpired();
    if (purged > 0) {
      appendLog(`TTL_REAPER purged ${purged} expired entry(s)`);
      refreshStats();
    }
  }, 1000);
}

if (typeof createCacheForgeModule === "function") {
  createCacheForgeModule().then((Module) => {
    cache = new Module.CacheForgeWasm("lru", 4);
    elStatus.textContent = "WASM Engine Active";
    elStatus.className = "status-pill status-ready";
    initUI();
    refreshStats();
    appendLog("Initialized C++20 CacheForgeWasm (policy=LRU, capacity=4).");
  }).catch((err) => {
    elStatus.textContent = "WASM Load Failed";
    elStatus.className = "status-pill status-error";
    appendLog(`Error loading WASM: ${err}`);
  });
} else {
  elStatus.textContent = "WASM Not Built Yet (Run CI or emcc)";
  elStatus.className = "status-pill status-error";
  appendLog("cacheforge.js not found. Deploy via GitHub Actions or compile with Emscripten.");
}
