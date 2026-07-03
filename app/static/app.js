"use strict";

// -------- small helpers --------
const $ = (id) => document.getElementById(id);

function fmtBytes(b) {
  const u = ["B", "KB", "MB", "GB", "TB"];
  let i = 0;
  while (b >= 1024 && i < u.length - 1) { b /= 1024; i++; }
  return `${b.toFixed(b < 10 && i > 0 ? 2 : 1)} ${u[i]}`;
}
function fmtInt(n) { return n.toLocaleString("en-US"); }
async function api(path, body) {
  const opt = body
    ? { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) }
    : {};
  const r = await fetch(path, opt);
  if (!r.ok) throw new Error(`${path}: ${r.status}`);
  return r.json();
}

let STATE = null;
let SPACE = [];
let selected = null;   // active marker element
let curK = 0;
let animSpeed = "slow"; // slow | fast | instant
let animTimer = null;

// -------- init --------
async function init() {
  STATE = await api("/api/state");
  renderHeader(STATE);

  const mk = await api("/api/markers");
  renderMarkers(mk);

  const sp = await api("/api/space");
  SPACE = sp.rows || [];
  setupSpace();

  $("k-seg").querySelectorAll("button").forEach((b) => {
    b.onclick = () => {
      $("k-seg").querySelectorAll("button").forEach((x) => x.classList.remove("active"));
      b.classList.add("active");
      curK = parseInt(b.dataset.k, 10);
    };
  });
  $("speed-seg").querySelectorAll("button").forEach((b) => {
    b.onclick = () => {
      $("speed-seg").querySelectorAll("button").forEach((x) => x.classList.remove("active"));
      b.classList.add("active");
      animSpeed = b.dataset.speed;
    };
  });
  $("scan-btn").onclick = scan;
  $("custom-seq").oninput = () => {
    if ($("custom-seq").value.trim()) {
      if (selected) selected.classList.remove("active");
      selected = null;
      $("marker-desc").textContent = "";
    }
  };
  $("custom-seq").addEventListener("keydown", (e) => { if (e.key === "Enter") scan(); });

  // Deep link: ?q=SEQUENCE&k=1 pre-fills and auto-runs a scan (handy for the
  // demo video and for sharing a specific result).
  const params = new URLSearchParams(location.search);
  const q = params.get("q");
  if (q) {
    $("custom-seq").value = q;
    if (selected) { selected.classList.remove("active"); selected = null; }
    const k = parseInt(params.get("k") || "0", 10);
    $("k-seg").querySelectorAll("button").forEach((b) => {
      b.classList.toggle("active", parseInt(b.dataset.k, 10) === k);
    });
    curK = [0, 1, 2].includes(k) ? k : 0;
    const speed = params.get("speed");
    if (["slow", "fast", "instant"].includes(speed)) {
      animSpeed = speed;
      $("speed-seg").querySelectorAll("button").forEach((b) => {
        b.classList.toggle("active", b.dataset.speed === speed);
      });
    }
    scan();
  }
}

function renderHeader(s) {
  $("corpus-line").textContent =
    `${s.corpus} · ${fmtInt(s.genomes)} genomes · ${fmtInt(s.chars)} bases · r = ${fmtInt(s.r)}`;
  $("sz-sa").textContent = fmtBytes(s.sizes.sa);
  $("sz-cst").textContent = fmtBytes(s.sizes.cst);
  $("sz-ri").textContent = fmtBytes(s.sizes.ri);
  $("ratio").textContent = `${s.ratio_sa}× smaller`;
  $("bs-n").textContent = `n = ${fmtInt(s.n)}`;
  $("foot-meta").textContent = `n=${fmtInt(s.n)} · r=${fmtInt(s.r)} · ${s.genomes} genomes`;
}

