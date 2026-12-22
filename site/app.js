(function () {
  const BENCH_DATA = [
    { users: "100 users",   latency: 84.9,   qps: 11783 },
    { users: "1,000 users", latency: 852.3,  qps: 1173  },
    { users: "2,000 users", latency: 1732.3, qps: 577   },
    { users: "5,000 users", latency: 4377.5, qps: 228   }
  ];

  // Theme toggle
  const html = document.documentElement;
  const themeBtn = document.getElementById("themeToggle");
  const themeLabel = document.getElementById("themeLabel");
  const savedTheme = localStorage.getItem("fas-site-theme");
  if (savedTheme === "light" || savedTheme === "dark") {
    html.setAttribute("data-theme", savedTheme);
  }
  const syncThemeLabel = () => {
    themeLabel.textContent = html.getAttribute("data-theme") === "dark" ? "Light" : "Dark";
  };
  syncThemeLabel();
  themeBtn.addEventListener("click", () => {
    const next = html.getAttribute("data-theme") === "dark" ? "light" : "dark";
    html.setAttribute("data-theme", next);
    localStorage.setItem("fas-site-theme", next);
    syncThemeLabel();
  });

  // Benchmark chart
  const chartEl = document.getElementById("benchChart");
  const titleEl = document.getElementById("benchMetricTitle");
  const renderChart = (metric) => {
    const maxVal = Math.max(...BENCH_DATA.map((d) => d[metric]));
    titleEl.textContent =
      metric === "latency"
        ? "Average Query Latency (lower is better)"
        : "Lookup Throughput — Queries Per Second (higher is better)";

    chartEl.innerHTML = BENCH_DATA.map((d) => {
      const pct = Math.max(4, (d[metric] / maxVal) * 100);
      const valText =
        metric === "latency"
          ? `${d.latency.toLocaleString("en-US", { minimumFractionDigits: 1, maximumFractionDigits: 1 })} µs`
          : `${d.qps.toLocaleString("en-US")} QPS`;
      return `
        <div class="bar-row">
          <div class="bar-label">${d.users}</div>
          <div class="bar-track"><div class="bar-fill" style="width: ${pct.toFixed(1)}%"></div></div>
          <div class="bar-val">${valText}</div>
        </div>`;
    }).join("");
  };
  renderChart("latency");

  document.querySelectorAll(".seg-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll(".seg-btn").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      renderChart(btn.dataset.metric);
    });
  });

  // OS tabs
  document.querySelectorAll(".os-tab").forEach((tab) => {
    tab.addEventListener("click", () => {
      document.querySelectorAll(".os-tab").forEach((t) => t.classList.remove("active"));
      tab.classList.add("active");
      const os = tab.dataset.os;
      document.getElementById("os-windows").classList.toggle("hidden", os !== "windows");
      document.getElementById("os-linux").classList.toggle("hidden", os !== "linux");
    });
  });

  // Copy buttons
  document.querySelectorAll(".copy-btn").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const target = document.getElementById(btn.dataset.target);
      if (!target) return;
      try {
        await navigator.clipboard.writeText(target.textContent);
        const orig = btn.textContent;
        btn.textContent = "Copied!";
        setTimeout(() => { btn.textContent = orig; }, 1500);
      } catch (_) {
        btn.textContent = "Select manually";
      }
    });
  });
})();