// -------- Act I: space thesis --------
function setupSpace() {
  if (!SPACE.length) { $("act-space").classList.add("hidden"); return; }
  const sl = $("space-slider");
  sl.min = 0; sl.max = SPACE.length - 1;
  sl.value = SPACE.length - 1;
  sl.oninput = () => renderSpace(parseInt(sl.value, 10));
  renderSpace(SPACE.length - 1);
}

function renderSpace(i) {
  const row = SPACE[i];
  $("space-genomes").textContent = fmtInt(row.genomes);
  $("space-n").textContent = fmtInt(row.n);
  $("space-r").textContent = fmtInt(row.r);

  const items = [
    { label: "suffix array", bytes: row.sa_bytes, cls: "fill-sa" },
  ];
  if (row.cst_bytes) items.push({ label: "compressed suffix tree", bytes: row.cst_bytes, cls: "fill-cst" });
  items.push({ label: "r-index", bytes: row.rlbwt_bytes, cls: "fill-ri" });

  const max = Math.max(...items.map((x) => x.bytes));
  $("space-bars").innerHTML = items.map((x) => {
    const pct = Math.max((x.bytes / max) * 100, 0.4);
    const tiny = pct < 22;
    return `<div class="bar-row">
      <div class="bar-label">${x.label}</div>
      <div class="bar-track">
        <div class="bar-fill ${x.cls} ${tiny ? "tiny" : ""}" style="width:${pct}%">
          <span>${fmtBytes(x.bytes)}</span>
        </div>
      </div>
    </div>`;
  }).join("");
}

// -------- Act II: markers --------
function renderMarkers(mk) {
  const list = $("marker-list");
  list.innerHTML = "";
  mk.markers.forEach((m, idx) => {
    const el = document.createElement("button");
    el.className = "marker";
    el.innerHTML =
      `<div class="m-name">${m.name}<span class="m-tag">${m.category}</span></div>
       <div class="m-seq">${m.sequence}</div>`;
    el.onclick = () => {
      if (selected) selected.classList.remove("active");
      selected = el; el.classList.add("active");
      $("custom-seq").value = "";
      $("marker-desc").textContent = m.description;
      el.dataset.seq = m.sequence;
    };
    el.dataset.seq = m.sequence;
    if (idx === 0) el.onclick();
    list.appendChild(el);
  });
}

function currentPattern() {
  const custom = $("custom-seq").value.trim().toUpperCase();
  if (custom) return custom;
  if (selected) return selected.dataset.seq.toUpperCase();
  return "";
}

// -------- scan flow --------
async function scan() {
  const pat = currentPattern();
  if (!pat) { $("bs-step").textContent = "pick a marker"; return; }

  const btn = $("scan-btn");
  btn.disabled = true;
  btn.innerHTML = `<span class="spin"></span>scanning`;
  $("query-seq").textContent = pat;
  $("query-k").textContent = curK > 0 ? `≤${curK} mm` : "exact";

  try {
    const trace = await api("/api/trace", { pattern: pat });
    await animateBackward(pat, trace);

    const [exact, approx] = await Promise.all([
      api("/api/query", { pattern: pat }),
      curK > 0 ? api("/api/approx", { pattern: pat, k: curK }) : Promise.resolve(null),
    ]);

    renderResults(pat, exact, approx);
    $("act-results").classList.remove("hidden");
    $("act-results").scrollIntoView({ behavior: "smooth", block: "start" });
  } catch (e) {
    $("bs-step").textContent = `error: ${e.message}`;
  } finally {
    btn.disabled = false;
    btn.textContent = "Scan";
  }
}

function animateBackward(pat, trace) {
  return new Promise((resolve) => {
    if (animTimer) { clearInterval(animTimer); animTimer = null; }
    const n = trace.n || STATE.n;
    const m = pat.length;
    const steps = trace.steps;

    // Render the pattern boxes.
    $("bs-pattern").innerHTML = [...pat]
      .map((c, i) => `<div class="bs-char" data-i="${i}">${c}</div>`).join("");
    const boxes = [...$("bs-pattern").children];

    // Reset the interval to the full range.
    const fill = $("bs-fill");
    fill.className = "bs-fill";
    fill.style.left = "0%"; fill.style.width = "100%";
    $("bs-count").textContent = fmtInt(n);
    $("bs-step").innerHTML = "";

    if (!steps.length) { resolve(); return; }

    const renderStep = (i) => {
      const s = steps[i];
      const cur = m - 1 - i;              // pattern index consumed at this step
      boxes.forEach((b, bi) => {
        b.classList.remove("current", "read", "dead");
        if (bi > cur) b.classList.add("read");
        else if (bi === cur) b.classList.add(s.empty ? "dead" : "current");
      });

      const suffix = pat.slice(cur);
      if (s.empty) {
        fill.classList.add("empty");
        fill.style.width = "0.6%";
        $("bs-count").textContent = "0";
        $("bs-step").innerHTML = `<b>${suffix}</b> → no match`;
      } else {
        const size = s.ep - s.sp + 1;
        fill.style.left = `${(s.sp / n) * 100}%`;
        fill.style.width = `${Math.max((size / n) * 100, 0.4)}%`;
        $("bs-count").textContent = fmtInt(size);
        $("bs-step").innerHTML =
          `<b>${suffix}</b> → [${fmtInt(s.sp)}, ${fmtInt(s.ep)}]`;
      }
    };

    // instant: jump straight to the final interval, no step-by-step.
    if (animSpeed === "instant") {
      renderStep(steps.length - 1);
      setTimeout(resolve, 150);
      return;
    }

    const stepMs = animSpeed === "fast" ? 248 : 620;
    let i = 0;
    const tick = () => {
      renderStep(i);
      i++;
      if (i >= steps.length) {
        clearInterval(animTimer); animTimer = null;
        setTimeout(resolve, Math.min(stepMs, 450));
      }
    };
    tick();
    animTimer = setInterval(tick, stepMs);
  });
}

// -------- Act III: results --------
function renderResults(pat, exact, approx) {
  const hits = approx ? approx.hits : exact.hits;
  const total = approx ? approx.total : exact.count;
  const genomesTotal = exact.genomes_total || STATE.genomes;

  // -- conservation --
  const cons = $("conservation");
  if (approx) {
    const max = genomesTotal || 1;
    cons.innerHTML = approx.conservation.map((c) => {
      const cls = c.mm === 0 ? "mm0" : c.mm === 1 ? "mm1" : "mm2";
      const col = c.mm === 0 ? "var(--mm0)" : c.mm === 1 ? "var(--mm1)" : "var(--mm2)";
      return `<div class="cons-row">
        <div class="cons-lbl">≤ ${c.mm} mm</div>
        <div class="cons-track"><div class="cons-fill ${cls}" style="width:${(c.genomes / max) * 100}%;background:${col}"></div></div>
        <div class="cons-val"><b>${fmtInt(c.genomes)}</b>/${fmtInt(genomesTotal)} · ${c.pct}%</div>
      </div>`;
    }).join("");
  } else {
    const g = exact.genomes_hit;
    cons.innerHTML = `<div class="cons-row">
      <div class="cons-lbl">exact</div>
      <div class="cons-track"><div class="cons-fill mm0" style="width:${(g / (genomesTotal || 1)) * 100}%;background:var(--mm0)"></div></div>
      <div class="cons-val"><b>${fmtInt(g)}</b>/${fmtInt(genomesTotal)}</div>
    </div>`;
  }

  // -- race table (exact search across the three structures) --
  const s = STATE;
  const rows = [
    ["index size", fmtBytes(s.sizes.sa), fmtBytes(s.sizes.cst), fmtBytes(s.sizes.ri), true],
    ["build (once)", `${(+s.build_ms.sa).toFixed(0)} ms`, `${(+s.build_ms.cst).toFixed(0)} ms`, `${(+s.build_ms.ri).toFixed(0)} ms`, false],
    ["count / query", us(exact.sa_count_us), us(exact.cst_count_us), us(exact.ri_count_us), false],
    ["locate / query", us(exact.sa_locate_us), us(exact.cst_locate_us), us(exact.ri_locate_us), false],
  ];
  $("race-table").innerHTML =
    `<thead><tr><th></th><th>suffix array</th><th>CST</th><th>r-index</th></tr></thead><tbody>` +
    rows.map((r) =>
      `<tr><td>${r[0]}</td><td>${r[1]}</td><td>${r[2]}</td><td class="col-ri ${r[4] ? "win" : ""}">${r[3]}</td></tr>`
    ).join("") + `</tbody>`;

  // -- genome map --
  $("map-sub").textContent =
    `${fmtInt(total)} hits · ${fmtInt((approx ? approx.genomes_hit : exact.genomes_hit))}/${fmtInt(genomesTotal)} genomes`;
  renderLegend(!!approx);
  renderConsensus(hits, !!approx);
  renderCoverage(hits, genomesTotal, !!approx);

  if (approx && approx.truncated) {
    $("map-sub").textContent += " · capped";
  }
}

function us(v) {
  if (v == null) return "—";
  if (v >= 1000) return `${(v / 1000).toFixed(2)} ms`;
  return `${(+v).toFixed(v < 1 ? 3 : 2)} µs`;
}

function mmColor(mm) { return mm === 0 ? "var(--mm0)" : mm === 1 ? "var(--mm1)" : "var(--mm2)"; }

function renderLegend(hasApprox) {
  const items = hasApprox
    ? [["mm0", "exact"], ["mm1", "1 mismatch"], ["mm2", "2 mismatches"]]
    : [["mm0", "occurrence"]];
  $("map-legend").innerHTML = items.map(([c, l]) =>
    `<span><span class="dot" style="background:${mmColor(+c[2])}"></span>${l}</span>`).join("");
}

function renderConsensus(hits, hasApprox) {
  const W = 1000, H = 90;
  // Draw at most ~4000 ticks for performance; sample if needed.
  let sample = hits;
  if (hits.length > 4000) {
    const stride = Math.ceil(hits.length / 4000);
    sample = hits.filter((_, i) => i % stride === 0);
  }
  const lines = sample.map((h) => {
    const x = (h.f * W).toFixed(1);
    return `<line x1="${x}" y1="8" x2="${x}" y2="${H - 8}" stroke="${mmColor(h.mm)}" stroke-width="1.2" opacity="0.55"/>`;
  }).join("");
  $("consensus-svg").innerHTML =
    `<rect x="0" y="0" width="${W}" height="${H}" fill="transparent"/>${lines}`;
}

function renderCoverage(hits, genomesTotal, hasApprox) {
  // min mismatch per genome
  const minmm = new Map();
  for (const h of hits) {
    if (h.g < 0) continue;
    const cur = minmm.get(h.g);
    if (cur === undefined || h.mm < cur) minmm.set(h.g, h.mm);
  }
  let cells = "";
  for (let g = 0; g < genomesTotal; g++) {
    if (minmm.has(g)) {
      const mm = minmm.get(g);
      cells += `<div class="cov-cell mm${mm}" title="genome ${g + 1}: ${mm} mm"></div>`;
    } else {
      cells += `<div class="cov-cell" title="genome ${g + 1}: no hit"></div>`;
    }
  }
  $("coverage-grid").innerHTML = cells;
  $("cov-sub").textContent = `· ${fmtInt(minmm.size)}/${fmtInt(genomesTotal)}`;
}

init().catch((e) => {
  document.body.innerHTML =
    `<div style="padding:40px;font-family:monospace;color:#ef6a86">Failed to start: ${e.message}<br><br>Is the backend running and the corpus built?</div>`;
});
